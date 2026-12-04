SILLY TRAINER - GTA V story mode joke-mod menu
==============================================

INSTALL (drag and drop)
1. Once: install Script Hook V (dev-c.com/gtav/scripthookv). Copy ScriptHookV.dll and
   dinput8.dll into your GTA V folder (the one with GTA5.exe).
2. Drag everything from this zip into your GTA V folder:
     SillyTrainer.asi
     SillyTrainer.ini
     SillyTrainer\  (folder with sounds)
3. Start story mode. F6 = vehicles, F7 = characters and powers.

IMPORTANT if you used the older versions: delete TrevorMarioVoice.asi, FranklinMouseEars.asi,
OgreMichael.asi, Kachow.asi (and their .ini files and folders), plus SillyCast.cs and any of those
names ending in .cs in your scripts folder. Old copies keep running and ignore the menu's
on/off toggles. The trainer shows a warning on startup if it finds any.

MENU CONTROLS
  F6                 Silly Garage: pick a vehicle to spawn (settings save when it closes)
  F7                 Silly Cast: character mods and Ninja Arts
  Arrow keys/NumPad  move, change values
  Enter / NumPad5    select
  Backspace/NumPad0  back
  Everything is in the menu; the mods have no hotkeys of their own.

WHAT'S IN IT
  F6 vehicles (paint, plate, extras under "Vehicle settings"):
  Kachow Race Car        red #95 stock car, sound horn, hold X while driving to boost
  Mystery Machine        teal-and-green 70s van, spooky horn, a dog and hippies ride along
  F7 characters:
  Franklin: Mouse Ears   ears on his head, with live position adjusting
  Michael: Ogre          Michael becomes an ogre who crashes cutscenes
  Trevor: 8-Bit Voice    his voice lines become 8-bit sound effects
  Ninja Arts             anime ninja powers you equip like weapons (see below)

NINJA ARTS (F7 > Ninja Arts: Shinobi Arsenal)
  Equip one from the menu and it appears in your right hand. While it's out:
    Attack (left mouse / RT)       cast the current jutsu
    Reload (R / B)                 next jutsu
    Mouse wheel (weapon next/prev) next ninja weapon
    Pick any real weapon           puts it away
  A chakra bar and the current jutsu show bottom right. Each jutsu costs chakra and has a cooldown.
  Ninja tools (in your hand):
    Kunai      Throw Kunai, Paper Bomb Kunai, Flying Thunder God (throw, then teleport to it)
    Shuriken   Shuriken, Shuriken Volley, Shadow Shuriken Storm
    Katana     Dash Slash, Whirlwind Slash, Lightning Edge
  Elemental scrolls (a scroll in your hand):
    Fire       Great Fireball, Phoenix Flowers, Dragon Flame, Ring of Fire, Great Inferno
    Water      Water Bullet, Water Dragon, Water Wall, Water Prison, Great Waterfall
    Lightning  Lightning Blade, Thunderbolt, False Darkness, Lightning Armor, Kirin
    Wind       Gale Palm, Vacuum Blades, Wind Shuriken, Great Breakthrough, Cyclone
    Earth      Earth Wall, Rock Spikes, Earth Dragon Bullet, Headhunter, Earthquake
  Kekkei Genkai rings (on your hand):
    Sharingan  Sharingan Focus (slow-mo), Genjutsu, Amaterasu, Kamui, Susanoo
    Rinnegan   Almighty Push, Universal Pull, Planetary Devastation, Preta Absorb, Soul Removal
    Wood       Wood Wall, Deep Forest, Wood Bind, Wood Dragon, Wood Clone
    Ice        Ice Needles, Flash Freeze, Ice Prison Field, Hailstorm, Ice Dragon
    Lava       Lava Globs, Molten Ground, Lava Stream, Eruption Wave, Volcano
  "Chakra and safety" has infinite chakra, damage, protection from your own jutsu (on by
  default) and "police ignore ninja chaos" (clears your wanted level, never during missions).
  "Clean up all jutsu effects" removes walls, trees, fires and clones and unfreezes people.
  If something you're holding sits wrong in your hand, fix it live under "Hand props".

YOUR OWN STUFF
  Sounds: put .wav files in SillyTrainer\Trevor\Sounds or SillyTrainer\Kachow\Sounds
  Shrek: install an add-on ped, then type its model name in Michael: Ogre > Ogre model
  McQueen: install an add-on car, then put its spawn name first in Kachow Race Car > Models
  Mystery Machine: install an add-on van, then put its spawn name first in Mystery Machine > Models
  Horn sounds: SillyTrainer\Kachow\Sounds and SillyTrainer\MysteryMachine\Sounds
  Ears: install an add-on prop and add its name to EarModels in SillyTrainer.ini
  Ninja props: the game has no scroll, shuriken or ring props that look the part, so stand-ins
    are used (a rolled paper, a gold disc, a bracelet). Put add-on prop names first in
    Ninja Arts > Hand props, or ScrollModels/ShurikenModels/RingModels in SillyTrainer.ini.

Single-player only. Never use mods in GTA Online.
If something doesn't work, look for SillyTrainer.log and ScriptHookV.log in the game folder.
