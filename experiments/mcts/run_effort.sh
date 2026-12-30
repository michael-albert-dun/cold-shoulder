#!/bin/bash
# What is effort worth? The flat player with fewer playouts (A) against itself with 100,000 (B), pick from three.
# Usage:  caffeinate -i bash run_effort.sh [workers=6]
# Resumable: stop with Ctrl-C and run the same command again.
cd "$(dirname "$0")" || exit 1
SDK=$(xcrun --show-sdk-path 2>/dev/null)
EXTRA=""; [ -n "$SDK" ] && EXTRA="-isysroot $SDK -isystem $SDK/usr/include/c++/v1"
mkdir -p bin results
if [ ! -x bin/mcts ] || [ mcts.cpp -nt bin/mcts ] || [ ../hand3/hand3.cpp -nt bin/mcts ]; then
  echo "compiling mcts.cpp ..."
  ${CXX:-clang++} -std=c++17 -O3 -pthread $EXTRA -o bin/mcts mcts.cpp || { echo "compile failed"; exit 1; }
fi
for B in 1000 6000 20000; do
  echo; echo "== A $B playouts, B 100000"
  bin/mcts sim --search flat --budget $B --flat 100000 --games 1000 --workers "${1:-6}" || exit 1
done
