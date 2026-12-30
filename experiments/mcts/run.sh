#!/bin/bash
# Tree search against the current clever player, pick from three, four each of six colours.
# Usage:  caffeinate -i bash run.sh [workers=6]
# Resumable: stop with Ctrl-C and run the same command again. Progress after 1 minute, then every 10.
cd "$(dirname "$0")" || exit 1
SDK=$(xcrun --show-sdk-path 2>/dev/null)
EXTRA=""; [ -n "$SDK" ] && EXTRA="-isysroot $SDK -isystem $SDK/usr/include/c++/v1"
mkdir -p bin results
if [ ! -x bin/mcts ] || [ mcts.cpp -nt bin/mcts ] || [ ../hand3/hand3.cpp -nt bin/mcts ]; then
  echo "compiling mcts.cpp ..."
  ${CXX:-clang++} -std=c++17 -O3 -pthread $EXTRA -o bin/mcts mcts.cpp || { echo "compile failed"; exit 1; }
fi
W=${1:-6}
step() { echo; echo "== $*"; bin/mcts sim --workers "$W" "$@" || exit 1; }
step --budget 100000 --c 0.3 --games 500
step --budget 100000 --c 1.0 --games 500
step --budget 500000 --c 0.3 --games 250
