#!/usr/bin/env bash
# Builds release/SillyModInstaller/SillyModInstaller.exe and dist/SillyModInstaller.zip.
# The current SillyTrainer.asi is built in, so run tools/build.sh first when the trainer changed.
# Needs the MinGW-w64 cross compiler (Debian/Ubuntu: apt install g++-mingw-w64-x86-64-posix).
set -euo pipefail
cd "$(dirname "$0")/.."
CXX=${CXX:-x86_64-w64-mingw32-g++}
WINDRES=${WINDRES:-x86_64-w64-mingw32-windres}
mkdir -p build dist release/SillyModInstaller

echo "TRAINER_ASI RCDATA \"release/SillyTrainer/SillyTrainer.asi\"" > build/installer.rc
"$WINDRES" build/installer.rc -O coff -o build/installer_res.o

"$CXX" -std=c++17 -O2 -Wall -Wextra -static -s -DWIN32_LEAN_AND_MEAN \
  -o release/SillyModInstaller/SillyModInstaller.exe installer/SillyModInstaller.cpp build/installer_res.o \
  -lshell32 -ladvapi32 -lversion
echo "built release/SillyModInstaller/SillyModInstaller.exe"

rm -f dist/SillyModInstaller.zip
(cd release/SillyModInstaller && zip -X -q ../../dist/SillyModInstaller.zip SillyModInstaller.exe SillyModInstaller-README.txt)
unzip -l dist/SillyModInstaller.zip
