# cdi-sdk

[![built with clang-retro](https://clang-retro.github.io/assets/brand/badges/built-with.svg)](https://clang-retro.github.io/)

The CD-i SDK lets you make programs for the Philips CD-i with clang from
[clang-retro/llvm](https://github.com/clang-retro/llvm). The programs are
OS-9/68K program modules. They operate on CD-RTOS, the OS-9 of the CD-i,
and on other OS-9/68K systems. The SDK has a C library, all of the
OS-9 system calls, libc++ from LLVM for C++, and libcdi for the display,
the controller, sound and video. You can redistribute all of the files
of this repository.

## Quick start

The sysroot is in the clang-retro toolchain package. Compile a program
with this command:

    clang --target=m68k-cdi -O2 hello.c -o hello
    python3 tools/mkcdi.py -o hello hello      # hello.bin and hello.cue

The programs are tested on CD-RTOS in MAME, with ROMs that you supply.

## Documentation

- [Using the SDK](docs/using.md)
- [Running programs, disc images and MAME](docs/running.md)
- [libcdi: display, controller, sound and streams](docs/libcdi.md)
- [Assets and CD-i Bridge discs](docs/assets.md)
- [Building the sysroot](docs/building.md)
- [The program module format](docs/modules.md)
- [Not there yet](docs/status.md)
- [Documentation site](https://clang-retro.github.io/cdi-sdk/)

## License

The SDK is under the Apache License v2.0 with LLVM Exceptions, the
license of the LLVM Project. libcdi and the asset tools come from the
CD-i toolkit and are under the MIT license.
Refer to [LICENSE](LICENSE) and [docs/license.md](docs/license.md).
