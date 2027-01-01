#!/bin/sh
# Builds everything into bin/. See README.md for the commands.
set -e
cd "$(dirname "$0")"
mkdir -p bin
SDK=$(xcrun --show-sdk-path 2>/dev/null || true)
EXTRA=""; [ -n "$SDK" ] && EXTRA="-isysroot $SDK -isystem $SDK/usr/include/c++/v1"
for f in solve cyclic centre twostone-centre four; do
  ${CXX:-clang++} -std=c++17 -O3 $EXTRA -o bin/$f $f.cpp
done
