# Silly Trainer: GTA V single-player joke mods

One drag-and-drop **`.asi` trainer** with two in-game menus. Every mod lives inside it as a separate module.

### F6: Silly Garage (vehicles)
Pick a vehicle and it spawns with you in the driver's seat. **Vehicle settings** has paint (GTA paint IDs or exact RGB), plate, livery, engine power, underglow and extras for each one.

| Vehicle | What it is |
|---|---|
| Kachow Race Car | A red #95 stock car with a sound-effect horn and a speed boost (hold X while driving) |
| Mystery Machine | A teal-and-green 70s van with a spooky sound horn. A dog rides shotgun and hippies fill the back seats, and they follow you around |
| Online Dealership | Buy the ~600 online-only (DLC) vehicles, including boats and the Kosatka submarine (delivered to the nearest open water), with the current character's money, sorted by class. Bought vehicles are yours: any of them can be delivered to the nearest road as your personal vehicle, with a map blip. Prices are invented (scale them, or turn paying off). |

### F7: Silly Cast (characters and powers)

| Module | What it does |
|---|---|
| Franklin: Mouse Ears | Franklin wears round "mouse ears". Their position can be adjusted live in the menu. |
| Michael: Ogre | Michael becomes an ogre who crashes cutscenes |
| Trevor: 8-Bit Voice | Trevor's voice lines are cut off and replaced with 8-bit sound effects |
| Ninja Arts: Shinobi Arsenal | Anime ninja powers, standalone **behind the Fists slot of the weapon wheel** (nothing is replaced). There are ninja tools (kunai, shuriken, katana), five elemental scrolls (Fire, Water, Lightning, Wind, Earth) and five Kekkei Genkai rings (Sharingan, Rinnegan, Wood, Ice, Lava), with 5 jutsu each. **Attack** casts, **Reload** picks the next jutsu, the **mouse wheel** picks the next weapon. |
| Jujutsu: Cursed Techniques | 24 Jujutsu Kaisen sorcerers and curses as standalone items **behind Fists**, 8 from each continuity, 5 moves each. **JJK 0:** Yuta, Rika, Maki, Toge, Panda, Geto, Gojo, Miguel. **Jujutsu Kaisen:** Yuji, Megumi, Nobara, Sukuna, Todo, Mahito, Jogo, Nanami. **Modulo:** Yuka, Tsurugi, Maru, Dabura, Cross, Usami, the Inumaki heir, Yuji (2086). There are domain expansions (Unlimited Void, Malevolent Shrine and more), Boogie Woogie swaps, cursed speech, Black Flash, and summons (Divine Dogs, Rika, Mahoraga, cursed spirits). Same controls as Ninja Arts. |
| Silly Radio: Custom Stations | Your own radio stations: one folder of mp3s per station in `SillyTrainer\Radio`. In a car they come after the last game station when you press "next station". They shuffle, tune in mid-song and show the song name. |
| Online: Businesses | Twelve online-style businesses (nightclub, car wash, weed dispensary, auto shop, arcade, office, hangar, meth lab, cocaine lockup, counterfeit cash, bunker...) on the map. Buy one at its marker or from the menu; it fills a safe with cash every minute. Collect at the marker with **E**, or remotely for a 10% cut. Upgrades raise income. |
| Online: Properties | 25 properties, from a park bench and a cot at the rescue mission, through motels, apartments and Vinewood Hills houses, to mansions, the Maze Bank sky penthouse and the Presidential Residence, plus a super yacht and an aircraft carrier. Rest at the door (E) to sleep, heal and get armour by tier, fast travel home, and use homes as heist drop-offs. |
| Online: Heists | Free-to-play heists: Fleeca, Jewel Store, Paleto, Pacific Standard, armored truck, supercar contract, cargo raid, Humane Labs. Crack the vault (hold E), steal the vehicle or grab the cargo past armed guards, lose the cops, and get paid when you reach the drop-off: a hideout or one of your properties. |
| Online: Criminal Enterprises | Buy Simeon's dealership: steal cars to stock the showroom, they sell over time, or deliver one to a client. Run a drug cartel from a hacienda: buy or steal supplies, the lab makes product, and sell runs pay at the drop-off. |
| Online: My Character (4th slot) | Your own created character as a fourth playable character: the online body with a character creator (parents, face shape, hair, beard, makeup, clothes, props). Switch to it and back from the menu. It keeps its own wallet, weapons and spot in the world. Story missions switch you back. |
| Silly TV: Custom Channels | Your own TV channels: one folder of mp4s per channel in `SillyTrainer\TV`. Watch full screen (A/D to change channel) or in a corner while you play. The game needs to be in Borderless or Windowed mode. |

**Weapon wheel:** GTA V can't add brand-new wheel entries without an add-on weapon pack, which means custom models and archive edits, so it wouldn't be drag-and-drop. Instead the modded weapons are standalone and sit behind the **Fists** slot: hold Tab, highlight Fists, scroll through them and let go (left/right there jumps between groups: Ninja Arts, then the three JJK series). None of your weapons are replaced. The older mode, where each modded weapon borrows a little-used handgun, is still in **F7 > Weapon wheel > Where they go** (`[WeaponWheel] Mode = 1`). There are only 13 spare handguns, so in that mode the Cursed Techniques are picked from their menu.

> Single-player only. Never use mods in GTA Online.

## Install

1. **Once:** install [Script Hook V](http://www.dev-c.com/gtav/scripthookv/), using the build that matches your game (Legacy or Enhanced). Copy `ScriptHookV.dll` and `dinput8.dll` into your GTA V folder, the one with `GTA5.exe`.
2. Download **`dist/SillyTrainer.zip`** and drag **`SillyTrainer.asi`** into your GTA V folder. That's the whole install: the sounds are built in, and `SillyTrainer.ini` is created on first run. To update, replace the `.asi`; your settings are kept.
3. Start story mode. Press **F6** for vehicles and **F7** for characters and powers. Both keys can be changed in `SillyTrainer.ini`.

**Controls:** arrow keys or NumPad to move and change values · Enter / NumPad5 to select · Backspace / NumPad0 to go back. Settings save to `SillyTrainer.ini` whenever you close a menu.

Everything is controlled from the menus. The mods have no hotkeys of their own.

**Upgrading from the older separate mods?** Delete `TrevorMarioVoice`, `FranklinMouseEars`, `OgreMichael` and `Kachow` (`.asi`, `.ini` and folders) and any `scripts\*.cs` from the first version. They keep running on their own and ignore the menu's toggles. The trainer warns you on startup if it finds any.

## About the stand-ins

Mario sounds, Mickey ears, Shrek, Lightning McQueen, the Mystery Machine, Naruto and Jujutsu Kaisen belong to Nintendo, Disney, DreamWorks, Pixar, Warner Bros., Shueisha/Masashi Kishimoto and Shueisha/Gege Akutami, so none of their assets are included. Ninja Arts and the Cursed Techniques are built entirely from the game's own explosions, fire, props, peds and physics. JJK summons (Rika, Mahoraga, Divine Dogs, cursed spirits) are in-game peds you can swap for add-on peds. Each module uses an original or in-game stand-in and can be pointed at your own `.wav` clips or add-on models from the menu or the `.ini` (see `release/SillyTrainer/SillyTrainer-README.txt`).

## Repo layout

```
src/main.cpp            trainer entry point: builds the F6 garage and F7 cast menus from the modules
src/common/             ScriptHookV bridge, generated natives, helpers, menu, module + vehicle base
src/modules/*.cpp       one file per mod
release/SillyTrainer/   the built .asi, plus the default .ini and sounds that get built into it
dist/SillyTrainer.zip   the download (SillyTrainer.asi + readme)
tools/                  build.sh, gen_natives.py, make_sounds.py
```

Adding a mod means adding one file to `src/modules/`. See [CLAUDE.md](CLAUDE.md) for the recipe.

## Building

* `tools/build.sh` compiles `SillyTrainer.asi` with MinGW-w64 (`apt install g++-mingw-w64-x86-64-posix`). It embeds the default `.ini` and every sound as resources, then rebuilds the zip.
* `python3 -I tools/gen_natives.py natives.json` regenerates `src/common/natives.h` from [alloc8or/gta5-nativedb-data](https://github.com/alloc8or/gta5-nativedb-data).
* `python3 tools/make_sounds.py` regenerates the original 8-bit sounds.
