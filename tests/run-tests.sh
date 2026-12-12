#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
#
# Build the examples and run them in tools/os9run.py, a user-mode OS-9
# harness on an emulated 68000 (pip install unicorn).
#
#   CC=.../bin/clang tests/run-tests.sh [OUT]
#
# CC is clang from the clang-retro toolchain (with the m68k-cdi sysroot in
# place, or SYSROOT set). OUT (default ./tests-out) gets the modules and
# their output.
#
# If CDI_ROMPATH names a directory with your own CD-i player ROMs (the
# MAME cdimono1 set), and mame and chdman are on PATH (or MAME and
# CHDMAN are set), the 68000 modules also run on the player's CD-RTOS in
# MAME, with tools/cdi-mame-run.py. cdi-sdk has no ROMs.
#
# If WIN32_SDK names a Win32 SDK of your own and SOFTGL a copy of
# clang-retro/softgl, the MAME checks also build and run the Flower Box
# screen saver of the SDK (tools/build-sdk-savers.sh).
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
CC=${CC:-clang}
out=${1:-$PWD/tests-out}
mkdir -p "$out"
out=$(cd "$out" && pwd)
flags="--target=m68k-cdi ${SYSROOT:+--sysroot=$SYSROOT}"
run="python3 $here/tools/os9run.py"
fail=0

# Prints a line for a check that passed.
ok() { echo "ok   $*"; }
# Prints a line for a check that failed and records the failure.
bad() { echo "FAIL $*"; fail=1; }

# Build.
for cpu in 68000 68020; do
  for opt in -O0 -O2 -Os; do
    n=$cpu$opt
    $CC $flags -mcpu=$cpu $opt -Wall "$here/examples/abitest.c" -o "$out/abi$n" &&
      ok "build abitest $n" || bad "build abitest $n"
  done
done
$CC $flags -Os -Wall "$here/examples/hello.c" -o "$out/hello" && ok "build hello" || bad "build hello"
$CC $flags -Os -Wall "$here/examples/sysinfo.c" -o "$out/sysinfo" && ok "build sysinfo" || bad "build sysinfo"

# C++, if the sysroot has libc++: without exceptions (the default), and
# with exceptions and RTTI. CXX is clang++ (default: next to CC).
CXX=${CXX:-$(dirname "$CC")/clang++}
cxx=
if $CXX $flags -Os -Wall "$here/examples/cxxtest.cpp" -o "$out/cxxtest" 2>"$out/cxxtest.build"; then
  cxx=1
  ok "build cxxtest"
  for opt in -O0 -O2 -Os; do
    $CXX $flags $opt -Wall -fexceptions -frtti "$here/examples/cxxeh.cpp" -o "$out/cxxeh$opt" &&
      ok "build cxxeh $opt" || bad "build cxxeh $opt"
  done
elif grep -q "'algorithm' file not found" "$out/cxxtest.build"; then
  echo "skip C++: the sysroot has no libc++"
else
  bad "build cxxtest"; tail -5 "$out/cxxtest.build"
fi

# Runs a module in os9run (in OUT, so that its files go there) and looks
# for the text in its output: check NAME TEXT MODULE [PARAMETERS...]
check() {
  name=$1 text=$2
  shift 2
  if (cd "$out" && $run "$@") >"$out/$name.log" 2>&1 &&
     grep -q "$text" "$out/$name.log" && ! grep -q FAIL "$out/$name.log"; then
    ok "$name"
  else
    bad "$name"; tail -5 "$out/$name.log"
  fi
}

check hello "Hello from clang on OS-9 (hello)" "$out/hello" one two
check hello-args "arg 2: two" "$out/hello" one two
check sysinfo "sysinfo done" "$out/sysinfo"
if [ -n "$cxx" ]; then
  check cxxtest "cxxtest: .* 0 failures" "$out/cxxtest"
  for opt in -O0 -O2 -Os; do
    check "cxxeh$opt" "cxxeh: .* 0 failures" "$out/cxxeh$opt"
  done
fi
for cpu in 68000 68020; do
  for opt in -O0 -O2 -Os; do
    check "abitest-$cpu$opt" "abitest:" --cpu $cpu "$out/abi$cpu$opt"
  done
done

# The libcdi examples and their Bridge discs. They use the CD-i hardware,
# so only MAME runs them.
kit=
if CC=$CC SYSROOT=${SYSROOT:-} sh "$here/examples/kit/build.sh" "$out/kit" >"$out/kit.build" 2>&1; then
  kit=1
  ok "build libcdi examples"
  grep "^skip" "$out/kit.build" || true
else
  bad "build libcdi examples"; tail -5 "$out/kit.build"
fi
# On the CD-i player (CD-RTOS in MAME). The 68070 runs 68000 code only.
# Module names must not be the names of modules in the player ROM (such
# as nvr), and OS-9 file names can't have "-", so the modules get names of
# their own.
if [ -n "${CDI_ROMPATH:-}" ]; then
  mame=${MAME:-$(command -v mame || echo /usr/games/mame)}
  chdman=${CHDMAN:-chdman}
  mrun="python3 $here/tools/cdi-mame-run.py --rompath $CDI_ROMPATH --mame $mame --chdman $chdman"
  # Runs a module in MAME and looks for the text: mcheck NAME TEXT MODULE
  mcheck() {
    if $mrun --until "$2" "$3" >"$out/$1.log" 2>&1 &&
       grep -q "$2" "$out/$1.log" && ! grep -q FAIL "$out/$1.log"; then
      ok "$1"
    else
      bad "$1"; tail -5 "$out/$1.log"
    fi
  }
  mcheck cdi-hello "Hello from clang on OS-9" "$out/hello"
  mcheck cdi-sysinfo "sysinfo done" "$out/sysinfo"
  for opt in O0 O2 Os; do
    $CC $flags -mcpu=68000 -$opt -Wall "$here/examples/abitest.c" -o "$out/abitst$opt"
    mcheck "cdi-abitest-$opt" "0 failures" "$out/abitst$opt"
  done
  if [ -n "$cxx" ]; then
    mcheck cdi-cxxtest "0 failures" "$out/cxxtest"
    $CXX $flags -Os -Wall -fexceptions -frtti "$here/examples/cxxeh.cpp" -o "$out/cxxehOs"
    mcheck cdi-cxxeh "0 failures" "$out/cxxehOs"
  fi
  # libcdi: the programs draw and write nothing, so the check is that MAME
  # saves the pictures. They are in OUT/kit for you to look at.
  # Runs a libcdi example: kcheck NAME DIR TIMES INPUT FILES...
  kcheck() {
    name=$1 dir=$2 shots=$3 input=$4
    shift 4
    # MAME stops 2 seconds after the last picture.
    if (cd "$dir" && $mrun --bridge --seconds $((${shots##*,} + 2)) --shots "$shots" --input "$input" \
          --shot-dir "$dir" "$@") >"$out/$name.log" 2>&1; then
      ok "$name"
    else
      bad "$name"; tail -5 "$out/$name.log"
    fi
  }
  if [ -n "$kit" ]; then
    kcheck cdi-kit-hello "$out/kit/hello" 30 "" CDI_HELLO.APP
    # The menu, then each saver: button 1 starts a saver and stops it.
    kcheck cdi-kit-savers "$out/kit/savers" 30,34,40,46,52,58,64 \
      "31:0.5:b1;35:0.5:b1;36:0.3:down;37:0.5:b1;41:0.5:b1;42:0.3:down;43:0.5:b1;47:0.5:b1;48:0.3:down;49:0.5:b1;53:0.5:b1;54:0.3:down;55:0.5:b1;59:0.5:b1;60:0.3:down;61:0.5:b1" \
      CDI_SAVERS.APP
    if [ -f "$out/kit/rockrun/CDI_GAME.APP" ]; then
      kcheck cdi-kit-rockrun "$out/kit/rockrun" 30,40 "31:0.3:b1;34:2:right;35:0.2:b1" \
        CDI_GAME.APP GFX.BIN SFX.BIN MUSIC.RTF FLIGHT.RTF
      kcheck cdi-kit-bench "$out/kit/bench" 44 "" CDI_BENCH.APP GFX.BIN
    fi
    # The Flower Box of a Win32 SDK of your own, over softgl
    # (tools/build-sdk-savers.sh). The event at 29 s stops the clicks
    # that start the program. Each frame takes some seconds.
    if [ -n "$WIN32_SDK" ] && [ -n "$SOFTGL" ] &&
       CC="$CC" SYSROOT="$SYSROOT" sh "$here/tools/build-sdk-savers.sh" --sdk "$WIN32_SDK" \
         --softgl "$SOFTGL" --out "$out/sdk-savers" >"$out/sdk-savers.log" 2>&1; then
      kcheck cdi-sdk-flwbox "$out/sdk-savers" 60 "29:0.1:left" CDI_FLWBOX.APP
    elif [ -n "$WIN32_SDK" ]; then
      bad cdi-sdk-flwbox-build; tail -5 "$out/sdk-savers.log"
    fi
  fi
fi
exit $fail
