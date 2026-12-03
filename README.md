# SillyCast: a chaotic GTA V single-player mod

* **Trevor**: whenever he starts to talk, his line is cut off and a random 8-bit sound effect plays instead. Sounds also play when he jumps or gets hurt.
* **Franklin**: wears a pair of round "mouse ears" stuck to his head.
* **Michael**: turns into an ogre-like stand-in. In cutscenes the ogre hides the real Michael, takes his spot and dances through the scene. In cutscenes without Michael, he photobombs the shot instead.

Press **F10** in game to turn everything on or off. Turning it off also gives Michael his real body back.

> Single-player only. Never use script mods in GTA Online.

## Install

1. Install [Script Hook V](http://www.dev-c.com/gtav/scripthookv/) (`ScriptHookV.dll` + `dinput8.dll` in the GTA V folder).
2. Install [ScriptHookVDotNet 3](https://github.com/scripthookvdotnet/scripthookvdotnet/releases) (copy its files to the GTA V folder).
3. Copy this repo's `scripts` folder into your GTA V folder, so you end up with:
   ```
   Grand Theft Auto V\scripts\SillyCast.cs
   Grand Theft Auto V\scripts\SillyCast.ini
   Grand Theft Auto V\scripts\SillyCast\TrevorSounds\*.wav
   ```
4. Start story mode. You should see a "SillyCast loaded" notification. ScriptHookVDotNet compiles the `.cs` file itself, so no build step is needed. If something goes wrong, check `ScriptHookVDotNet.log`.

## Making it *exactly* what you want

The mod comes with stand-ins because Mario sounds, Mickey ears and Shrek are owned by Nintendo, Disney and DreamWorks, so they can't be included. Everything can be swapped for the real thing on your own PC:

| Feature | Stand-in included | Upgrade to the real thing |
|---|---|---|
| Trevor's sounds | Original 8-bit boings/blings made by `tools/make_sounds.py` | Put any `.wav` clips in `scripts\SillyCast\TrevorSounds\`. Every `.wav` there is used at random. Delete the included ones if you only want yours. Must be `.wav` (convert `.mp3` with Audacity). |
| Franklin's ears | Bowling balls on his head (falls back to beach balls, then traffic cones) | Install an add-on ears prop, then put its model name first in `EarModels=` in `SillyCast.ini`. Tweak `LeftEarOffset`/`RightEarOffset` if they sit wrong. |
| Michael's ogre | `ig_orleans` (the game's own Bigfoot) | Install an add-on Shrek ped (e.g. from gta5-mods.com, using its add-on ped instructions), then set `OgreModel=` to its model name. |

## Known quirks

* **Missions:** story missions check that you're really Michael, so by default he's turned back while a mission runs (`RestoreDuringMissions`). He's still an ogre in cutscenes, which don't run that check. When he's turned back he wears his default outfit.
* Changing models normally deletes weapons. The mod saves them and gives them back.
* Some cutscenes call Michael by a different internal name. In those, the ogre photobombs the scene instead of replacing Michael.
* Sounds play through Windows rather than the game's audio, so the in-game volume slider doesn't affect them.
* Ear position depends on the prop. Adjust the offsets in the `.ini` and reload with the ScriptHookVDotNet console (`F4`, then `Reload()`).
