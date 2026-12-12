# Building the sysroot

Build the sysroot with this command:

    BIN=/path/to/clang-retro/bin LLVM_SRC=llvm PICOLIBC_SRC=picolibc \
        ./build-sysroot.sh m68k-cdi

`BIN` is the directory with `clang` and the other LLVM tools.
`LLVM_SRC` and `PICOLIBC_SRC` are checkouts of clang-retro/llvm and
clang-retro/picolibc. The script needs `meson`, `ninja` and `cmake`.

The script also runs `build-libcxx.sh`, which builds the C++ libraries
from `LLVM_SRC`:

- `include/c++/v1`: the libc++ headers.
- `lib/libc++.a` and `lib/libc++abi.a`: the libraries without exceptions
  or RTTI (the default).
- `lib/eh/`: libc++, libc++abi and libunwind with exceptions and RTTI,
  for `-fexceptions`.

To leave out the C++ libraries, set `CXX=no`.

`tools/gen-os9.py` writes `include/os9calls.h` from its table of system
calls:

    python3 tools/gen-os9.py > include/os9calls.h
