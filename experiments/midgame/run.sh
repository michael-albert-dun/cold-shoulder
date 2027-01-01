#!/bin/sh
# Usage: sh run.sh [workers] [placements] [preview: 1 draw one, 0 pick from three] [sequences]
# e.g. sh run.sh 6 2000 0 ABCDEFAB,AABBCCDD   Safe to stop and rerun.
set -e
cd "$(dirname "$0")"
mkdir -p bin results
SDK=$(xcrun --show-sdk-path 2>/dev/null || true)
EXTRA=""; [ -n "$SDK" ] && EXTRA="-isysroot $SDK -isystem $SDK/usr/include/c++/v1"
${CXX:-clang++} -std=c++17 -O3 -pthread $EXTRA -o bin/midgame midgame.cpp
./bin/midgame --workers "${1:-6}" --placements "${2:-2000}" --preview "${3:-1}" ${4:+--seqs "$4"} | tee "results/summary-q${3:-1}.txt"
