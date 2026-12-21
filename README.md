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

Install the compiler and the Philips CD-i sysroot with one command
(Linux x86_64):

```sh
curl -fsSL https://clang-retro.github.io/install.sh | sh -s -- cdi
export PATH="$HOME/.local/opt/clang-retro/bin:$PATH"
clang --config=cdi.cfg -O2 hello.c -o hello
python3 tools/mkcdi.py -o hello hello      # hello.bin and hello.cue
```

Or use the Docker image (any host that runs Docker):

```sh
docker run --rm -v "$PWD:/src" ghcr.io/clang-retro/cdi clang -O2 hello.c -o hello
```

The programs are tested on CD-RTOS in MAME, with ROMs that you supply.
Refer to [Installing](docs/install.md) for all of the options, and to
[Building](docs/building.md) to build the sysroot yourself.

To start a CMake project, use the [CMake template](https://github.com/clang-retro/cmake-template):

```sh
cmake -B build -DCLANG_RETRO_TARGET=cdi
cmake --build build
```

Refer to [Start a CMake project](docs/cmake.md).

## Documentation

- [Installing](docs/install.md)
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
