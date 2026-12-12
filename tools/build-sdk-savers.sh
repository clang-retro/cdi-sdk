#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
#
# Builds the OpenGL screen saver Flower Box from a Win32 SDK of your own
# (the Windows NT 3.51 or Windows 95 SDK) for the CD-i, over softgl.
#
#   CC=.../bin/clang tools/build-sdk-savers.sh --sdk DIR --softgl DIR [--out DIR]
#
# --sdk     the SDK, or its SAMPLES folder. The script finds the folder
#           SCRSAVE/FLWBOX (in any case) in it.
# --softgl  a copy of clang-retro/softgl. The script builds its library
#           for the CD-i.
# --out     the output directory (default ./sdk-savers-out). It gets
#           the copied sources, CDI_FLWBOX.APP and flwbox.bin + .cue.
#
# The SDK's files are not part of cdi-sdk: the script copies them into
# the output directory. Do not distribute the result unless the license
# of your SDK lets you. SSCDI_SETTINGS sets the saver's settings (see
# docs/sdk-samples.md). See docs/sdk-samples.md.
set -e
here=$(cd "$(dirname "$0")" && pwd)
sdkroot=$(cd "$here/.." && pwd)
CC=${CC:-clang}
AR=${AR:-$(dirname "$(command -v "$CC" || echo "$CC")")/llvm-ar}
out=$PWD/sdk-savers-out
sdk= softgl=
while [ $# -gt 0 ]; do
  case $1 in
    --sdk) sdk=$2; shift 2 ;;
    --softgl) softgl=$2; shift 2 ;;
    --out) out=$2; shift 2 ;;
    *) echo "build-sdk-savers.sh: unknown argument $1" >&2; exit 2 ;;
  esac
done
if [ -z "$sdk" ] || [ -z "$softgl" ]; then
  echo "usage: build-sdk-savers.sh --sdk DIR --softgl DIR [--out DIR]" >&2
  exit 2
fi
# The settings: complexity (1005) 2 and size (1007) 10, the smallest. The
# CD-i is slow: each frame takes some seconds.
SSCDI_SETTINGS=${SSCDI_SETTINGS:-"{1005,2},{1007,10}"}
mkdir -p "$out/src"
out=$(cd "$out" && pwd)
flags="--target=m68k-cdi ${SYSROOT:+--sysroot=$SYSROOT}"

# Find the sample's folder: the path ends with scrsave/flwbox (any case).
src=$(find "$sdk" -type d | while read -r d; do
  case $(printf '%s' "$d" | tr 'A-Z' 'a-z') in
    */scrsave/flwbox) echo "$d"; break ;;
  esac
done)
if [ -z "$src" ]; then
  echo "build-sdk-savers.sh: no folder SCRSAVE/FLWBOX in $sdk" >&2
  exit 1
fi

# Copy the C files and the headers with lower-case names, with LF line
# ends, and with '/' in the #include paths.
for f in "$src"/*; do
  name=$(basename "$f" | tr 'A-Z' 'a-z')
  case $name in
    *.c|*.h) sed -e 's/\r$//' -e '/#include/{s/\\/\//g;s/.*/\L&/}' "$f" > "$out/src/$name" ;;
  esac
done
if [ ! -f "$out/src/ssflwbox.c" ]; then
  echo "build-sdk-savers.sh: no ssflwbox.c in $src" >&2
  exit 1
fi

# softgl for the CD-i. -Os: the program must fit in the memory of the
# player (about 470K of code).
make -s -C "$softgl" OUT="$out/softgl" CC="$CC $flags" AR="$AR" NURBS=0 \
  CFLAGS="-Os -ffunction-sections -fdata-sections" "$out/softgl/libsoftgl.a"

# The saver with the CD-i common layer (sdk-samples/sscdi.c).
cflags="$flags -std=c99 -O2 -w -I$out/src -I$sdkroot/sdk-samples/include -I$softgl/include"
for f in "$out"/src/*.c "$sdkroot/sdk-samples/sscdi.c"; do
  $CC $cflags "-DSSCDI_SETTINGS=$SSCDI_SETTINGS" -c "$f" -o "$out/src/$(basename "$f" .c).o"
done
$CC $flags -o "$out/CDI_FLWBOX.APP" "$out"/src/*.o "$out/softgl/libsoftgl.a" -lm
python3 "$here/mkbridge.py" "$out/flwbox" FLWBOX "$out/CDI_FLWBOX.APP"
echo "build-sdk-savers.sh: $out/CDI_FLWBOX.APP and $out/flwbox.bin"
