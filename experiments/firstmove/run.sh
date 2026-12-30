#!/bin/sh
# Usage: sh run.sh [workers] [sequences]   (defaults 6 and 200000). Safe to stop and rerun.
set -e
cd "$(dirname "$0")"
mkdir -p bin results
SDK=$(xcrun --show-sdk-path 2>/dev/null || true)
EXTRA=""; [ -n "$SDK" ] && EXTRA="-isysroot $SDK -isystem $SDK/usr/include/c++/v1"
${CXX:-clang++} -std=c++17 -O3 -pthread $EXTRA -o bin/first first.cpp
./bin/first run "${2:-200000}" "${1:-6}" results/first-move.txt | tee results/first-move-summary.txt
