#!/bin/bash
# Compiles hand3.cpp and plays the 4x4 games: the standard rules, then the opening ramp.
# Usage:  caffeinate -i bash run.sh [workers=6]         [games per matchup=2000]
# Shared job pool, resumable: stop with Ctrl-C and run the same command again. Progress after 1 minute, then every 10.
# Table while it runs (from this folder):  bin/hand3 report      and      bin/hand3 report --ramp
cd "$(dirname "$0")" || exit 1
SDK=$(xcrun --show-sdk-path 2>/dev/null)
EXTRA=""; [ -n "$SDK" ] && EXTRA="-isysroot $SDK -isystem $SDK/usr/include/c++/v1"  # Mac: use the SDK's libc++ headers
mkdir -p bin results
if [ ! -x bin/hand3 ] || [ hand3.cpp -nt bin/hand3 ]; then
  echo "compiling hand3.cpp ..."
  ${CXX:-clang++} -std=c++17 -O3 -pthread $EXTRA -o bin/hand3 hand3.cpp || { echo "compile failed"; exit 1; }
fi
WORKERS=${1:-6}; GAMES=${2:-2000}
bin/hand3 sim --workers "$WORKERS" --games "$GAMES" || exit 1
bin/hand3 sim --workers "$WORKERS" --games "$GAMES" --ramp
