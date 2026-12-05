SILLY MOD INSTALLER - installs GTA V story-mode mods for you
============================================================

Works with GTA V Enhanced and GTA V Legacy (Steam, and it also looks in the usual Rockstar
Launcher / Epic folders). Single-player only: never use mods in GTA Online.

SETTING IT UP (once)
1. Make a folder anywhere, e.g. Documents\GTA Mods, and put SillyModInstaller.exe in it.
2. Double-click it. It finds GTA V through Steam by itself. If it can't, drag your GTA V
   folder into the window (Steam: right-click GTA V > Manage > Browse local files).
   Windows may say "Windows protected your PC" because the program isn't signed:
   click "More info" > "Run anyway".
3. It makes a folder called "Mods To Install" next to itself.

INSTALLING MODS
1. Download mods as usual (.zip, .rar, .7z, a folder, or loose .asi/.cs/.dll files) and put
   them in "Mods To Install".
2. Run SillyModInstaller.exe and press 1. For each mod it shows exactly what it will put in
   your game folder and asks "Install it?". Done mods move to "Mods To Install\Installed".
   You can also drag a single download straight onto SillyModInstaller.exe.
3. Press 2 to install (or update) the Silly Trainer: F6 vehicles, F7 characters and powers.

  First time? Most mods need Script Hook V. Press G: it opens the download pages. Get the
  build for YOUR edition (Enhanced or Legacy), save the .zip into "Mods To Install", press 1.
  Script mods (.cs or .dll files) also need ScriptHookVDotNet from the same menu.
  .rar/.7z downloads need 7-Zip installed (7-zip.org). .zip files work on their own.

HOW IT DECIDES WHERE FILES GO
  * A folder with an .asi file (or ScriptHookV.dll / dinput8.dll / ScriptHookVDotNet) is the
    mod's "game folder" part: it and everything next to it is copied into your GTA V folder.
  * A folder named "scripts" goes into GTA V\scripts.
  * Loose .cs/.vb scripts and script .dll files go into GTA V\scripts.
  * Downloads with several versions of the same mod ("Enhanced"/"Legacy", "Option A"/"Option B")
    get the one whose folder name matches your game. If it can't tell, it asks you.
  * Readmes, screenshots, SDK/sample/source folders are left out.
  * It never touches the game's own files: anything that replaces game files (.rpf, .ytd,
    .yft, .meta, .oiv...) is listed as "needs OpenIV" and NOT installed. Programs (.exe) inside
    downloads are never run or copied.
  * Anything it overwrites is backed up first in GTA V\SillyModInstaller\Backups.

OTHER BUTTONS
  3  Show installed mods (and any other .asi mods it finds)
  4  Remove a mod: deletes its files and puts back anything it replaced
  5  MOD LIST: finds every mod already in your game folder, even ones you installed by
     hand, and lets you switch each one ON or OFF. It finds:
       Script Hook V + ASI loader, ScriptHookVDotNet, every .asi mod (with its .ini and its
       data folder, e.g. Menyoo.asi + menyooStuff), every script in the scripts folder (with
       its settings and folder), and OpenIV's "mods" folder.
     Type a number to flip that mod, D + number to see its files, A = all off, N = all on.
     A switched-off mod is moved, untouched, into GTA V\SillyModInstaller\Disabled, so the
     game can't load it. Switching it on moves it back. Nothing is ever deleted.
  F  Switch ALL mods OFF (same as above, for every mod). Do this before playing GTA Online.
     Press F again to switch them back on for story mode. Mods you switched off one by
     one in the mod list stay off.
  R  RESTORE TO A CLEAN INSTALL: removes every file and folder in the game folder that isn't
     part of GTA V, so the game is back to how Steam installed it. How it tells them apart:
       * mods it finds (option 5's list), Script Hook V, ASI loaders, ReShade, mod settings,
         logs, backups (.bak) and leftover downloads are removed
       * the game's folders (x64, update...), .rpf archives and programs whose details say
         they're from Rockstar, NVIDIA, AMD, Microsoft, Valve or RAD are kept
       * anything it can't be sure about is listed, and only removed if you say so
     It shows the full list first. Then: K = keep a copy (moved to "Removed from GTA V" next
     to SillyModInstaller.exe, and U puts it all back) or D = delete for good (type DELETE).
     Finally it asks Steam to "verify integrity of game files", which repairs game archives
     that OpenIV mods edited and re-downloads anything removed by mistake.
     (Run SillyModInstaller.exe from outside the game folder for this.)
  U  Undo a clean-up that kept a copy
  G  Get Script Hook V / ScriptHookVDotNet
  O  Open the "Mods To Install" folder
  P  Pick a different game folder (saved in SillyModInstaller.ini next to the .exe)

TROUBLE?
  "Couldn't copy ... " -> close GTA V and the Rockstar launcher and try again.
  A game update broke mods -> wait for a new Script Hook V build, put the zip in
  "Mods To Install" and press 1 (it replaces the old one).
  Everything it installed is listed in GTA V\SillyModInstaller\installed.txt.
