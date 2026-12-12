#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
#
# Build the C++ libraries of the m68k-cdi sysroot, for the 68000:
#
#   OUT/include/c++/v1     the libc++ headers
#   OUT/lib/libc++.a       libc++ and libc++abi without exceptions or RTTI
#   OUT/lib/libc++abi.a    (the default: clang++ for m68k-cdi uses
#                          -fno-exceptions -fno-rtti)
#   OUT/lib/eh/            libc++, libc++abi and libunwind with exceptions
#                          and RTTI, for -fexceptions
#
#   BIN=... LLVM_SRC=... ./build-libcxx.sh OUT
#
#   BIN       directory with clang, clang++, llvm-ar and the other tools
#   LLVM_SRC  clang-retro/llvm checkout (runtimes, libcxx, libcxxabi,
#             libunwind)
#   WORK      build directory (default: ./build-cdi)
#
# OUT must already have picolibc and the builtins (build-sysroot.sh). The
# libraries have no threads, no time zone database and no random device.
set -e
out=${1:?usage: build-libcxx.sh OUT}
: "${BIN:?set BIN}" "${LLVM_SRC:?set LLVM_SRC}"
WORK=${WORK:-$PWD/build-cdi}
mkdir -p "$WORK"
out=$(cd "$out" && pwd) WORK=$(cd "$WORK" && pwd)

# build_runtimes NAME EH: builds libc++ and libc++abi (and libunwind if EH
# is ON) into $WORK/install-NAME.
build_runtimes() {
  name=$1 eh=$2
  runtimes="libcxx;libcxxabi"
  ehflags=-fno-exceptions
  if [ "$eh" = ON ]; then
    runtimes="libunwind;libcxx;libcxxabi"
    ehflags=-fexceptions
  fi
  rm -rf "$WORK/$name" "$WORK/install-$name"
  cmake -G Ninja -S "$LLVM_SRC/runtimes" -B "$WORK/$name" \
    -DLLVM_ENABLE_RUNTIMES="$runtimes" \
    -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_BUILD_TYPE=MinSizeRel \
    -DCMAKE_C_COMPILER="$BIN/clang" -DCMAKE_CXX_COMPILER="$BIN/clang++" \
    -DCMAKE_ASM_COMPILER="$BIN/clang" \
    -DCMAKE_C_COMPILER_TARGET=m68k-cdi -DCMAKE_CXX_COMPILER_TARGET=m68k-cdi \
    -DCMAKE_ASM_COMPILER_TARGET=m68k-cdi \
    -DCMAKE_C_FLAGS="-mcpu=68000 --sysroot=$out -ffunction-sections -fdata-sections $ehflags" \
    -DCMAKE_CXX_FLAGS="-mcpu=68000 --sysroot=$out -ffunction-sections -fdata-sections -frtti -D_GNU_SOURCE $ehflags" \
    -DCMAKE_ASM_FLAGS="-mcpu=68000" \
    -DCMAKE_AR="$BIN/llvm-ar" -DCMAKE_RANLIB="$BIN/llvm-ranlib" \
    -DCMAKE_NM="$BIN/llvm-nm" \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DCMAKE_INSTALL_PREFIX="$WORK/install-$name" \
    -DLIBUNWIND_ENABLE_SHARED=OFF -DLIBUNWIND_ENABLE_THREADS=OFF \
    -DLIBUNWIND_IS_BAREMETAL=ON -DLIBUNWIND_INCLUDE_TESTS=OFF \
    -DLIBUNWIND_USE_COMPILER_RT=ON \
    -DLIBCXX_ENABLE_SHARED=OFF -DLIBCXX_ENABLE_EXCEPTIONS=$eh \
    -DLIBCXX_ENABLE_RTTI=$eh -DLIBCXX_ENABLE_THREADS=OFF \
    -DLIBCXX_ENABLE_MONOTONIC_CLOCK=OFF -DLIBCXX_ENABLE_LOCALIZATION=ON \
    -DLIBCXX_ENABLE_WIDE_CHARACTERS=ON -DLIBCXX_ENABLE_UNICODE=ON \
    -DLIBCXX_ENABLE_FILESYSTEM=ON -DLIBCXX_ENABLE_RANDOM_DEVICE=OFF \
    -DLIBCXX_ENABLE_TIME_ZONE_DATABASE=OFF -DLIBCXX_INCLUDE_BENCHMARKS=OFF \
    -DLIBCXX_INCLUDE_TESTS=OFF -DLIBCXX_USE_COMPILER_RT=ON \
    -DLIBCXX_CXX_ABI=libcxxabi -DRUNTIMES_USE_LIBC=picolibc \
    -DLIBCXXABI_ENABLE_SHARED=OFF -DLIBCXXABI_ENABLE_EXCEPTIONS=$eh \
    -DLIBCXXABI_ENABLE_THREADS=OFF -DLIBCXXABI_BAREMETAL=ON \
    -DLIBCXXABI_NON_DEMANGLING_TERMINATE=ON \
    -DLIBCXXABI_USE_LLVM_UNWINDER=$eh -DLIBCXXABI_ENABLE_STATIC_UNWINDER=$eh \
    -DLIBCXXABI_USE_COMPILER_RT=ON -DLIBCXXABI_INCLUDE_TESTS=OFF \
    >"$WORK/$name.log" 2>&1 || { tail -20 "$WORK/$name.log"; exit 1; }
  targets="install-cxx install-cxxabi"
  [ "$eh" = ON ] && targets="$targets install-unwind"
  ninja -C "$WORK/$name" $targets >>"$WORK/$name.log" 2>&1 ||
    { grep -E 'error|FAILED' "$WORK/$name.log" | head -20; exit 1; }
}

build_runtimes libcxx OFF
mkdir -p "$out/include/c++"
rm -rf "$out/include/c++/v1"
cp -R "$WORK/install-libcxx/include/c++/v1" "$out/include/c++/v1"
cp "$WORK/install-libcxx/lib/libc++.a" "$WORK/install-libcxx/lib/libc++abi.a" \
  "$out/lib/"

build_runtimes libcxx-eh ON
mkdir -p "$out/lib/eh"
cp "$WORK/install-libcxx-eh/lib/libc++.a" \
  "$WORK/install-libcxx-eh/lib/libc++abi.a" \
  "$WORK/install-libcxx-eh/lib/libunwind.a" "$out/lib/eh/"
echo "C++ libraries written to $out"
