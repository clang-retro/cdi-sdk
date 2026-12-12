# Running programs

## On a CD-i or in an emulator

Put the module on a CD-i disc, or on a disk of an OS-9 system. The
execute permission must be set. On a CD-i player, CD-RTOS starts the
first program of the disc. That program can start other modules.

The MAME `cdimono1` machine emulates a CD-i player. It needs the ROMs of
a Philips player. The SDK does not include ROMs or tools to get them,
because Philips CD-RTOS cannot be redistributed.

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
