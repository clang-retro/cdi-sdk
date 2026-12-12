# What's not there yet

- CD-i media: the UCM (video and graphics), the CDFM (disc and audio)
  and the pointer device. You can make these calls with `os9_getstt()`
  and `os9_setstt()`. But the SDK does not have headers with their
  function codes and structures yet.
- A tool to make a CD-i disc image.
- A data area larger than 64K.
- Trap handler modules, subroutine modules, device drivers and file
  managers. The startup code makes program modules only.
- FPU code, and C++ (libc++).

## Values not examined on real hardware

The system call codes and the error codes come from the OS-9 Technical
Manual (version 2.4). The SDK has not operated on a real CD-i player
yet. The tests use os9run, which follows the manual. These call codes
come from one source only: `F$Mem`, `F$SSpd`, `F$SchBit`, `F$AllBit`,
`F$DelBit`, `F$DFork`, `F$DExec`, `F$DExit`, `F$UAcct`, `F$CCtl` and
`F$Trans`. The subcodes of `F$Event` and `F$Alarm` are not in the
headers yet.
