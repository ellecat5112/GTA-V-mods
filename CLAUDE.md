# Silly Trainer: notes for future sessions

This repo is a single GTA V story-mode trainer, `SillyTrainer.asi` (C++, Script Hook V). **Every new mod is added as a module in this trainer**, not as a separate script or `.asi`. The user opens the menu with F6.

## Adding a mod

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
3. If it needs files (sounds etc.), put them in `release/SillyTrainer/SillyTrainer/<id>/` and use `dataDir()`.
4. Need a native that isn't in `src/common/natives.h`? Add its name to `WANTED` in `tools/gen_natives.py` and regenerate from alloc8or's `natives.json`. Never hand-write native hashes.
5. Run `tools/build.sh`, then update the module table in `README.md` and `release/SillyTrainer/SillyTrainer-README.txt`.
6. Commit the rebuilt `release/SillyTrainer/SillyTrainer.asi` and `dist/SillyTrainer.zip`, and send the user the zip.

## Conventions

* Menu changes that affect something already spawned should apply live. Pass a callback (see Kachow's `restyle()` and Franklin's `refresh()`).
* Settings saved with `bind*()` are written back to the `.ini` when the menu closes.
* **No per-mod hotkeys.** Every feature is reached through the F6 menu (user's request). In-vehicle or on-foot actions should use a game control (e.g. Kachow's boost uses the duck control) rather than a keyboard key. Never use F5: the user has another mod on it.
* Input: `main.cpp` calls `updateInput()` once per frame; `keyJustPressed`/`keyHeld` merge ScriptHookV's keyboard handler with `GetAsyncKeyState` polling. Any loop that waits frames must use `waitFrame()`, not `shv::scriptWait`.
* Old standalone copies of mods ignore the menu. If a module replaces an older standalone mod, add its file names to `warnAboutOldCopies()` in `main.cpp`.
* Entities: create with `bScriptHost = TRUE` and clean them up with `deleteEntity()` when disabled.
* Player model swaps must save and restore weapons (see `OgreMichael::changePlayerModel`).
* Third-party characters, sounds and models (Nintendo, Disney, Pixar, DreamWorks...) are never bundled. Ship an original or in-game stand-in, and make the model name or sound folder configurable so the user can supply their own.
* Single-player only. The code targets C++17 / MinGW-w64; keep `-Wall -Wextra` clean.

## Testing without the game

There's no GTA here. Smoke-test under Wine (`apt install wine64`; run it with `env -i`, because the session's environment crashes Wine) with a fake `ScriptHookV.dll` that exports the same decorated names (see `src/common/shv.h`) and a host exe that loads the `.asi`, then simulates frames and key presses. To check that a toggle actually works, log a native that shows the effect (e.g. `CREATE_OBJECT`, `SET_PLAYER_MODEL`) and count calls before, during and after turning it off. Tell the user what was and wasn't verified. In-game behaviour (placement, feel) still needs them to check.
