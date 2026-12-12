# Building the sysroot

Build the sysroot with this command:

    BIN=/path/to/clang-retro/bin LLVM_SRC=llvm PICOLIBC_SRC=picolibc \
        ./build-sysroot.sh m68k-cdi

`BIN` is the directory with `clang` and the other LLVM tools.
`LLVM_SRC` and `PICOLIBC_SRC` are checkouts of clang-retro/llvm and
clang-retro/picolibc. The script needs `meson`, `ninja` and `cmake`.

`tools/gen-os9.py` writes `include/os9calls.h` from its table of system
calls:

    python3 tools/gen-os9.py > include/os9calls.h
