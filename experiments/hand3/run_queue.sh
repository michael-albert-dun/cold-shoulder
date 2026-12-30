#!/bin/bash
# The preview (queue) variant on 4x4: preview 3, then preview 1 (the original game) on the same deals for comparison.
# Usage:  caffeinate -i bash run_queue.sh [workers=6] [games per matchup=2000]
# Resumable. Builds bin/queue, so it does not disturb bin/hand3. Table: bin/queue report --preview 3   (or 1)
cd "$(dirname "$0")" || exit 1
SDK=$(xcrun --show-sdk-path 2>/dev/null)
EXTRA=""; [ -n "$SDK" ] && EXTRA="-isysroot $SDK -isystem $SDK/usr/include/c++/v1"
mkdir -p bin results
if [ ! -x bin/queue ] || [ hand3.cpp -nt bin/queue ]; then
  echo "compiling hand3.cpp ..."
  ${CXX:-clang++} -std=c++17 -O3 -pthread $EXTRA -o bin/queue hand3.cpp || { echo "compile failed"; exit 1; }
fi
for L in 3 1; do bin/queue sim --preview $L --workers "${1:-6}" --games "${2:-2000}" || exit 1; done
