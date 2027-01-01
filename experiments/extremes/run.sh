#!/bin/sh
# Usage: caffeinate -i sh run.sh [workers]   (default 6). Safe to stop (Ctrl-C) and rerun.
set -e
cd "$(dirname "$0")"
mkdir -p bin results
SDK=$(xcrun --show-sdk-path 2>/dev/null || true)
EXTRA=""; [ -n "$SDK" ] && EXTRA="-isysroot $SDK -isystem $SDK/usr/include/c++/v1"
${CXX:-clang++} -std=c++17 -O3 -pthread $EXTRA -o bin/extremes extremes.cpp
./bin/extremes run --workers "${1:-6}" | tee results/report.txt
