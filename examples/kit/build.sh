#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
#
# Builds the libcdi examples and their CD-i Bridge disc images.
#
#   CC=.../bin/clang examples/kit/build.sh [OUT]
#
# OUT (default ./kit-out) gets, for each example, the program, its files
# and NAME.bin + NAME.cue. Rock Run needs Python 3 with numpy and Pillow,
# and ffmpeg, for its pictures, sounds and video. Bench uses the pictures
# of Rock Run. Without these tools, the script builds only hello and savers.
set -e
here=$(cd "$(dirname "$0")" && pwd)
sdk=$(cd "$here/../.." && pwd)
CC=${CC:-clang}
out=${1:-$PWD/kit-out}
mkdir -p "$out"
out=$(cd "$out" && pwd)
flags="--target=m68k-cdi -O2 -Wall ${SYSROOT:+--sysroot=$SYSROOT}"
tools=$sdk/tools

# Builds an example program: prog NAME OUTFILE [FLAGS...]
prog() {
  name=$1 file=$2
  shift 2
  $CC $flags "$@" -o "$file" "$here/$name/main.c"
}

# hello: text and a box that moves.
mkdir -p "$out/hello"
prog hello "$out/hello/CDI_HELLO.APP"
python3 "$tools/mkbridge.py" "$out/hello/hello" HELLO "$out/hello/CDI_HELLO.APP"

# savers: screen savers with a menu.
mkdir -p "$out/savers"
prog savers "$out/savers/CDI_SAVERS.APP"
python3 "$tools/mkbridge.py" "$out/savers/savers" SAVERS "$out/savers/CDI_SAVERS.APP"

if ! python3 -c 'import numpy, PIL' 2>/dev/null || ! command -v ffmpeg >/dev/null; then
  echo "skip rockrun and bench: they need numpy, Pillow and ffmpeg"
  exit 0
fi

# Rock Run: the assets first, then the program, which includes their headers.
r=$out/rockrun
mkdir -p "$r"
python3 "$here/rockrun/make_assets.py" "$r/assets" >/dev/null
python3 "$tools/mkgfx.py" "$r/GFX.BIN" --header "$r/gfx.h" --colours 250 \
  "$r/assets/title.png" "$r/assets/space.png" "$r/assets/sprites.png@32x32"
python3 "$tools/mksfx.py" "$r/SFX.BIN" --header "$r/sfx.h" \
  "$r/assets/laser.wav" "$r/assets/boom.wav" "$r/assets/pickup.wav"
python3 "$tools/mkstream.py" "$r/MUSIC.RTF" --adpcm --audio "$r/assets/music.wav" --stereo
python3 "$tools/mkstream.py" "$r/FLIGHT.RTF" --mpeg --video "$r/assets/flight.mp4" \
  --audio "$r/assets/music.wav"
prog rockrun "$r/CDI_GAME.APP" -I"$r" -Wl,--defsym=__os9_stack_size=16384
python3 "$tools/mkbridge.py" "$r/rockrun" ROCKRUN "$r/CDI_GAME.APP" "$r/GFX.BIN" \
  "$r/SFX.BIN" "$r/MUSIC.RTF" "$r/FLIGHT.RTF"

# bench: the times of the drawing functions, with pictures from Rock Run.
b=$out/bench
mkdir -p "$b"
python3 "$tools/mkgfx.py" "$b/GFX.BIN" "$r/assets/sprites.png@32x32" "$r/assets/space.png"
prog bench "$b/CDI_BENCH.APP"
python3 "$tools/mkbridge.py" "$b/bench" BENCH "$b/CDI_BENCH.APP" "$b/GFX.BIN"
