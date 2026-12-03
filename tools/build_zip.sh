#!/usr/bin/env bash
# Builds dist/SillyGTAMods.zip with one folder per mod.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p dist
rm -f dist/SillyGTAMods.zip
(cd mods && zip -r -X -q ../dist/SillyGTAMods.zip TrevorMarioVoice FranklinMouseEars OgreMichael Kachow)
zip -j -q dist/SillyGTAMods.zip README.md
unzip -l dist/SillyGTAMods.zip
