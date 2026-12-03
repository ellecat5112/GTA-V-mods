# Silly GTA V single-player mods

Four separate joke mods for GTA V story mode. Each one has its own files and its own on/off key, so you can install any of them without the others.

| Mod | What it does | Key |
|---|---|---|
| [TrevorMarioVoice](mods/TrevorMarioVoice) | Trevor's voice lines are cut off and replaced with 8-bit sound effects | F7 |
| [FranklinMouseEars](mods/FranklinMouseEars) | Franklin wears round "mouse ears" | F8 |
| [OgreMichael](mods/OgreMichael) | Michael becomes an ogre who crashes cutscenes | F9 |
| [Kachow](mods/Kachow) | Spawns a red #95 stock car with a sound horn and speed boost | F6 |

> Single-player only. Never use script mods in GTA Online.

## Download

Grab **`dist/SillyGTAMods.zip`**. It contains one folder per mod.

## Install

1. Install [Script Hook V](http://www.dev-c.com/gtav/scripthookv/) and [ScriptHookVDotNet 3](https://github.com/scripthookvdotnet/scripthookvdotnet/releases) into your GTA V folder.
2. For each mod you want, copy that mod's `scripts` folder into your GTA V folder (merge with the existing `scripts` folder).
3. Start story mode. Each mod shows a notification when you toggle it. ScriptHookVDotNet compiles the `.cs` files itself, so no build step is needed. If something fails, check `ScriptHookVDotNet.log`.

To remove a mod, delete its `.cs`, its `.ini` and its folder from `scripts`.

## About the stand-ins

Mario sounds, Mickey ears, Shrek and Lightning McQueen belong to Nintendo, Disney, DreamWorks and Pixar, so they aren't included. Each mod uses an original or in-game stand-in, and its README explains how to point it at your own sound clips or add-on models.

## For developers

* `python3 tools/make_sounds.py` regenerates the original 8-bit sounds.
* `tools/build_zip.sh` rebuilds `dist/SillyGTAMods.zip`.
