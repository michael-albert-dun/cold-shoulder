#!/bin/sh
# Usage: caffeinate -i sh run.sh [workers] [rounds]   (defaults 6 and 60; a round is 500 shuffles for every state).
# Safe to stop (Ctrl-C) and rerun; a larger number of rounds later adds to what is there.
set -e
cd "$(dirname "$0")"
mkdir -p bin results
SDK=$(xcrun --show-sdk-path 2>/dev/null || true)
EXTRA=""; [ -n "$SDK" ] && EXTRA="-isysroot $SDK -isystem $SDK/usr/include/c++/v1"
${CXX:-clang++} -std=c++17 -O3 -pthread $EXTRA -o bin/book book.cpp
./bin/book run --workers "${1:-6}" --rounds "${2:-60}" | tee results/summary.txt
