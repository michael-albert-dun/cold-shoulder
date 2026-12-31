#!/bin/sh
# Usage: caffeinate -i sh run_test.sh [workers] [deals]   (defaults 6 and 20000). Safe to stop and rerun.
# Needs results/samples.txt from run.sh.
set -e
cd "$(dirname "$0")"
mkdir -p bin results
SDK=$(xcrun --show-sdk-path 2>/dev/null || true)
EXTRA=""; [ -n "$SDK" ] && EXTRA="-isysroot $SDK -isystem $SDK/usr/include/c++/v1"
${CXX:-clang++} -std=c++17 -O3 -pthread $EXTRA -o bin/booktest booktest.cpp
./bin/booktest run --workers "${1:-6}" --deals "${2:-20000}" | tee results/booktest-summary.txt
