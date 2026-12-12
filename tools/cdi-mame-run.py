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
(default 120). The exit status is 0 if the program wrote something, or if MAME took all
the pictures that you asked for (and the output has TEXT, if given). It is
1 otherwise.

With --snapshot PNG, MAME saves a picture of the screen to PNG. The
picture is taken --settle emulated seconds (default 2) after the end of
the output, before MAME stops. Use it to test programs that draw.

--input gives controller input, as "TIME:DURATION:WHAT;..." in emulated
seconds from power-on. WHAT is b1, b2, b3, left, right, up or down.
--shots gives the times ("TIME,TIME,...") of more pictures, which go to
the --shot-dir directory as shot-1.png, shot-2.png and so on. The clicks
on "Play CD-i" stop at the first output, or 1 second before the first
input event or picture.

--bridge makes a CD-i Bridge disc (mkbridge.py) in place of a CD-i disc
(mkcdi.py). On a Bridge disc all files are in the root directory, and
files with names that end in .RTF are real-time files (mkstream.py).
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
local P = manager.machine.ioport.ports
local btn = P[":MOUSEBTN"].fields["Button 1"]
local btns = { b1 = btn, b2 = P[":MOUSEBTN"].fields["Button 2"], b3 = P[":MOUSEBTN"].fields["Button 3"] }
local mx, my = P[":MOUSEX"].fields["Mouse X"], P[":MOUSEY"].fields["Mouse Y"]
local frame, last, text, started, done = 0, 0, "", false, 0
local events, shots, si, nshot = {}, {}, 1, 0
for t, d, w in string.gmatch(INPUT, "([%d%.]+):([%d%.]+):(%a+%d?)") do
  table.insert(events, { t = tonumber(t), d = tonumber(d), w = w })
end
for t in string.gmatch(SHOTS, "([%d%.]+)") do table.insert(shots, tonumber(t)) end
table.sort(shots)
local first = 1e9
if #events > 0 then first = math.min(first, events[1].t) end
if #shots > 0 then first = math.min(first, shots[1]) end
-- MAME takes the mouse value as a position and ignores values below the
-- start, so the position starts high.
local px, py, BASE = 0, 0, 4096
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
  local t = manager.machine.time:as_double()
  -- Click "Play CD-i" every 5 seconds until the program starts. The clicks
  -- stop 1 second before the first event, so that no click goes to the
  -- program. A click that started is always released.
  local clicking = not started and t < first - 1
  if clicking and frame >= 300 and frame % 250 == 0 then btn:set_value(1) end
  if frame >= 300 and frame % 250 == 10 then btn:set_value(0) end
  if t >= first then
    local on = { b1 = 0, b2 = 0, b3 = 0 }
    local dx, dy = 0, 0
    for _, e in ipairs(events) do
      if t >= e.t and t < e.t + e.d then
        if on[e.w] then on[e.w] = 1
        elseif e.w == "left" then dx = -8 elseif e.w == "right" then dx = 8
        elseif e.w == "up" then dy = -8 elseif e.w == "down" then dy = 8 end
      end
    end
    for k, f in pairs(btns) do f:set_value(on[k]) end
    px = px + dx; py = py + dy
  end
  -- Set the mouse in each frame from the start, so that the first value
  -- is not a jump of the pointer.
  if t > 0.5 then mx:set_value(BASE + px); my:set_value(BASE + py) end
  if si <= #shots and t >= shots[si] then
    si = si + 1; nshot = nshot + 1
    manager.machine.video:snapshot()
  end
  if done == 0 and ((UNTIL ~= "" and string.find(text, UNTIL, 1, true)) or
     (started and frame - last > QUIET and si > #shots) or frame > LIMIT) then
    done = frame
    out:close()
  end
  if done > 0 and (not SNAP or frame - done >= SETTLE) then
    if SNAP then manager.machine.video:snapshot() end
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
    ap.add_argument('--snapshot', help='save a picture of the screen to this PNG file')
    ap.add_argument('--settle', type=float, default=2, help='seconds before the snapshot')
    ap.add_argument('--input', default='', help='controller input: TIME:DURATION:WHAT;...')
    ap.add_argument('--shots', default='', help='times of more pictures: TIME,TIME,...')
    ap.add_argument('--shot-dir', default='.', help='directory for the pictures of --shots')
    ap.add_argument('--bridge', action='store_true', help='make a CD-i Bridge disc')
    ap.add_argument('module')
    ap.add_argument('files', nargs='*', help='other files for the CDI directory')
    a = ap.parse_args()

    with tempfile.TemporaryDirectory(prefix='cdi-mame-') as tmp:
        name = os.path.basename(a.module)
        disc = os.path.join(tmp, 'disc')
        if a.bridge:
            subprocess.run([sys.executable, os.path.join(HERE, 'mkbridge.py'), disc,
                            'CLANG_RETRO', a.module] + a.files,
                           check=True, stdout=subprocess.DEVNULL)
        else:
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
            f.write('SNAP = %s\nSETTLE = %d\nINPUT = %s\nSHOTS = %s\n'
                    % ('true' if a.snapshot else 'false', int(a.settle * 50),
                       lua_string(a.input), lua_string(a.shots)))
            f.write(LUA)
        env = dict(os.environ, SDL_VIDEODRIVER=os.environ.get('SDL_VIDEODRIVER', 'dummy'))
        subprocess.run([a.mame, a.system, '-rompath', a.rompath, '-cdrom', disc + '.chd',
                        '-sound', 'none', '-video', 'soft', '-window', '-nothrottle',
                        '-skip_gameinfo', '-seconds_to_run', str(int(a.seconds + a.settle) + 60),
                        '-snapshot_directory', tmp, '-snapname', 'shot%i',
                        '-autoboot_script', lua],
                       env=env, cwd=tmp, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        text = b''
        if os.path.exists(outfile):
            with open(outfile, 'rb') as f:
                text = f.read()
        # MAME numbers the pictures: shot0000.png, shot0001.png and so on.
        # The pictures of --shots come first, then the one of --snapshot.
        pics = sorted(f for f in os.listdir(tmp) if f.startswith('shot') and f.endswith('.png'))
        nshots = len([t for t in a.shots.split(',') if t.strip()])
        for i, f in enumerate(pics[:nshots]):
            shutil.copyfile(os.path.join(tmp, f), os.path.join(a.shot_dir, 'shot-%d.png' % (i + 1)))
        if a.snapshot and len(pics) > nshots:
            shutil.copyfile(os.path.join(tmp, pics[nshots]), a.snapshot)
        sys.stdout.write(text.replace(b'\r', b'\n').decode('latin-1'))
        # A program that only draws passes when MAME took its pictures.
        drew = (nshots > 0 or a.snapshot) and len(pics) >= nshots + (1 if a.snapshot else 0)
        ok = (bool(text) or drew) and (not a.until or a.until.encode() in text)
        return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
