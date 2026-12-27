# Running programs

## Make a CD-i disc image

`tools/mkcdi.py` makes a CD-i disc image from your modules and files:

    python3 tools/mkcdi.py -o mydisc hello
    python3 tools/mkcdi.py -o mydisc --app CDI/game game data.bin=CDI/data.bin

The tool writes `mydisc.bin` (raw 2352-byte Mode 2 sectors) and
`mydisc.cue`. The disc has a disc label, a path table and a directory
tree. Each file goes in Form 1 data sectors. A file goes in the `CDI`
directory if you do not give its disc path. The application is the module
that the player starts. It is the first file if you do not give `--app`.

To make a CHD file for MAME, use `chdman` (in the `mame-tools` package):

    chdman createcd -i mydisc.cue -o mydisc.chd

mkcdi does not write real-time files (interleaved audio and video
sectors) yet. For programs that play streams, make a CD-i Bridge disc
with `tools/mkbridge.py` (refer to [Assets](assets.md)).

Obey these rules for a module on a CD-i disc:

- Give the module a name that has only letters, digits, `_`, `.` and
  `$`. OS-9 file names cannot have `-`.
- Give the module a name that is not the name of a module in the player
  ROM. For example, `nvr` is the NVRAM device descriptor. If the names
  are the same, the player starts the ROM module and not your module.
- The current directory of the program is the disc, which is read-only.
  To write files, use the NVRAM device, for example `/nvr/score.dat`.
  `/nvr` has a small size (8K on most players) and has no directories.
- Standard input, output and error are the serial port (`/t2`).

## On a CD-i player in MAME

The MAME `cdimono1` machine emulates the Philips CD-i 220 player. MAME
needs the ROMs of that player. **You must supply the ROMs yourself.** The
SDK does not include ROMs or tools to get them, because Philips CD-RTOS
cannot be redistributed. Do not put ROMs in this repository or in CI.

`tools/cdi-mame-run.py` runs a module on the player:

    python3 tools/cdi-mame-run.py --rompath ~/mame/roms hello

The tool does these steps:

1. It makes a disc image with mkcdi and chdman.
2. It starts MAME with the disc, with no window and no sound.
3. It selects "Play CD-i" in the player shell. CD-RTOS loads the module
   from the disc and starts it.
4. It copies the output of the program to your terminal. CD-RTOS sends
   standard output to the serial port of the SCC68070. A MAME Lua
   script reads each byte that the CPU writes to the UART.

The output stops when the program does not write for 5 emulated
seconds, or when the output has the text of `--until`, or after the
time limit of `--seconds` (120 seconds of emulated time). Usually a
program runs in less than 10 seconds of real time.

### Programs that draw

A program that uses the display usually writes nothing to the serial
port. Use these options to test it:

- `--snapshot FILE.png` saves a picture of the screen at the end of the
  run, `--settle` seconds (default 2) after the output stops.
- `--shots 30,40` saves pictures at these emulated times (in seconds from
  power-on) to `--shot-dir` as `shot-1.png`, `shot-2.png` and so on.
- `--input "31:0.3:b1;34:2:right"` gives controller input. Each event
  is TIME:DURATION:WHAT. WHAT is `b1`, `b2`, `b3`, `left`, `right`, `up`
  or `down`. The times are emulated seconds from power-on.
- `--bridge` makes a CD-i Bridge disc with `mkbridge.py`. Then all the
  files are in the root directory, and `.RTF` files are real-time files.

The player shell needs about 20 emulated seconds to start. The tool
clicks "Play CD-i" every 5 seconds until the first output. If you give
input events or pictures, the clicks stop 1 second before the first of
them. Thus give the first event at 30 seconds or later. For example, this command plays Rock Run:

    python3 tools/cdi-mame-run.py --rompath ~/mame/roms --bridge --seconds 41 \
        --input "31:0.3:b1;34:2:right;35:0.2:b1" --shots 30,40 \
        CDI_GAME.APP GFX.BIN SFX.BIN MUSIC.RTF FLIGHT.RTF

The exit status is 0 when the program writes output, or when MAME saves
all the pictures that you asked for.

### MAME

The tool needs MAME 0.264 or later and `chdman`. Use `--mame` and
`--chdman` if they are not on `PATH`. The `--system` option selects
another MAME machine. Only `cdimono1` starts discs in MAME 0.264. The
`cdimono2`, `cdi910` and `cdi490a` machines do not show the player shell
yet.

The 68070 CPU of the CD-i executes 68000 code only. Do not use
`-mcpu=68020` for a CD-i program.

## On other OS-9 systems

Put the module on a disk of an OS-9/68K system. The execute permission
must be set.

## In os9run

`tools/os9run.py` runs a program module in user mode on an emulated
68000 (the [Unicorn](https://www.unicorn-engine.org) engine). It is not a
CD-i emulator. It does the work of `F$Fork` and the system calls that the
C library uses. The terminal paths go to the host terminal. Other paths
are host files, relative to the current directory. Install Unicorn
first:

    pip install unicorn

Then run a program:

    python3 tools/os9run.py hello one two
    python3 tools/os9run.py -v sysinfo
    python3 tools/os9run.py --cpu 68020 abitest

The `-v` option shows each system call. The `--trace` option shows each
instruction. The exit status of `os9run` is the status that the program
gives to `F$Exit`.

os9run checks the module as the kernel does: the sync code, the header
parity, the CRC and the type. It refuses a module that has an error.

## Tests

`tests/run-tests.sh` builds the examples at three optimization levels,
for the 68000 and the 68020. Then it runs them in os9run:

    CC=/path/to/clang-retro/bin/clang tests/run-tests.sh

If you set `CDI_ROMPATH` to your ROM directory, the script also runs the
68000 modules on the player in MAME:

    CC=/path/to/clang-retro/bin/clang CDI_ROMPATH=~/mame/roms tests/run-tests.sh

On the player, `abitest` writes its files to `/nvr` and does not do the
directory checks, because `/nvr` has no directories.
