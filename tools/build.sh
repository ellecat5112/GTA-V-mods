#!/usr/bin/env bash
# Builds every mod into mods/<Mod>/<Mod>.asi, then packs dist/SillyGTAMods.zip.
# Needs the MinGW-w64 cross compiler (Debian/Ubuntu: apt install g++-mingw-w64-x86-64-posix).
set -euo pipefail
cd "$(dirname "$0")/.."
CXX=${CXX:-x86_64-w64-mingw32-g++}
MODS=(TrevorMarioVoice FranklinMouseEars OgreMichael Kachow)
for m in "${MODS[@]}"; do
  "$CXX" -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -shared -static -s \
    -o "mods/$m/$m.asi" "src/$m.cpp" -lwinmm
  echo "built mods/$m/$m.asi"
done
tools/build_zip.sh
