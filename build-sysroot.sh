#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
#
# Build the m68k-cdi sysroot: picolibc with its OS-9 layer, the compiler-rt
# builtins, the OS-9 headers (os9.h, os9calls.h), libcdi.a and the C++
# libraries (build-libcxx.sh), all for the 68000 (the SCC68070 of the CD-i
# runs 68000 code).
#
#   BIN=... LLVM_SRC=... PICOLIBC_SRC=... ./build-sysroot.sh OUT
#
#   BIN           directory with clang, llvm-ar and the other LLVM tools
#   LLVM_SRC      clang-retro/llvm checkout (compiler-rt, and runtimes,
#                 libcxx, libcxxabi and libunwind for C++)
#   PICOLIBC_SRC  clang-retro/picolibc checkout
#   WORK          build directory (default: ./build-cdi)
#   CXX           "no" to leave out the C++ libraries
#
# OUT gets include/, lib/crt0.o, lib/os9.ld, lib/libc.a, lib/libm.a,
# lib/libcdi.a, lib/libclang_rt.builtins.a, and include/c++/v1,
# lib/libc++.a, lib/libc++abi.a and lib/eh/. Everything in it can be
# redistributed.
set -e
out=${1:?usage: build-sysroot.sh OUT}
: "${BIN:?set BIN}" "${LLVM_SRC:?set LLVM_SRC}" "${PICOLIBC_SRC:?set PICOLIBC_SRC}"
here=$(cd "$(dirname "$0")" && pwd)
WORK=${WORK:-$PWD/build-cdi}
mkdir -p "$out/include" "$out/lib" "$WORK"
out=$(cd "$out" && pwd) WORK=$(cd "$WORK" && pwd)
PATH=$BIN:$PATH
export PATH

# picolibc, with its malloc on top of the OS-9 layer's sbrk.
rm -rf "$WORK/picolibc" "$WORK/picolibc-install"
meson setup "$WORK/picolibc" "$PICOLIBC_SRC" \
  --cross-file "$PICOLIBC_SRC/scripts/cross-clang-m68k-cdi.txt" \
  -Dos-os9=true -Dmultilib=false -Dpicocrt=false \
  -Dsemihost=false -Dtests=false -Dposix-console=true -Dsingle-thread=true \
  -Dthread-local-storage=false -Dspecsdir=none \
  --prefix="$WORK/picolibc-install" >"$WORK/picolibc.log" 2>&1 ||
  { tail -20 "$WORK/picolibc.log"; exit 1; }
ninja -C "$WORK/picolibc" install >>"$WORK/picolibc.log" 2>&1 ||
  { grep -E 'error|FAILED' "$WORK/picolibc.log" | head -20; exit 1; }
cp -R "$WORK/picolibc-install/include/." "$out/include/"
for f in crt0.o os9.ld libc.a libm.a; do
  cp "$WORK/picolibc-install/lib/$f" "$out/lib/"
done

# compiler-rt builtins: 32-bit multiply and divide (the 68000 has only
# 16-bit ones), 64-bit arithmetic and soft float.
cmake -G Ninja -S "$LLVM_SRC/compiler-rt/lib/builtins" -B "$WORK/builtins" \
  -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$BIN/clang" -DCMAKE_ASM_COMPILER="$BIN/clang" \
  -DCMAKE_CXX_COMPILER="$BIN/clang++" \
  -DCMAKE_C_COMPILER_TARGET=m68k-cdi \
  -DCMAKE_CXX_COMPILER_TARGET=m68k-cdi \
  -DCMAKE_ASM_COMPILER_TARGET=m68k-cdi \
  -DCMAKE_C_FLAGS="-mcpu=68000" -DCMAKE_ASM_FLAGS="-mcpu=68000" \
  -DCMAKE_AR="$BIN/llvm-ar" -DCMAKE_RANLIB="$BIN/llvm-ranlib" \
  -DCMAKE_NM="$BIN/llvm-nm" \
  -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
  -DCOMPILER_RT_DEFAULT_TARGET_ONLY=ON -DCOMPILER_RT_BAREMETAL_BUILD=ON \
  -DCOMPILER_RT_OS_DIR=cdi -DLLVM_CMAKE_DIR="$BIN/../lib/cmake/llvm" \
  >"$WORK/builtins.log" 2>&1 ||
  { tail -20 "$WORK/builtins.log"; exit 1; }
ninja -C "$WORK/builtins" >>"$WORK/builtins.log" 2>&1 ||
  { grep -E 'error|FAILED' "$WORK/builtins.log" | head -20; exit 1; }
cp "$WORK/builtins/lib/cdi/libclang_rt.builtins-m68k.a" \
   "$out/lib/libclang_rt.builtins.a"

# The OS-9 headers and libcdi.
cp -R "$here/include/." "$out/include/"
rm -rf "$WORK/cdi" && mkdir -p "$WORK/cdi"
for f in "$here"/lib/*.c "$here"/lib/*.S; do
  "$BIN/clang" --target=m68k-cdi -mcpu=68000 -Os -Wall -Werror \
    --sysroot="$out" -ffunction-sections -c "$f" \
    -o "$WORK/cdi/$(basename "$f").o"
done
# The display, controller, sound and stream functions (lib/kit, from the
# CD-i toolkit). The drawing loops must be fast, so they use -O2.
for f in "$here"/lib/kit/*.c "$here"/lib/kit/*.S; do
  "$BIN/clang" --target=m68k-cdi -mcpu=68000 -O2 -Wall -Werror \
    --sysroot="$out" -ffunction-sections -c "$f" \
    -o "$WORK/cdi/kit-$(basename "$f").o"
done
rm -f "$out/lib/libcdi.a"
"$BIN/llvm-ar" rcs "$out/lib/libcdi.a" "$WORK"/cdi/*.o

# The C++ libraries (libc++, libc++abi, libunwind), unless CXX=no.
if [ "${CXX:-yes}" != no ]; then
  BIN=$BIN LLVM_SRC=$LLVM_SRC WORK=$WORK sh "$here/build-libcxx.sh" "$out"
fi
echo "sysroot written to $out"
