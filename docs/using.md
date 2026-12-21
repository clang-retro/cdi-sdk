# Using the SDK

The clang-retro toolchain package has the sysroot in `m68k-cdi/`, next
to `bin/`. Compile a program with these commands:

    clang --target=m68k-cdi -O2 hello.c -o hello
    clang --target=m68k-cdi -mcpu=68020 -O2 game.c -o game

The driver links `crt0.o`, `libc.a`, `libcdi.a` and the builtins with
`ld.lld --emit-relocs` and the `os9.ld` script of the sysroot. Then
`llvm-elf2os9` changes the ELF file into an OS-9 program module. The
module name is the name of the output file. Code is for the 68000 if
you do not use `-mcpu=`. The CD-i has a SCC68070 CPU, which runs 68000
code.

## Code and data

An OS-9 program module is reentrant: many processes can use one copy of
the module. The kernel gives each process its own data area. Thus the
code must not contain absolute addresses. clang makes code that obeys
these rules:

- Calls are relative to the program counter (PC), with a 16-bit
  displacement. If a function is more than 32K away, the linker puts a
  small thunk near the call. The thunk jumps to the function.
- Constant data that has no addresses in it stays in the module. The
  code gets its address relative to the PC, with a 32-bit offset
  (`lea (L,%pc),%a0` and `adda.l #sym-L,%a0`). The addresses of functions
  and the jump tables of `switch` statements use the same method.
- All other data is in the data area. The code reads it with a 16-bit
  offset from `a6`. The kernel sets `a6` to the start of the data area
  plus 0x8000. Do not change `a6` in assembly code.
- Pointers in initialized data are correct when the program starts. The
  kernel adjusts them from the table of initialized references in the
  module.
- The code reads the address of an undefined weak symbol from a pointer
  in the data area. Thus the address is NULL, as in C.

The data area (initialized data, bss and pointer constants) can be 64K
at most. Use `malloc` for larger data. The code has no size limit.

The ABI is that of gcc for the other 68k targets: `int` is 32 bits,
items of 2 bytes or more are aligned to 2, the result is in `d0` (also
for pointers), and the struct-return pointer is in `a1`. The frame
pointer is `a5`, because `a6` holds the data area. `long double` is the
same as `double`. There is no FPU code. Floating point is done in
software.

## C programs

- `main(argc, argv)` gets the parameter string, divided at spaces.
  `argv[0]` is the module name.
- `malloc` uses one memory block from the kernel (`F$SRqMem`). The C
  library gets the block when the program first needs memory. If you
  define `long _heapsize = ...;`, the block has that size. If not, the
  block is the largest free block less 64K. The 64K stays free for the
  system and for other processes.
- The stack size is 8K. To change it, link with
  `-Wl,--defsym=__os9_stack_size=16384`. Use `__os9_edition` the same
  way to set the module edition.
- `printf`, files (`fopen`, `open`, `stat`, `mkdir`, `chdir`, `unlink`,
  `rmdir`) and time (`time`, `clock_gettime`, `nanosleep`) work as in
  POSIX. Paths are OS-9 paths (`/h0/CMDS/prog`, `data/file`).
- OS-9 ends lines with a carriage return (CR). On a terminal (SCF)
  path, the C library writes `\n` as CR and reads CR as `\n`. Files on
  disk (RBF) are binary: there is no translation.
- `stdin`, `stdout` and `stderr` are paths 0, 1 and 2.

## C++ programs

Compile a C++ program with `clang++`:

    clang++ --target=m68k-cdi -O2 game.cpp -o game

The C++ library is libc++, with libc++abi. It has the containers,
strings, algorithms, iostreams, `<format>` and `<filesystem>`. It has no
threads and no time zone database.

`std::atomic` and `std::atomic_flag` operate. The 68000 has no
compare-and-swap instruction, so clang calls library functions
(`__sync_*` and `__atomic_*`) for them. The C library has these
functions. An OS-9 process has one thread, so they use plain loads and
stores. They
are not atomic when a signal intercept routine interrupts them. Do not
change the same atomic object in the program and in its intercept
routine.

By default, C++ exceptions and RTTI are off, because the CD-i has 1M of
RAM. To use them, add `-fexceptions -frtti`:

    clang++ --target=m68k-cdi -O2 -fexceptions -frtti game.cpp -o game

With `-fexceptions`, the driver links the libraries of `lib/eh` and
libunwind. The unwind tables go in the module, after the read-only
data. They do not use the data area. The tables hold link addresses.
libunwind changes each address to the run-time address when it reads
the tables. It does not change the tables.

Obey these size limits:

- The data area can be at most 64K. The unwind tables are not in it.
- The linker removes the functions that a program does not use. A
  program with containers and strings is approximately 35K. Iostreams
  add approximately 150K, for the locales. Use `printf` if memory is
  small.
- Exceptions and RTTI add approximately 60K of code: libunwind, the
  exception support of libc++abi and the parts of libc++ that throw.

## System calls

`#include <os9calls.h>` and call `os9_open()`, `os9_read()`,
`os9_time()` and the other functions. Each function makes one system
call (`trap #0` and the call code). The function returns 0, or the OS-9
error code if the call fails. Each output is a pointer, which can be
NULL. Refer to the comment above each function for its registers.

`#include <os9.h>` for the error codes (`E_PNNF`), the `I$GetStt` and
`I$SetStt` codes (`SS_Opt`) and the module header
(`struct os9_modhdr`). `libcdi.a` has these functions:

- `os9_getstt()` and `os9_setstt()` make a status call with all
  registers in a `struct os9_regs`. Use them for the CD-RTOS drivers
  (video, audio, disc), which have their own status codes.
- `os9_gs_size()`, `os9_gs_opt()`, `os9_ss_attr()` and other functions
  make the usual status calls.
- `os9_intercept()` sets a C function to receive signals (`F$Icpt`).
- `os9_event()` and `os9_alarm()` make `F$Event` and `F$Alarm` calls.
- `os9_module()` gives the program module, and `os9_modname()` gives
  its name.
