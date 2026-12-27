# What's not there yet

- Headers for the UCM (video and graphics) and CDFM (disc and audio)
  calls. [libcdi](libcdi.md) operates the video chip, the pointer, the
  audio processor and the streams for you. For other calls, use
  `os9_getstt()` and `os9_setstt()` with the codes in `<os9.h>`.
- Real-time files on a CD-i format disc (`mkcdi.py`). `mkbridge.py`
  writes them on a CD-i Bridge disc.
- Fast text drawing in libcdi. The text loop is in C, and clang makes it
  slower than GCC does (refer to [libcdi](libcdi.md#speed)).
- Plane B of the display, and NTSC players. libcdi uses plane A at
  384 x 280 (PAL).
- A data area larger than 64K.
- Trap handler modules, subroutine modules, device drivers and file
  managers. The startup code makes program modules only.
- FPU code, and C++ threads.
- Loading of C++ code modules from the disc when the program needs them.

## Values not examined on CD-RTOS

The system call codes and the error codes come from the OS-9 Technical
Manual (version 2.4). The examples operate on CD-RTOS in MAME (the
`cdimono1` machine, CD-i 220 ROMs): `hello`, `sysinfo` and `abitest`
at `-O0`, `-O2` and `-Os` give the correct output. These tests use the
calls of the C library: I/O paths, memory, time, signals and process
information. The SDK has not operated on a real CD-i player yet.

These call codes come from one source only: `F$Mem`, `F$SSpd`, `F$SchBit`, `F$AllBit`,
`F$DelBit`, `F$DFork`, `F$DExec`, `F$DExit`, `F$UAcct`, `F$CCtl` and
`F$Trans`. The subcodes of `F$Event` and `F$Alarm` are not in the
headers yet.
