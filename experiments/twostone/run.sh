#!/bin/sh
# Usage: sh run.sh [n] [colours] [tie]   (defaults 4 6 1: full board is a tie). Uses about 0.4 GB of memory.
set -e
cd "$(dirname "$0")"
mkdir -p bin
SDK=$(xcrun --show-sdk-path 2>/dev/null || true)
EXTRA=""; [ -n "$SDK" ] && EXTRA="-isysroot $SDK -isystem $SDK/usr/include/c++/v1"
${CXX:-clang++} -std=c++17 -O3 $EXTRA -o bin/two two.cpp
./bin/two "${1:-4}" "${2:-6}" "${3:-1}"
