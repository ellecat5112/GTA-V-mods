# Silly Trainer: GTA V single-player joke mods

One drag-and-drop **`.asi` trainer** with an in-game menu on **F6**. Every mod lives inside it as a separate module with its own submenu.

| Module | What it does |
|---|---|
| Franklin: Mouse Ears | Franklin wears round "mouse ears". Their position can be adjusted live in the menu. |
| Kachow Race Car | Spawns a red #95 stock car with a sound-effect horn and a speed boost (hold X while driving) |
| Michael: Ogre | Michael becomes an ogre who crashes cutscenes |
| Trevor: 8-Bit Voice | Trevor's voice lines are cut off and replaced with 8-bit sound effects |

> Single-player only. Never use mods in GTA Online.

## Install

1. **Once:** install [Script Hook V](http://www.dev-c.com/gtav/scripthookv/). Copy `ScriptHookV.dll` and `dinput8.dll` into your GTA V folder, the one with `GTA5.exe`.
2. Download **`dist/SillyTrainer.zip`** and drag everything in it into your GTA V folder (`SillyTrainer.asi`, `SillyTrainer.ini` and the `SillyTrainer` folder).
3. Start story mode and press **F6**.

**Controls:** arrow keys or NumPad to move and change values · Enter / NumPad5 to select · Backspace / NumPad0 to go back. Settings save to `SillyTrainer.ini` whenever you close the menu.

Everything is controlled from the menu. The mods have no hotkeys of their own.

**Upgrading from the older separate mods?** Delete `TrevorMarioVoice`, `FranklinMouseEars`, `OgreMichael` and `Kachow` (`.asi`, `.ini` and folders) and any `scripts\*.cs` from the first version. They keep running on their own and ignore the menu's toggles. The trainer warns you on startup if it finds any.

## About the stand-ins

Mario sounds, Mickey ears, Shrek and Lightning McQueen belong to Nintendo, Disney, DreamWorks and Pixar, so they aren't included. Each module uses an original or in-game stand-in and can be pointed at your own `.wav` clips or add-on models from the menu or the `.ini` (see `release/SillyTrainer/SillyTrainer-README.txt`).

## Repo layout

```
src/main.cpp            trainer entry point: builds the F6 menu from every module
src/common/             ScriptHookV bridge, generated natives, helpers, menu, module base
src/modules/*.cpp       one file per mod
release/SillyTrainer/   exactly what goes in the GTA V folder (.asi, .ini, sounds)
dist/SillyTrainer.zip   the download
tools/                  build.sh, gen_natives.py, make_sounds.py
```

Adding a mod means adding one file to `src/modules/`. See [CLAUDE.md](CLAUDE.md) for the recipe.

## Building

* `tools/build.sh` compiles `SillyTrainer.asi` with MinGW-w64 (`apt install g++-mingw-w64-x86-64-posix`) and rebuilds the zip.
* `python3 -I tools/gen_natives.py natives.json` regenerates `src/common/natives.h` from [alloc8or/gta5-nativedb-data](https://github.com/alloc8or/gta5-nativedb-data).
* `python3 tools/make_sounds.py` regenerates the original 8-bit sounds.
