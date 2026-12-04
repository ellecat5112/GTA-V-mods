# Silly Trainer: GTA V single-player joke mods

One drag-and-drop **`.asi` trainer** with two in-game menus. Every mod lives inside it as a separate module.

### F6: Silly Garage (vehicles)
Pick a vehicle and it spawns with you in the driver's seat. **Vehicle settings** has paint (GTA paint IDs or exact RGB), plate, livery, engine power, underglow and extras for each one.

| Vehicle | What it is |
|---|---|
| Kachow Race Car | A red #95 stock car with a sound-effect horn and a speed boost (hold X while driving) |
| Mystery Machine | A teal-and-green 70s van with a spooky sound horn. A dog rides shotgun and hippies fill the back seats, and they follow you around |

### F7: Silly Cast (characters and powers)

| Module | What it does |
|---|---|
| Franklin: Mouse Ears | Franklin wears round "mouse ears". Their position can be adjusted live in the menu. |
| Michael: Ogre | Michael becomes an ogre who crashes cutscenes |
| Trevor: 8-Bit Voice | Trevor's voice lines are cut off and replaced with 8-bit sound effects |
| Ninja Arts: Shinobi Arsenal | Anime ninja powers you equip like weapons. There are ninja tools (kunai, shuriken, katana), five elemental scrolls (Fire, Water, Lightning, Wind, Earth) and five Kekkei Genkai rings (Sharingan, Rinnegan, Wood, Ice, Lava), with 5 jutsu each. **Attack** casts, **Reload** picks the next jutsu, the **mouse wheel** picks the next weapon. |

> Single-player only. Never use mods in GTA Online.

## Install

1. **Once:** install [Script Hook V](http://www.dev-c.com/gtav/scripthookv/). Copy `ScriptHookV.dll` and `dinput8.dll` into your GTA V folder, the one with `GTA5.exe`.
2. Download **`dist/SillyTrainer.zip`** and drag everything in it into your GTA V folder (`SillyTrainer.asi`, `SillyTrainer.ini` and the `SillyTrainer` folder).
3. Start story mode. Press **F6** for vehicles and **F7** for characters and powers. Both keys can be changed in `SillyTrainer.ini`.

**Controls:** arrow keys or NumPad to move and change values · Enter / NumPad5 to select · Backspace / NumPad0 to go back. Settings save to `SillyTrainer.ini` whenever you close a menu.

Everything is controlled from the menus. The mods have no hotkeys of their own.

**Upgrading from the older separate mods?** Delete `TrevorMarioVoice`, `FranklinMouseEars`, `OgreMichael` and `Kachow` (`.asi`, `.ini` and folders) and any `scripts\*.cs` from the first version. They keep running on their own and ignore the menu's toggles. The trainer warns you on startup if it finds any.

## About the stand-ins

Mario sounds, Mickey ears, Shrek, Lightning McQueen, the Mystery Machine and Naruto belong to Nintendo, Disney, DreamWorks, Pixar, Warner Bros. and Shueisha/Masashi Kishimoto, so none of their assets are included. Ninja Arts is built entirely from the game's own explosions, fire, props and physics. Each module uses an original or in-game stand-in and can be pointed at your own `.wav` clips or add-on models from the menu or the `.ini` (see `release/SillyTrainer/SillyTrainer-README.txt`).

## Repo layout

```
src/main.cpp            trainer entry point: builds the F6 garage and F7 cast menus from the modules
src/common/             ScriptHookV bridge, generated natives, helpers, menu, module + vehicle base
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
