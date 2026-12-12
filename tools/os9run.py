#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Run an OS-9/68K program module in user mode, for tests.

os9run loads a program module, does what F$Fork does (it checks the module,
allocates the data area, copies the initialized data, relocates the
initialized references, and sets the registers) and runs the program on an
emulated 68000 (the Unicorn engine). It does the OS-9 system calls that
programs made with cdi-sdk use: the standard paths are the host terminal,
and the other paths are host files in the current directory.

os9run is not a CD-i emulator. It has no CD-RTOS, no UCM (video) and no
CDFM (disc). It runs no Philips or Microware code.

    os9run.py [-v] [--trace] [--cpu 68020] MODULE [PARAMETERS...]

The exit status is the status that the program gives to F$Exit.
"""

import argparse
import os
import struct
import sys
import time

from unicorn import Uc, UcError, UC_ARCH_M68K, UC_MODE_BIG_ENDIAN
from unicorn import UC_HOOK_INTR, UC_HOOK_CODE, UC_HOOK_MEM_INVALID
from unicorn.m68k_const import (UC_CPU_M68K_M68000, UC_CPU_M68K_M68020, UC_M68K_REG_PC,
                                UC_M68K_REG_SR, UC_M68K_REG_D0,
                                UC_M68K_REG_A0)

MEM_SIZE = 0x01000000          # 16M of emulated RAM
MODULE_ADDR = 0x00100000       # where the module is loaded
DATA_ADDR = 0x00300000         # the data area of the process
HEAP_ADDR = 0x00600000         # F$SRqMem blocks

# OS-9 error codes (OS-9 Technical Manual, appendix).
E_BPNUM, E_BMODE, E_MEMFUL, E_UNKSVC = 201, 203, 207, 208
E_EOF, E_FNA, E_BPNAM, E_PNNF, E_CEF = 211, 214, 215, 216, 218
E_MNF, E_PARAM, E_BMID, E_BMCRC, E_NEMOD, E_BMHP = 221, 225, 205, 232, 234, 236

SS_OPT, SS_SIZE, SS_POS, SS_EOF, SS_DEVNM, SS_FD, SS_ATTR = (
    0x00, 0x02, 0x05, 0x06, 0x0E, 0x0F, 0x1C)


# Updates an OS-9 module CRC with data.
def crc24(crc, data):
    """Update an OS-9 module CRC (CRC-24, polynomial 0x800063)."""
    for c in data:
        crc ^= c << 16
        for _ in range(8):
            crc <<= 1
            if crc & 0x1000000:
                crc ^= 0x800063
        crc &= 0xFFFFFF
    return crc


class ModuleError(Exception):
    """A module that F$Fork would refuse, with the OS-9 error code."""

    # Keeps the OS-9 error code with the message.
    def __init__(self, code, msg):
        super().__init__(msg)
        self.code = code


# Checks a program module as F$Fork does and returns its header fields.
def check_module(mod):
    """Check a program module as the kernel does; return its header fields."""
    if len(mod) < 0x48 or mod[0:2] != b'\x4a\xfc':
        raise ModuleError(E_BMID, 'no module sync bytes ($4AFC)')
    parity = 0
    for off in range(0, 0x30, 2):
        parity ^= struct.unpack_from('>H', mod, off)[0]
    if parity != 0xFFFF:
        raise ModuleError(E_BMHP, 'bad header parity')
    size = struct.unpack_from('>I', mod, 4)[0]
    if size > len(mod) or size < 0x48:
        raise ModuleError(E_BMID, 'bad module size %d' % size)
    if crc24(0xFFFFFF, mod[:size]) != 0x800FE3:
        raise ModuleError(E_BMCRC, 'bad module CRC')
    typelang = struct.unpack_from('>H', mod, 0x12)[0]
    if typelang != 0x0101:
        raise ModuleError(E_NEMOD, 'not a 68000 program module ($%04X)' % typelang)
    h = dict(zip(('exec', 'excpt', 'mem', 'stack', 'idata', 'irefs'),
                 struct.unpack_from('>6I', mod, 0x30)))
    h['size'] = size
    h['name'] = mod[struct.unpack_from('>I', mod, 0x0C)[0]:].split(b'\0')[0]
    return h


class Path:
    """An open OS-9 path: a host terminal stream or a host file."""

    # Keeps the host stream, the terminal flag and the name of a path.
    def __init__(self, f, tty, name):
        self.f, self.tty, self.name = f, tty, name


class OS9:
    """A user-mode OS-9 process on an emulated 68000."""

    # Loads the module, makes the emulated CPU and starts the process.
    def __init__(self, modfile, params, verbose=False, trace=False, cpu=68000):
        self.verbose = verbose
        self.mod = open(modfile, 'rb').read()
        self.h = check_module(self.mod)
        self.uc = Uc(UC_ARCH_M68K, UC_MODE_BIG_ENDIAN)
        self.uc.ctl_set_cpu_model(UC_CPU_M68K_M68020 if cpu == 68020
                                 else UC_CPU_M68K_M68000)
        self.uc.mem_map(0, MEM_SIZE)
        self.uc.mem_write(MODULE_ADDR, self.mod[:self.h['size']])
        self.heap = HEAP_ADDR
        self.blocks = {}
        self.status = None
        self.paths = {0: Path(sys.stdin.buffer, True, 'term'),
                      1: Path(sys.stdout.buffer, True, 'term'),
                      2: Path(sys.stderr.buffer, True, 'term')}
        self.fork(params)
        self.uc.hook_add(UC_HOOK_INTR, self.on_trap)
        self.uc.hook_add(UC_HOOK_MEM_INVALID, self.on_bad_access)
        if trace:
            self.uc.hook_add(UC_HOOK_CODE, self.on_code)

    # Registers.
    # Reads data register n, or writes v to it.
    def d(self, n, v=None):
        r = UC_M68K_REG_D0 + n
        if v is None:
            return self.uc.reg_read(r)
        self.uc.reg_write(r, v & 0xFFFFFFFF)

    # Reads address register n, or writes v to it.
    def a(self, n, v=None):
        r = UC_M68K_REG_A0 + n
        if v is None:
            return self.uc.reg_read(r)
        self.uc.reg_write(r, v & 0xFFFFFFFF)

    # Reads a NUL-terminated string from emulated memory.
    def cstr(self, addr):
        """Read a NUL-terminated string from memory."""
        out = bytearray()
        while True:
            c = self.uc.mem_read(addr, 1)[0]
            if c == 0:
                return bytes(out)
            out.append(c)
            addr += 1

    # Does the work of F$Fork: data area, initialized data, references and registers.
    def fork(self, params):
        """Do what F$Fork does for the primary module."""
        h, uc = self.h, self.uc
        mem = (h['mem'] + h['stack'] + len(params) + 256 + 15) & ~15
        # The initialized data: a data area offset, a byte count, the bytes.
        off, count = struct.unpack_from('>II', self.mod, h['idata'])
        idata = self.mod[h['idata'] + 8:h['idata'] + 8 + count]
        uc.mem_write(DATA_ADDR + off, idata)
        # The initialized references: first the code table, then the data
        # table, each groups of (high word, count, low words), then a long 0.
        p = h['irefs']
        for base in (MODULE_ADDR, DATA_ADDR):
            while struct.unpack_from('>I', self.mod, p)[0] != 0:
                high, n = struct.unpack_from('>HH', self.mod, p)
                p += 4
                for _ in range(n):
                    low = struct.unpack_from('>H', self.mod, p)[0]
                    p += 2
                    a = DATA_ADDR + (high << 16) + low
                    v = struct.unpack('>I', uc.mem_read(a, 4))[0]
                    uc.mem_write(a, struct.pack('>I', (v + base) & 0xFFFFFFFF))
            p += 4
        top = DATA_ADDR + mem
        pstart = (top - len(params)) & ~1
        uc.mem_write(pstart, params)
        # The program runs in supervisor mode, so that the "trap #0" of a
        # system call does not change to another stack pointer (Unicorn
        # does not give the user stack pointer to the trap hook).
        uc.reg_write(UC_M68K_REG_SR, 0x2000)
        for i in range(8):
            self.d(i, 0)
        self.d(0, 2)                    # process ID
        self.d(3, 3)                    # paths inherited
        self.d(5, len(params))
        self.d(6, mem)
        self.a(1, top)
        self.a(3, MODULE_ADDR)
        self.a(5, pstart)
        self.a(6, DATA_ADDR + 0x8000)
        self.a(7, pstart)
        self.data_end = DATA_ADDR + h['mem']
        if self.verbose:
            print('os9run: module %s, data %d, stack %d, entry +$%X'
                  % (h['name'].decode(), h['mem'], h['stack'], h['exec']),
                  file=sys.stderr)

    # Runs the program until F$Exit and returns its exit status.
    def run(self, limit=0):
        """Run until F$Exit; return the exit status."""
        try:
            self.uc.emu_start(MODULE_ADDR + self.h['exec'], 0xFFFFFFFF,
                              count=limit)
        except UcError as e:
            pc = self.uc.reg_read(UC_M68K_REG_PC)
            print('os9run: CPU error at PC $%08X (module +$%X): %s'
                  % (pc, pc - MODULE_ADDR, e), file=sys.stderr)
            return 255
        if self.status is None:
            print('os9run: stopped without F$Exit', file=sys.stderr)
            return 255
        return self.status

    # Stops the program when it reads or writes memory that is not there.
    def on_bad_access(self, uc, access, addr, size, value, _):
        print('os9run: bad memory access at $%08X' % addr, file=sys.stderr)
        return False

    # Prints each instruction (--trace).
    def on_code(self, uc, addr, size, _):
        print('trace: +$%06X' % (addr - MODULE_ADDR), file=sys.stderr)

    # Does the system call of a "trap #0" and sets the carry flag on error.
    def on_trap(self, uc, intno, _):
        pc = uc.reg_read(UC_M68K_REG_PC)
        if intno != 32:
            print('os9run: exception %d at module +$%X'
                  % (intno, pc - MODULE_ADDR), file=sys.stderr)
            self.status = 255
            uc.emu_stop()
            return
        code = struct.unpack('>H', uc.mem_read(pc + 2, 2))[0]
        uc.reg_write(UC_M68K_REG_PC, pc + 4)
        handler = SYSCALLS.get(code)
        err = handler(self) if handler else E_UNKSVC
        if self.verbose and code != 0x06:
            print('os9run: call $%02X -> %s' % (code, err or 'ok'),
                  file=sys.stderr)
        sr = uc.reg_read(UC_M68K_REG_SR)
        if err:
            self.d(1, err)
            uc.reg_write(UC_M68K_REG_SR, sr | 1)
        else:
            uc.reg_write(UC_M68K_REG_SR, sr & ~1)

    # Paths.
    # Returns the open path of the number in d0.w, or None.
    def path(self):
        p = self.paths.get(self.d(0) & 0xFFFF)
        return p

    # Gives the lowest free path number to p and returns it (None if full).
    def new_path(self, p):
        for n in range(32):
            if n not in self.paths:
                self.paths[n] = p
                return n
        return None


# F$Exit: stops the program with the status in d1.w.
def _exit(o):
    o.status = o.d(1) & 0xFFFF
    o.uc.emu_stop()
    return 0


# F$ID: gives process 2, user 0.0, priority 128.
def _id(o):
    o.d(0, 2)
    o.d(1, 0)
    o.d(2, 128)
    return 0


# F$Time: gives the host time (UTC) in format d0.w.
def _time(o):
    fmt = o.d(0) & 0xFFFF
    t = time.time()
    lt = time.gmtime(t)
    if fmt in (0, 2):
        o.d(0, (lt.tm_hour << 16) | (lt.tm_min << 8) | lt.tm_sec)
        o.d(1, (lt.tm_year << 16) | (lt.tm_mon << 8) | lt.tm_mday)
    else:
        o.d(0, lt.tm_hour * 3600 + lt.tm_min * 60 + lt.tm_sec)
        o.d(1, int(t // 86400) + 2440588)
    o.d(2, (lt.tm_wday + 1) % 7)
    if fmt in (2, 3):
        o.d(3, (100 << 16) | int((t % 1) * 100))
    return 0


# F$Sleep: waits (one second at most) for d0.l ticks.
def _sleep(o):
    v = o.d(0)
    secs = (v & 0x7FFFFFFF) / 256 if v & 0x80000000 else v / 100
    time.sleep(min(secs, 1.0))
    o.d(0, 0)
    return 0


# F$SRqMem: gives a memory block of d0.l bytes.
def _srqmem(o):
    size = o.d(0)
    if size == 0xFFFFFFFF:
        # The largest free block: 512K at most, as on a CD-i player.
        size = min(0x80000, MEM_SIZE - o.heap)
    size = (size + 15) & ~15
    if o.heap + size > MEM_SIZE:
        return E_MEMFUL
    o.a(2, o.heap)
    o.d(0, size)
    o.blocks[o.heap] = size
    o.heap += size
    return 0


# F$SRtMem: takes back a block from F$SRqMem.
def _srtmem(o):
    return 0 if o.blocks.pop(o.a(2), None) is not None else E_PARAM


# F$Link: there are no other modules, so always E$MNF.
def _link(o):
    return E_MNF


# A call that does nothing here (for example F$Icpt).
def _unimplemented_ok(o):
    return 0


# I$Open (and I$Create): opens a host file, directory or the terminal.
def _open(o, create=False):
    mode = o.d(0) & 0xFF
    name = o.cstr(o.a(0))
    o.a(0, o.a(0) + len(name))
    host = name.decode('latin-1')
    if host in ('/term', '/t1', '/t2'):
        p = Path(sys.stdout.buffer if mode & 2 else sys.stdin.buffer, True, host)
    else:
        if mode & 0x80 or os.path.isdir(host):
            if create or not os.path.isdir(host):
                return E_PNNF if not create else E_BPNAM
            p = Path(None, False, host)
        else:
            exists = os.path.exists(host)
            if create and exists:
                return E_CEF
            if not create and not exists:
                return E_PNNF
            flags = {1: 'rb', 2: 'r+b', 3: 'r+b'}.get(mode & 3, 'rb')
            try:
                f = open(host, 'w+b' if create else flags)
            except OSError:
                return E_FNA
            p = Path(f, False, host)
    n = o.new_path(p)
    if n is None:
        return 200
    o.d(0, n)
    return 0


# I$Create: makes a new host file.
def _create(o):
    return _open(o, True)


# I$Close: closes a path.
def _close(o):
    n = o.d(0) & 0xFFFF
    p = o.paths.pop(n, None)
    if p is None:
        return E_BPNUM
    if p.f and not p.tty:
        p.f.close()
    return 0


# I$Dup: gives a second path number for the path in d0.w.
def _dup(o):
    p = o.path()
    if p is None:
        return E_BPNUM
    n = o.new_path(p)
    o.d(0, n)
    return 0


# I$Read (and I$ReadLn): reads to the buffer at a0.
def _read(o, line=False):
    p = o.path()
    if p is None or p.f is None:
        return E_BPNUM
    count = o.d(1)
    if p.tty:
        data = p.f.readline(count) if count else b''
        data = data.replace(b'\n', b'\r')
    elif line:
        data = bytearray()
        while len(data) < count:
            c = p.f.read(1)
            if not c:
                break
            data += c
            if c == b'\r':
                break
        data = bytes(data)
    else:
        data = p.f.read(count)
    if count and not data:
        return E_EOF
    o.uc.mem_write(o.a(0), data)
    o.d(1, len(data))
    return 0


# I$Read (and I$ReadLn): reads to the buffer at a0.
def _readln(o):
    return _read(o, True)


# I$Write (and I$WritLn): writes from the buffer at a0.
def _write(o, line=False):
    p = o.path()
    if p is None or p.f is None:
        return E_BPNUM
    data = bytes(o.uc.mem_read(o.a(0), o.d(1)))
    if line and b'\r' in data:
        data = data[:data.index(b'\r') + 1]
    n = len(data)
    if p.tty:
        # An SCF terminal ends a line with a carriage return and a line feed.
        data = data.replace(b'\r', b'\n')
    p.f.write(data)
    p.f.flush()
    o.d(1, n)
    return 0


# I$WritLn: writes one line, up to a carriage return.
def _writln(o):
    return _write(o, True)


# I$Seek: sets the file position to d1.l.
def _seek(o):
    p = o.path()
    if p is None:
        return E_BPNUM
    if p.f and not p.tty:
        p.f.seek(o.d(1))
    return 0


# I$Delete: deletes a host file or an empty directory.
def _delete(o):
    name = o.cstr(o.a(0)).decode('latin-1')
    try:
        if os.path.isdir(name):
            os.rmdir(name)
        else:
            os.unlink(name)
    except FileNotFoundError:
        return E_PNNF
    except OSError:
        return E_FNA
    return 0


# I$MakDir: makes a host directory.
def _makdir(o):
    name = o.cstr(o.a(0)).decode('latin-1')
    try:
        os.mkdir(name)
    except FileExistsError:
        return E_CEF
    except OSError:
        return E_PNNF
    return 0


# I$ChgDir: changes the current host directory.
def _chgdir(o):
    name = o.cstr(o.a(0)).decode('latin-1')
    try:
        os.chdir(name)
    except OSError:
        return E_PNNF
    return 0


# I$GetStt: the status calls that the C library uses.
def _getstt(o):
    p = o.path()
    if p is None:
        return E_BPNUM
    fn = o.d(1) & 0xFFFF
    if fn == SS_OPT:
        opt = bytearray(128)
        opt[0] = 0 if p.tty else 1      # PD_DTP: SCF or RBF
        o.uc.mem_write(o.a(0), bytes(opt))
        return 0
    if fn == SS_DEVNM:
        o.uc.mem_write(o.a(0), b'term\0' if p.tty else b'h0\0')
        return 0
    if p.tty:
        return E_UNKSVC
    if fn == SS_SIZE:
        o.d(2, os.fstat(p.f.fileno()).st_size if p.f else 0)
        return 0
    if fn == SS_POS:
        o.d(2, p.f.tell() if p.f else 0)
        return 0
    if fn == SS_EOF:
        here = p.f.tell()
        o.d(1, 0)
        return E_EOF if here >= os.fstat(p.f.fileno()).st_size else 0
    if fn == SS_FD:
        st = os.stat(p.name)
        t = time.gmtime(st.st_mtime)
        att = 0x1B | (0x80 if p.f is None else 0)
        fd = struct.pack('>BH5BBI3B', att, 0, t.tm_year - 1900, t.tm_mon,
                         t.tm_mday, t.tm_hour, t.tm_min, 1, st.st_size,
                         t.tm_year - 1900, t.tm_mon, t.tm_mday)
        n = min(o.d(2) & 0xFFFF, len(fd))
        o.uc.mem_write(o.a(0), fd[:n])
        return 0
    return E_UNKSVC


# I$SetStt: the status calls that the C library uses.
def _setstt(o):
    p = o.path()
    if p is None:
        return E_BPNUM
    fn = o.d(1) & 0xFFFF
    if fn == SS_SIZE and p.f and not p.tty:
        p.f.truncate(o.d(2))
        return 0
    if fn in (SS_OPT, SS_ATTR):
        return 0
    return E_UNKSVC


SYSCALLS = {
    0x00: _link, 0x06: _exit, 0x09: _unimplemented_ok, 0x0A: _sleep,
    0x0C: _id, 0x15: _time, 0x28: _srqmem, 0x29: _srtmem,
    0x82: _dup, 0x83: _create, 0x84: _open, 0x85: _makdir, 0x86: _chgdir,
    0x87: _delete, 0x88: _seek, 0x89: _read, 0x8A: _write, 0x8B: _readln,
    0x8C: _writln, 0x8D: _getstt, 0x8E: _setstt, 0x8F: _close,
}


# Reads the command line, runs the module and returns its exit status.
def main():
    ap = argparse.ArgumentParser(description='Run an OS-9/68K program module.')
    ap.add_argument('-v', action='store_true', help='print the system calls')
    ap.add_argument('--trace', action='store_true', help='print each instruction')
    ap.add_argument('--limit', type=int, default=0,
                    help='stop after this many instructions')
    ap.add_argument('--cpu', type=int, choices=(68000, 68020), default=68000,
                    help='the emulated CPU')
    ap.add_argument('module')
    ap.add_argument('params', nargs='*')
    args = ap.parse_args()
    params = (' '.join(args.params) + '\r').encode('latin-1')
    try:
        o = OS9(args.module, params, args.v, args.trace, args.cpu)
    except ModuleError as e:
        print('os9run: %s: error %d: %s' % (args.module, e.code, e),
              file=sys.stderr)
        return 255
    return o.run(args.limit)


if __name__ == '__main__':
    sys.exit(main())
