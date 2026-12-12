#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
"""Run an OS-9 program module on an emulated CD-i player in MAME.

cdi-mame-run puts the module on a disc image (with mkcdi.py and chdman),
starts MAME with the disc, selects "Play CD-i" in the player shell, and
prints what the program writes to its standard output. CD-RTOS sends
standard output to the serial port of the SCC68070; a MAME Lua script
reads the bytes that the CPU writes to the UART transmit register.

You must supply the player ROMs (for example the cdimono1 set) yourself.
They are not part of cdi-sdk, and cdi-sdk does not download them.

    cdi-mame-run.py --rompath DIR [--system cdimono1] [--until TEXT]
                    [--seconds N] MODULE [FILE ...]

The output ends when TEXT is seen, when the program is quiet for 5
emulated seconds after its first output, or after N emulated seconds
(default 120). The exit status is 0 if the program wrote something (and
TEXT, if given), and 1 otherwise.
"""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))

# The Lua script for MAME. It clicks the pointer button (the pointer starts
# on "Play CD-i") until the program writes to the UART, copies the bytes
# written to the transmit register (0x80002019) to a file, and stops MAME
# at the end of the output.
LUA = r'''
local out = io.open(OUTFILE, "wb")
local cpu = manager.machine.devices[":maincpu"]
local space = cpu.spaces["program"]
local btn = manager.machine.ioport.ports[":MOUSEBTN"].fields["Button 1"]
local frame, last, text, started = 0, 0, "", false
tap = space:install_write_tap(0x80002018, 0x8000201b, "uart", function(offset, data, mask)
  if offset == 0x80002018 and (mask & 0xff) ~= 0 then
    local c = data & 0xff
    if started or (c >= 32 and c < 127) then
      started = true
      out:write(string.char(c)); out:flush()
      text = text .. string.char(c)
      last = frame
    end
  end
end)
emu.register_frame_done(function()
  frame = frame + 1
  if not started and frame >= 300 and frame % 250 == 0 then btn:set_value(1) end
  if not started and frame >= 300 and frame % 250 == 10 then btn:set_value(0) end
  if (UNTIL ~= "" and string.find(text, UNTIL, 1, true)) or
     (started and frame - last > QUIET) or frame > LIMIT then
    out:close()
    manager.machine:exit()
  end
end)
'''


def lua_string(s):
    """Returns S as a Lua string literal."""
    return '"' + ''.join('\\%03d' % b for b in s.encode('utf-8')) + '"'


def main():
    """Builds the disc, runs MAME and prints the output of the program."""
    ap = argparse.ArgumentParser(description='Run an OS-9 module in MAME.')
    ap.add_argument('--rompath', required=True, help='MAME ROM directory (your own ROMs)')
    ap.add_argument('--system', default='cdimono1', help='MAME system name')
    ap.add_argument('--mame', default=shutil.which('mame') or '/usr/games/mame')
    ap.add_argument('--chdman', default=shutil.which('chdman') or 'chdman')
    ap.add_argument('--until', default='', help='stop when the output has this text')
    ap.add_argument('--seconds', type=int, default=120, help='emulated time limit')
    ap.add_argument('module')
    ap.add_argument('files', nargs='*', help='other files for the CDI directory')
    a = ap.parse_args()

    with tempfile.TemporaryDirectory(prefix='cdi-mame-') as tmp:
        name = os.path.basename(a.module)
        disc = os.path.join(tmp, 'disc')
        subprocess.run([sys.executable, os.path.join(HERE, 'mkcdi.py'), '-o', disc,
                        '%s=CDI/%s' % (a.module, name)] + a.files,
                       check=True, stdout=subprocess.DEVNULL)
        subprocess.run([a.chdman, 'createcd', '-i', disc + '.cue', '-o', disc + '.chd', '-f'],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        outfile = os.path.join(tmp, 'uart.txt')
        lua = os.path.join(tmp, 'run.lua')
        with open(lua, 'w') as f:
            f.write('OUTFILE = %s\nUNTIL = %s\nQUIET = %d\nLIMIT = %d\n'
                    % (lua_string(outfile), lua_string(a.until), 5 * 50, a.seconds * 50))
            f.write(LUA)
        env = dict(os.environ, SDL_VIDEODRIVER=os.environ.get('SDL_VIDEODRIVER', 'dummy'))
        subprocess.run([a.mame, a.system, '-rompath', a.rompath, '-cdrom', disc + '.chd',
                        '-sound', 'none', '-video', 'soft', '-window', '-nothrottle',
                        '-skip_gameinfo', '-seconds_to_run', str(a.seconds + 60),
                        '-autoboot_script', lua],
                       env=env, cwd=tmp, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        text = b''
        if os.path.exists(outfile):
            with open(outfile, 'rb') as f:
                text = f.read()
        sys.stdout.write(text.replace(b'\r', b'\n').decode('latin-1'))
        ok = bool(text) and (not a.until or a.until.encode() in text)
        return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
