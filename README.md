# Silly GTA V single-player mods

Four separate joke mods for GTA V story mode, built as **`.asi` plugins**. Drag them into your game folder and they load. Each one has its own files and its own on/off key, so you can install any of them without the others.

| Mod | What it does | Key |
|---|---|---|
| [TrevorMarioVoice](mods/TrevorMarioVoice) | Trevor's voice lines are cut off and replaced with 8-bit sound effects | F7 |
| [FranklinMouseEars](mods/FranklinMouseEars) | Franklin wears round "mouse ears" | F8 |
| [OgreMichael](mods/OgreMichael) | Michael becomes an ogre who crashes cutscenes | F9 |
| [Kachow](mods/Kachow) | Spawns a red #95 stock car with a sound horn and speed boost (F11 cycles liveries) | F6 |

> Single-player only. Never use script mods in GTA Online.

## Install (drag and drop)

1. **Once:** install [Script Hook V](http://www.dev-c.com/gtav/scripthookv/). Copy `ScriptHookV.dll` and `dinput8.dll` (the ASI loader) from its `bin` folder into your GTA V folder, the one with `GTA5.exe`. If you already use other `.asi` mods, you have this already. ScriptHookVDotNet is **not** needed.
2. Download **`dist/SillyGTAMods.zip`** and open it. There's one folder per mod.
3. Open the folder for the mod you want and drag **everything inside it** into your GTA V folder. For example, for Kachow:
   ```
   Grand Theft Auto V\Kachow.asi
   Grand Theft Auto V\Kachow.ini
   Grand Theft Auto V\Kachow\Sounds\*.wav
   ```
4. Start story mode.

**To remove a mod**, delete its `.asi`, its `.ini` and its folder.

Settings are in each mod's `.ini` (open it with Notepad) and are read when the game starts. If a mod doesn't load, check for a `<ModName>.log` file in the game folder and `ScriptHookV.log`. After a GTA update, the mods only work again once Script Hook V has been updated for that game version.

## About the stand-ins

Mario sounds, Mickey ears, Shrek and Lightning McQueen belong to Nintendo, Disney, DreamWorks and Pixar, so they aren't included. Each mod uses an original or in-game stand-in, and its README explains how to point it at your own sound clips or add-on models.

## Building from source

The mods are C++ against ScriptHookV's exported API (`src/`). There's no SDK download: `src/common/shv.h` binds to `ScriptHookV.dll` at load time.

* `tools/build.sh` compiles every `.asi` with MinGW-w64 (`apt install g++-mingw-w64-x86-64-posix`) and rebuilds the zip.
* `python3 -I tools/gen_natives.py natives.json` regenerates `src/common/natives.h` from [alloc8or/gta5-nativedb-data](https://github.com/alloc8or/gta5-nativedb-data).
* `python3 tools/make_sounds.py` regenerates the original 8-bit sounds.
