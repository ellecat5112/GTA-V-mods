#!/usr/bin/env bash
# Packs dist/SillyGTAMods.zip: one folder per mod, each holding exactly what goes in the GTA V folder.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p dist
rm -f dist/SillyGTAMods.zip
(cd mods && zip -r -X -q ../dist/SillyGTAMods.zip TrevorMarioVoice FranklinMouseEars OgreMichael Kachow)
zip -j -X -q dist/SillyGTAMods.zip README.md
unzip -l dist/SillyGTAMods.zip
