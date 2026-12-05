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
| Ninja Arts: Shinobi Arsenal | Anime ninja powers in the **handgun section of the weapon wheel**. There are ninja tools (kunai, shuriken, katana), five elemental scrolls (Fire, Water, Lightning, Wind, Earth) and five Kekkei Genkai rings (Sharingan, Rinnegan, Wood, Ice, Lava), with 5 jutsu each. **Attack** casts, **Reload** picks the next jutsu, the **mouse wheel** picks the next weapon. |

**Weapon wheel:** GTA V can't add brand-new wheel entries without an add-on weapon pack, which means custom models and archive edits, so it wouldn't be drag-and-drop. Instead each modded weapon borrows a handgun you're unlikely to use: Perico Pistol, Navy Revolver and other online-only guns first. While that gun is selected it's hidden, never fires, and the modded weapon takes over. The ordinary Pistol, Combat Pistol, AP Pistol, Pistol .50, Heavy Pistol, Up-n-Atomizer and Stun Gun are never borrowed. The list is `[WeaponWheel] Handguns` in the `.ini`, and **F7 > Weapon wheel** can turn it off.

> Single-player only. Never use mods in GTA Online.

## Silly Mod Installer (installs any mod for you)

**`dist/SillyModInstaller.zip`** has `SillyModInstaller.exe`, a small Windows program that finds GTA V (Enhanced or Legacy) through Steam by itself and installs story-mode mods for you. Put your downloads (`.zip`, `.rar`, `.7z`, folders, loose `.asi`/`.cs`/`.dll`) in the **Mods To Install** folder next to it and press **1**.

* **Sorts files automatically:** a folder holding an `.asi` (or Script Hook V / ScriptHookVDotNet) maps onto the game folder, `scripts` folders and loose `.cs`/script `.dll`s go to `GTA V\scripts`, and readmes, screenshots and SDK/sample folders are left out.
* **Picks the right version:** if a download has several copies of the same mod ("Enhanced"/"Legacy", "Option A"/"Option B"), it scores each folder name against your edition. If that doesn't decide it, it asks you.
* **Safe:** it shows what it will do and asks first. It never overwrites the game's own files and backs up anything it replaces. Every mod can be uninstalled, which puts the originals back. Game-file replacements (`.rpf`, `.ytd`, `.oiv`...) need OpenIV, so they're listed rather than installed.
* **5 is a mod list for everything already in the game folder**, including mods installed by hand. It finds Script Hook V, ScriptHookVDotNet, each `.asi` with its `.ini` and data folder, each script in `scripts` with its settings, and OpenIV's `mods` folder, and switches any of them on or off. Switched-off mods are moved, untouched, into `GTA V\SillyModInstaller\Disabled`.
* **F switches every mod off** before GTA Online, and back on afterwards. Mods you switched off one by one stay off.
* **R restores a clean install.** It removes every file and folder in the game folder that isn't part of GTA V. Mods, loaders, ReShade, logs and leftovers go. Game folders, `.rpf` archives and DLLs whose version info names Rockstar, NVIDIA, AMD, Microsoft, Valve or RAD stay. Anything uncertain is only removed if you agree. Removed files can be kept in `Removed from GTA V` (**U** undoes it) or deleted. Then Steam is asked to verify the game, which repairs archives that OpenIV edited.
* **2 installs the Silly Trainer**, which is built into the `.exe`. **G** opens the Script Hook V / ScriptHookVDotNet download pages (they can't be bundled).

See `release/SillyModInstaller/SillyModInstaller-README.txt`. Source: `installer/SillyModInstaller.cpp`.

## Install (Silly Trainer by hand)

1. **Once:** install [Script Hook V](http://www.dev-c.com/gtav/scripthookv/), using the build that matches your game (Legacy or Enhanced). Copy `ScriptHookV.dll` and `dinput8.dll` into your GTA V folder, the one with `GTA5.exe`.
2. Download **`dist/SillyTrainer.zip`** and drag **`SillyTrainer.asi`** into your GTA V folder. That's the whole install: the sounds are built in, and `SillyTrainer.ini` is created on first run. To update, replace the `.asi`; your settings are kept.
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
release/SillyTrainer/   the built .asi, plus the default .ini and sounds that get built into it
dist/SillyTrainer.zip   the download (SillyTrainer.asi + readme)
installer/              SillyModInstaller.exe source (finds the game, sorts and installs any mod)
dist/SillyModInstaller.zip  the installer download (.exe + readme)
tools/                  build.sh, build_installer.sh, gen_natives.py, make_sounds.py
```

Adding a mod means adding one file to `src/modules/`. See [CLAUDE.md](CLAUDE.md) for the recipe.

## Building

* `tools/build.sh` compiles `SillyTrainer.asi` with MinGW-w64 (`apt install g++-mingw-w64-x86-64-posix`). It embeds the default `.ini` and every sound as resources, then rebuilds the zip.
* `tools/build_installer.sh` builds `SillyModInstaller.exe` with the current `SillyTrainer.asi` built in, so run it after `tools/build.sh`.
* `python3 -I tools/gen_natives.py natives.json` regenerates `src/common/natives.h` from [alloc8or/gta5-nativedb-data](https://github.com/alloc8or/gta5-nativedb-data).
* `python3 tools/make_sounds.py` regenerates the original 8-bit sounds.
