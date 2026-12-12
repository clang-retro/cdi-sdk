#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
"""Make a CD-i disc image from OS-9 modules and other files.

mkcdi writes a raw image (2352-byte Mode 2 sectors) and a cue sheet. The
image has a disc label, a path table and a CD-RTOS directory tree. Every
file is written in Form 1 data sectors. The disc label names the
application: the module that the player starts.

    mkcdi.py [-o OUT] [--app PATH] [--volume NAME] FILE[=DISCPATH] ...

FILE is a file on the host. DISCPATH is its path on the disc (default:
CDI/<name of FILE>). --app gives the disc path of the application (default:
the first FILE). OUT is the base name of the output: OUT.bin and OUT.cue
(default: cdi). Use "chdman createcd -i OUT.cue -o OUT.chd" to make a CHD
for MAME.

mkcdi writes no real-time files (audio or video sectors). It uses no
Philips or Microware code.
"""

import argparse
import os
import struct
import sys
import time

SECTOR = 2352
DATA = 2048

# Submode bits of the sector subheader.
SM_EOR, SM_DATA, SM_EOF = 0x01, 0x08, 0x80

# CD-RTOS file attributes (the OS-9 permission bits).
ATTR_FILE = 0x0555        # read and execute for owner, group and public
ATTR_DIR = 0x8000 | 0x0555

FIRST_LBN = 18            # the path table; 16 is the disc label, 17 the terminator


def bcd(n):
    """Returns N (0 to 99) as packed BCD."""
    return ((n // 10) << 4) | (n % 10)


def make_tables():
    """Returns the EDC table and the GF(2^8) tables for the sector ECC."""
    edc = []
    for i in range(256):
        r = i
        for _ in range(8):
            r = (r >> 1) ^ (0xD8018001 if r & 1 else 0)
        edc.append(r)
    f_lut, b_lut = [0] * 256, [0] * 256
    for i in range(256):
        j = (i << 1) ^ (0x11D if i & 0x80 else 0)
        f_lut[i] = j
        b_lut[i ^ j] = i
    return edc, f_lut, b_lut


EDC_TABLE, ECC_F, ECC_B = make_tables()


def edc(data):
    """Returns the CD-ROM EDC (a CRC-32 variant) of DATA."""
    r = 0
    for b in data:
        r = (r >> 8) ^ EDC_TABLE[(r ^ b) & 0xFF]
    return r


def ecc_part(sector, major_count, minor_count, major_mult, minor_inc, out):
    """Computes one ECC part (P or Q) of a 2352-byte SECTOR into OUT.

    The data starts at offset 12 of the sector (the header) and OUT is the
    offset of the parity bytes in the sector.
    """
    size = major_count * minor_count
    for major in range(major_count):
        index = (major >> 1) * major_mult + (major & 1)
        a = b = 0
        for _ in range(minor_count):
            temp = sector[12 + index]
            index += minor_inc
            if index >= size:
                index -= size
            a ^= temp
            b ^= temp
            a = ECC_F[a]
        a = ECC_B[ECC_F[a] ^ b]
        sector[out + major] = a
        sector[out + major + major_count] = a ^ b


def form1_sector(lbn, payload, submode, file_no=0):
    """Returns a raw Mode 2 Form 1 sector at LBN with PAYLOAD (<= 2048 bytes).

    The sector has the sync pattern, the header, the subheader (twice), the
    data, the EDC and the P and Q parity.
    """
    s = bytearray(SECTOR)
    s[0:12] = b'\x00' + b'\xff' * 10 + b'\x00'
    msf = lbn + 150                        # the track starts at 00:02:00
    s[12:16] = bytes([bcd(msf // 4500), bcd(msf // 75 % 60), bcd(msf % 75), 2])
    sub = bytes([file_no, 0, submode, 0])
    s[16:24] = sub + sub
    s[24:24 + len(payload)] = payload
    struct.pack_into('<I', s, 2072, edc(s[16:2072]))
    # The ECC of a Mode 2 sector is computed with a zero header.
    hdr = bytes(s[12:16])
    s[12:16] = b'\0\0\0\0'
    ecc_part(s, 86, 24, 2, 86, 2076)       # P parity
    ecc_part(s, 52, 43, 86, 88, 2248)      # Q parity
    s[12:16] = hdr
    return bytes(s)


def padded(text, size):
    """Returns TEXT as ASCII, padded with spaces to SIZE bytes."""
    b = text.encode('ascii')[:size]
    return b + b' ' * (size - len(b))


def dir_date(t):
    """Returns the 6-byte directory date (year - 1900, month, day, h, m, s)."""
    return bytes([t.tm_year - 1900, t.tm_mon, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec])


def label_date(t):
    """Returns the 16-byte disc label date ("YYYYMMDDHHMMSScc")."""
    return time.strftime('%Y%m%d%H%M%S', t).encode('ascii') + b'00'


def dir_record(name, lbn, size, attr, t):
    """Returns one directory record.

    NAME is bytes: b'\\0' for the directory itself, b'\\1' for its parent.
    """
    pad = b'' if len(name) % 2 else b'\0'
    tail = struct.pack('>IHHBB', 0, attr, 0, 0, 0)   # owner, attributes, file number
    rec = struct.pack('>BBIIII', 0, 0, 0, lbn, 0, size)
    rec += dir_date(t) + bytes([0, 2 if attr & 0x8000 else 0]) + b'\0' * 4
    rec += struct.pack('>H', 1)                         # album set sequence number
    rec += bytes([len(name)]) + name + pad + tail
    rec = bytes([len(rec)]) + rec[1:]
    return rec


class Dir:
    """A directory on the disc: its files and its subdirectories."""

    def __init__(self, name, parent):
        """Makes an empty directory NAME in PARENT (None for the root)."""
        self.name, self.parent = name, parent
        self.files, self.dirs = {}, {}
        self.lbn = self.number = 0

    def subdir(self, name):
        """Returns the subdirectory NAME, made if it does not exist."""
        if name not in self.dirs:
            self.dirs[name] = Dir(name, self)
        return self.dirs[name]

    def walk(self):
        """Returns this directory and all its subdirectories, breadth first."""
        out, queue = [], [self]
        while queue:
            d = queue.pop(0)
            out.append(d)
            queue.extend(d.dirs[k] for k in sorted(d.dirs))
        return out


def build(entries, app, volume, out):
    """Writes OUT.bin and OUT.cue with the files in ENTRIES.

    ENTRIES is a list of (host path, disc path). APP is the disc path of
    the application, VOLUME the volume name.
    """
    t = time.gmtime()
    root = Dir('', None)
    for host, path in entries:
        parts = path.strip('/').split('/')
        d = root
        for p in parts[:-1]:
            d = d.subdir(p)
        with open(host, 'rb') as f:
            d.files[parts[-1]] = {'data': f.read()}

    dirs = root.walk()
    for i, d in enumerate(dirs, 1):
        d.number = i

    # The path table: one record for each directory, breadth first.
    def path_table():
        """Returns the path table of all the directories."""
        pt = b''
        for d in dirs:
            name = d.name.encode('ascii') if d.parent else b'\0'
            parent = d.parent.number if d.parent else 1
            pt += struct.pack('>BBIH', len(name), 0, d.lbn, parent) + name
            if len(name) % 2:
                pt += b'\0'
        return pt

    # Each directory takes one sector; files follow.
    lbn = FIRST_LBN + 1
    for d in dirs:
        d.lbn = lbn
        lbn += 1
    for d in dirs:
        for name in sorted(d.files):
            f = d.files[name]
            f['lbn'] = lbn
            lbn += max(1, (len(f['data']) + DATA - 1) // DATA)
    total = lbn

    pt = path_table()
    assert len(pt) <= DATA, 'too many directories'

    sectors = {}
    for i in range(16):                    # the message area: empty
        sectors[i] = form1_sector(i, b'', SM_DATA)

    label = bytearray(DATA)
    label[0] = 1                           # disc label record
    label[1:6] = b'CD-I '
    label[6] = 1                           # version
    label[8:40] = padded('CD-RTOS', 32)
    label[40:72] = padded(volume, 32)
    struct.pack_into('>I', label, 84, total)
    label[88:120] = padded('ISO 646', 32)
    struct.pack_into('>H', label, 122, 1)  # volumes in the album
    struct.pack_into('>H', label, 126, 1)  # album set sequence number
    struct.pack_into('>H', label, 130, DATA)
    struct.pack_into('>I', label, 136, len(pt))
    struct.pack_into('>I', label, 148, FIRST_LBN)
    label[190:318] = padded(volume, 128)   # album identifier
    label[318:446] = padded('', 128)       # publisher
    label[446:574] = padded('clang-retro cdi-sdk mkcdi', 128)
    label[574:702] = padded(app, 128)      # application identifier
    label[702:734] = padded('', 32)        # copyright file
    label[739:771] = padded('', 32)        # abstract file
    label[776:808] = padded('', 32)        # bibliographic file
    label[813:829] = label_date(t)         # creation
    label[830:846] = label_date(t)         # modification
    label[847:863] = b'0' * 16             # expiration
    label[864:880] = label_date(t)         # effective
    sectors[16] = form1_sector(16, bytes(label), SM_DATA | SM_EOR)

    term = bytearray(DATA)
    term[0] = 0xFF                         # terminator record
    term[1:6] = b'CD-I '
    term[6] = 1
    sectors[17] = form1_sector(17, bytes(term), SM_DATA | SM_EOR | SM_EOF)

    sectors[FIRST_LBN] = form1_sector(FIRST_LBN, pt, SM_DATA | SM_EOR | SM_EOF)

    for d in dirs:
        parent = d.parent or d
        body = dir_record(b'\0', d.lbn, DATA, ATTR_DIR, t)
        body += dir_record(b'\1', parent.lbn, DATA, ATTR_DIR, t)
        for name in sorted(d.dirs):
            body += dir_record(name.encode('ascii'), d.dirs[name].lbn, DATA, ATTR_DIR, t)
        for name in sorted(d.files):
            f = d.files[name]
            body += dir_record(name.encode('ascii'), f['lbn'], len(f['data']), ATTR_FILE, t)
        assert len(body) <= DATA, 'directory %s is too large' % d.name
        sectors[d.lbn] = form1_sector(d.lbn, body, SM_DATA | SM_EOR | SM_EOF)
        for name in sorted(d.files):
            f = d.files[name]
            data = f['data']
            n = max(1, (len(data) + DATA - 1) // DATA)
            for i in range(n):
                sm = SM_DATA | (SM_EOR | SM_EOF if i == n - 1 else 0)
                sectors[f['lbn'] + i] = form1_sector(f['lbn'] + i, data[i * DATA:(i + 1) * DATA], sm)

    # Pad to at least 300 sectors (4 seconds): a very short track does not
    # look like a disc to some drives.
    total_written = max(total, 300)
    with open(out + '.bin', 'wb') as f:
        for i in range(total_written):
            f.write(sectors.get(i) or form1_sector(i, b'', SM_DATA))
    with open(out + '.cue', 'w') as f:
        f.write('FILE "%s" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n'
                % os.path.basename(out + '.bin'))
    return total_written


def main():
    """Parses the command line and writes the disc image."""
    ap = argparse.ArgumentParser(description='Make a CD-i disc image.')
    ap.add_argument('-o', dest='out', default='cdi', help='output base name')
    ap.add_argument('--app', help='disc path of the application module')
    ap.add_argument('--volume', default='CLANG_RETRO', help='volume name')
    ap.add_argument('files', nargs='+', metavar='FILE[=DISCPATH]')
    a = ap.parse_args()
    entries = []
    for spec in a.files:
        host, _, path = spec.partition('=')
        entries.append((host, path or 'CDI/' + os.path.basename(host)))
    app = a.app or entries[0][1]
    n = build(entries, app.strip('/'), a.volume, a.out)
    print('%s.bin: %d sectors, application %s' % (a.out, n, app))


if __name__ == '__main__':
    sys.exit(main())
