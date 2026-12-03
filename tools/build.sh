#!/usr/bin/env bash
# Builds release/SillyTrainer/SillyTrainer.asi from src/, then packs dist/SillyTrainer.zip.
# Needs the MinGW-w64 cross compiler (Debian/Ubuntu: apt install g++-mingw-w64-x86-64-posix).
set -euo pipefail
cd "$(dirname "$0")/.."
CXX=${CXX:-x86_64-w64-mingw32-g++}
"$CXX" -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -shared -static -s \
  -o release/SillyTrainer/SillyTrainer.asi src/main.cpp src/modules/*.cpp -lwinmm
echo "built release/SillyTrainer/SillyTrainer.asi"
mkdir -p dist
rm -f dist/SillyTrainer.zip
(cd release/SillyTrainer && zip -r -X -q ../../dist/SillyTrainer.zip .)
unzip -l dist/SillyTrainer.zip
