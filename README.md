# cdi-sdk

[![built with clang-retro](https://clang-retro.github.io/assets/brand/badges/built-with.svg)](https://clang-retro.github.io/)

The CD-i SDK lets you make programs for the Philips CD-i with clang from
[clang-retro/llvm](https://github.com/clang-retro/llvm). The programs
operate on CD-RTOS, the operating system of the CD-i, and on other
OS-9/68K systems. The SDK has a C library, all of the OS-9 system calls,
the C++ library, and libcdi for the display, the controller, sound and
video. You can redistribute all of the files of this repository.

## Get started

- [Install the compiler and the SDK](docs/install.md). One command
  installs them on Linux. A Docker image is also available.
- [Make a disc image and run it in MAME](docs/running.md).
- [Start a CMake project](docs/cmake.md).
- [Build the sysroot yourself](docs/building.md).

## Documentation

- [Using the SDK](docs/using.md)
- [libcdi: display, controller, sound and streams](docs/libcdi.md)
- [Assets and CD-i Bridge discs](docs/assets.md)
- [The program module format](docs/modules.md)
- [Not done yet](docs/status.md)
- [Documentation site](https://clang-retro.github.io/cdi-sdk/)

## License

The SDK is under the Apache License v2.0 with LLVM Exceptions, the
license of the LLVM Project. libcdi and the asset tools come from the CD-i toolkit and are
under the MIT license. Refer to [LICENSE](LICENSE) and
[docs/license.md](docs/license.md).
