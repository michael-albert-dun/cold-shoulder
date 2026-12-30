#!/bin/bash
# Is the clever player's edge in its random games or only in the exact endgame? A moves at random until 8 cells are
# empty and then plays the exact solution; B is the clever player with 100,000 playouts.
# Usage:  caffeinate -i bash run_endgame.sh [workers=6]
# Resumable. Builds bin/endgame, so it does not disturb a run that is using bin/mcts.
cd "$(dirname "$0")" || exit 1
SDK=$(xcrun --show-sdk-path 2>/dev/null)
EXTRA=""; [ -n "$SDK" ] && EXTRA="-isysroot $SDK -isystem $SDK/usr/include/c++/v1"
mkdir -p bin results
if [ ! -x bin/endgame ] || [ mcts.cpp -nt bin/endgame ] || [ ../hand3/hand3.cpp -nt bin/endgame ]; then
  echo "compiling mcts.cpp ..."
  ${CXX:-clang++} -std=c++17 -O3 -pthread $EXTRA -o bin/endgame mcts.cpp || { echo "compile failed"; exit 1; }
fi
for L in 0 1 3; do
  echo; echo "== preview $L (0 pick from three, 1 draw one, 3 look ahead)"
  bin/endgame sim --search endgame --preview $L --flat 100000 --games 1000 --workers "${1:-6}" || exit 1
done
