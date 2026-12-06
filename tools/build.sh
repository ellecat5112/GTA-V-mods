#!/usr/bin/env bash
# Builds release/SillyTrainer/SillyTrainer.asi from src/, then packs dist/SillyTrainer.zip.
# The default SillyTrainer.ini and every sound under release/SillyTrainer/SillyTrainer/ are built
# into the .asi, so installing is just dropping SillyTrainer.asi into the GTA V folder.
# Needs the MinGW-w64 cross compiler (Debian/Ubuntu: apt install g++-mingw-w64-x86-64-posix).
set -euo pipefail
cd "$(dirname "$0")/.."
CXX=${CXX:-x86_64-w64-mingw32-g++}
WINDRES=${WINDRES:-x86_64-w64-mingw32-windres}
mkdir -p build dist

# Resources: DEFAULT_INI, and SND_<FOLDER>_<FILE> for each .wav (FOLDER = module id).
RC=build/resources.rc
echo "DEFAULT_INI RCDATA \"release/SillyTrainer/SillyTrainer.ini\"" > "$RC"
for wav in release/SillyTrainer/SillyTrainer/*/Sounds/*.wav; do
  [ -e "$wav" ] || continue
  folder=$(basename "$(dirname "$(dirname "$wav")")")
  file=$(basename "$wav" .wav)
  name=$(echo "SND_${folder}_${file}" | tr '[:lower:]' '[:upper:]' | tr -c 'A-Z0-9_\n' '_')
  echo "$name RCDATA \"$wav\"" >> "$RC"
done
"$WINDRES" "$RC" -O coff -o build/resources.o

"$CXX" -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -shared -static -s \
  -o release/SillyTrainer/SillyTrainer.asi src/main.cpp src/modules/*.cpp build/resources.o -lwinmm -lole32 -lgdi32
echo "built release/SillyTrainer/SillyTrainer.asi ($(grep -c RCDATA "$RC") embedded files)"

# The download: just the .asi plus the readme. The .ini is written on first run.
rm -f dist/SillyTrainer.zip
(cd release/SillyTrainer && zip -X -q ../../dist/SillyTrainer.zip SillyTrainer.asi SillyTrainer-README.txt)
unzip -l dist/SillyTrainer.zip
