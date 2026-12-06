# Silly Trainer: notes for future sessions

This repo is a single GTA V story-mode trainer, `SillyTrainer.asi` (C++, Script Hook V). **Every new mod is added as a module in this trainer**, not as a separate script or `.asi`. There are two menus:

* **F6 Silly Garage:** vehicle mods. The main list is "which vehicle do you want to spawn?", and per-vehicle settings sit under "Vehicle settings".
* **F7 Silly Cast:** character mods, powers (Ninja Arts) and everything else.

## Adding a vehicle (F6)

Derive from `VehicleModule` (`src/common/vehicle_module.h`). It already handles spawning, model fallbacks, paint (IDs or RGB), plate, livery, upgrades, engine power, underglow, the sound horn, live restyling and the settings menu. You supply defaults and any extras:

```cpp
#include "../common/vehicle_module.h"

class MyCar : public VehicleModule
{
public:
    const char* id() const override { return "MyCar"; }
    const char* title() const override { return "My Car"; }
    const char* description() const override { return "One line shown under the menu."; }
protected:
    VehicleDefaults defaults() const override
    {
        VehicleDefaults d;
        d.models = "in_game_model,fallback_model"; d.plate = "MYCAR";
        d.customPaint = true; d.mainR = 200; d.mainG = 30; d.mainB = 30;
        return d;
    }
    // Optional hooks: spawnMessage, loadExtras, buildExtras, onDress, onSpawned, onDespawn, onDrive, onNotDriving
};

REGISTER_MODULE(MyCar)
```

See `Kachow.cpp` (boost in `onDrive`) and `MysteryMachine.cpp` (passengers in `onSpawned`/`onDespawn`). Put horn `.wav`s in `release/SillyTrainer/SillyTrainer/<id>/Sounds/` (extend `tools/make_sounds.py` for originals) and add a `[<id>]` section to the `.ini` with every standard vehicle key.

## Adding a character / other mod (F7)

1. Create `src/modules/<Name>.cpp`:
   ```cpp
   #include "../common/module.h"

   class MyMod : public Module
   {
       bool on = true;
   public:
       const char* id() const override { return "MyMod"; }            // .ini section + data folder
       const char* title() const override { return "Who: What"; }     // main menu entry
       const char* description() const override { return "One line shown under the menu."; }
       void load() override { bindBool("MyMod", "Enabled", &on, true); }   // bindInt/Float/String too
       void buildMenu(Menu& m) override { m.toggle("Enabled", &on); }      // action/number/list/text/submenu
       void tick() override { if (!on) return; /* runs every frame */ }
   };

   REGISTER_MODULE(MyMod)
   ```
2. Add its defaults as a `[MyMod]` section in `release/SillyTrainer/SillyTrainer.ini`, with short comments.
3. If it needs sounds, put them in `release/SillyTrainer/SillyTrainer/<id>/Sounds/`. `tools/build.sh` embeds them in the `.asi` (as `SND_<ID>_<FILE>`), and `SoundBank::loadFolderOrEmbedded(dataDir() + "\\Sounds")` plays the user's own folder if it exists, otherwise the built-in ones. The install must stay a single drag-and-drop `.asi`: no loose files are required. The default `.ini` is embedded too and written on first run.
4. Need a native that isn't in `src/common/natives.h`? Add its name to `WANTED` in `tools/gen_natives.py` and regenerate from alloc8or's `natives.json`. Never hand-write native hashes.
5. Run `tools/build.sh`, then update the module table in `README.md` and `release/SillyTrainer/SillyTrainer-README.txt`.
6. Commit the rebuilt `release/SillyTrainer/SillyTrainer.asi` and `dist/SillyTrainer.zip`, and send the user the zip.
7. Test a fresh install with only the `.asi` in the run folder (it must write the `.ini` and play built-in sounds).

## Conventions

* Menu changes that affect something already spawned should apply live. Pass a callback (see Kachow's `restyle()` and Franklin's `refresh()`).
* Settings saved with `bind*()` are written back to the `.ini` when a menu closes. `bind*()` keeps the pointer forever, so only bind members or statics. Binding a local caused a crash on save once.
* **No per-mod hotkeys.** Every feature is reached through the F6/F7 menus (user's request). In-vehicle or on-foot actions should use a game control (e.g. Kachow's boost uses the duck control) rather than a keyboard key. Never use F5: the user has another mod on it. F6 and F7 are the menus.
* **Modded weapons are standalone and must not replace real weapons** (user's request). They go in the weapon wheel via `src/common/weapon_wheel.h`: by default (`[WeaponWheel] Mode = 0`) they live behind the **Fists** slot (open wheel, highlight Fists, scroll; the trainer draws the list). Call `wheelRegister(name, blurb)` in `load()` for each weapon (append; registration order is the list order). Each frame, `wheelHeld()` returning your index means "equip it"; when you equip one yourself call `wheelSelect(index)`, when you put it away call `wheelPutAway(index)`, and hold `wheelProxy(index)` (0 = Fists). Put it away when the selected weapon isn't that. The optional borrow mode (`Mode = 1`) still hands out a handgun per weapon from `[WeaponWheel] Handguns` (never Pistol, Combat Pistol, AP Pistol, Pistol .50, Heavy Pistol, Up-n-Atomizer or Stun Gun); keep `DEFAULT_POOL` and the release README mapping table in step if weapons are added.
* "Weapon-like" powers derive from `PowerModule` (`src/common/powers.h`): fill `held` (hand prop slots) and `weapons` (each with moves) in `buildArsenal()`, bind settings onto the base members, then `registerWheel(groupLabel, rank, borrow)`. See `NinjaArts.cpp` and `CursedTechniques.cpp` (JJK, 24 characters; `rank` 1 lists them after Ninja Arts, `borrow = false` keeps them out of borrow mode). Besides the helpers listed at the end of this bullet it has `summon` (allied peds, 6 max), `domain` (one area effect at a time with a screen tint), `beam`, `heal`, `teleportMe`, `inCone`, `pickPed` and shield/regen/armor/slow buffs. The player holds Fists (or the borrowed handgun in borrow mode), a prop is attached to the right hand, and the game controls Attack (24), Reload (45) and weapon wheel next/prev (14/15) are disabled and read with `IS_DISABLED_CONTROL_JUST_PRESSED`. Picking a real weapon puts it away. Skip game input while `g_menusOpen > 0` (menu.h). It has reusable helpers: an aim raycast, owned explosions, timers (`after`), temporary props and fires, projectiles, and push/freeze/tornado holds. Area effects use `shv::worldGetAllPeds`/`worldGetAllVehicles`, which are optional exports and may be null.
* Media playback: `src/common/media.h`. It has a radio slot and a TV slot, played on a dedicated thread through MFPlay, which is loaded at run time (never link mfplay/mfplat: Windows N would fail to load the whole `.asi`). MCI is the audio fallback. Video goes in an owned popup window over the game. Modules send `media::play/stop/pause` and read `media::status(slot)`, matching the `serial`. `scanChannels()` turns `SillyTrainer\<id>\<folder>\*` into channels. Set the env var `SILLY_MEDIA_DEBUG=1` to log the media thread. To test it under Wine you need the gstreamer plugins (`gstreamer1.0-plugins-{base,good,bad} gstreamer1.0-libav`), `~/.asoundrc` with `pcm.!default { type null }` (audio then runs faster than real time), and Xvfb plus `DISPLAY` for windows. Make test files with ffmpeg.
* Money, weapons, outfits: `src/common/player.h`. Spend and pay with `money::spend(amount, what)` / `money::add(amount)`: they use the story character's `SPn_TOTAL_CASH` stat, or My Character's own wallet while you play them. `collectWeapons`/`giveWeapons`, `Outfit::capture/apply`, `fadeOut`, `teleportPlayer`, `addBlip`/`removeBlip` and `helpText` live there too.
* F6 extras that aren't spawnable cars (e.g. the Online Dealership) use `Category::Garage`: they get their own submenu in F6. The dealership's catalog is generated by `tools/gen_catalog.py` from DurtyFree's `vehicles.json` (prices are invented).
* Online-style jobs (heists, enterprise source/sell runs): `src/common/jobs.h`. Fill a `jobs::Spec` (kind, target, drop, guards, wanted level, payout, `onSuccess`/`onFail`) and call `jobs::runner().start(spec)`. One job runs at a time; Heists' `tick()` drives it. `jobs::pickDrop()` picks a far hideout or an owned property (`jobs::bases()`, filled by Properties and Enterprises).
* Menus that rebuild their own items (e.g. a business submenu after buying) must defer the rebuild to `tick()`: clearing `items` while one of its callbacks is running destroys the running `std::function`.
* Input: `main.cpp` calls `updateInput()` once per frame; `keyJustPressed`/`keyHeld` merge ScriptHookV's keyboard handler with `GetAsyncKeyState` polling. Any loop that waits frames must use `waitFrame()`, not `shv::scriptWait`.
* Old standalone copies of mods ignore the menu. If a module replaces an older standalone mod, add its file names to `warnAboutOldCopies()` in `main.cpp`.
* Entities: create with `bScriptHost = TRUE` and clean them up with `deleteEntity()` when disabled.
* Player model swaps must save and restore weapons (see `OgreMichael::changePlayerModel`).
* Third-party characters, sounds and models (Nintendo, Disney, Pixar, DreamWorks...) are never bundled. Ship an original or in-game stand-in, and make the model name or sound folder configurable so the user can supply their own.
* Single-player only. The code targets C++17 / MinGW-w64; keep `-Wall -Wextra` clean.

## Testing without the game

There's no GTA here. Smoke-test under Wine (`apt install wine64`; run it with `env -i`, because the session's environment crashes Wine) with a fake `ScriptHookV.dll` that exports the same decorated names (see `src/common/shv.h`) and a host exe that loads the `.asi`, then simulates frames and key presses. To check that a toggle actually works, log a native that shows the effect (e.g. `CREATE_OBJECT`, `SET_PLAYER_MODEL`) and count calls before, during and after turning it off. Space simulated presses of the same key at least 5 frames apart, or the second press lands while the first is still held and is (correctly) ignored. Always check the run ends with `exit code 0` and no `bad_alloc`/`terminate`. Tell the user what was and wasn't verified. In-game behaviour (placement, feel) still needs them to check.
