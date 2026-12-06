// SillyTrainer.asi - hosts every mod in src/modules/ behind two menus:
//   F6  Silly Garage: vehicle mods (pick one to spawn it, or tweak it under Vehicle settings)
//   F7  Silly Cast:   character mods and everything else
#include "common/vehicle_module.h"
#include "common/weapon_wheel.h"

static Menu g_garageRoot("Pick a vehicle");
static Menu g_castRoot("Main menu");
static MenuController g_garage(&g_garageRoot);
static MenuController g_cast(&g_castRoot);
static std::string g_garageKeyName, g_castKeyName;

// Older versions of these mods, installed separately, keep running on their own and ignore
// the trainer's toggles. Warn about any that are still in the game folder.
static void warnAboutOldCopies()
{
    const char* old[] = {
        "TrevorMarioVoice.asi", "FranklinMouseEars.asi", "OgreMichael.asi", "Kachow.asi",
        "scripts\\SillyCast.cs", "scripts\\TrevorMarioVoice.cs", "scripts\\FranklinMouseEars.cs",
        "scripts\\OgreMichael.cs", "scripts\\Kachow.cs",
    };
    std::string found;
    for (const char* f : old)
    {
        if (GetFileAttributesA((g_mod.dir + "\\" + f).c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        found += found.empty() ? f : std::string(", ") + f;
        logLine(std::string("Old separate mod still installed (delete it): ") + f);
    }
    if (!found.empty())
        notify("~r~Delete old mod copies~s~ (they ignore the menu): " + found);
}

// The string must outlive this call: bindString keeps a pointer to it for saveSettings().
static int menuKey(std::string& storage, const char* key, const char* def)
{
    bindString("Menu", key, &storage, def);
    int vk = parseKey(storage);
    return vk ? vk : parseKey(def);
}

static void addSaveItem(Menu& m)
{
    m.action("Save settings now", [] { saveSettings(); notify("Settings saved to SillyTrainer.ini"); },
             "Settings are also saved every time you close the menu.");
}

static void ScriptMain()
{
    std::srand(GetTickCount());
    writeDefaultIniIfMissing();

    g_garage.header = "Silly Garage";
    g_cast.header = "Silly Cast";
    g_garage.openKey = menuKey(g_garageKeyName, "VehicleMenuKey", "F6");
    g_cast.openKey = menuKey(g_castKeyName, "CharacterMenuKey", "F7");
    // Only one menu open at a time.
    g_garage.onOpen = [] { g_cast.close(); };
    g_cast.onOpen = [] { g_garage.close(); };
    g_garage.onClose = g_cast.onClose = [] { saveSettings(); };

    std::vector<Module*> mods = moduleRegistry();
    std::sort(mods.begin(), mods.end(), [](Module* a, Module* b) { return std::string(a->title()) < b->title(); });

    for (Module* m : mods) m->load();
    wheelLoad();  // after the modules have registered their weapons

    std::vector<VehicleModule*> vehicles;
    std::vector<Module*> garageExtras;
    for (Module* m : mods)
    {
        if (m->category() == Category::Vehicle) vehicles.push_back(static_cast<VehicleModule*>(m));
        else if (m->category() == Category::Garage) garageExtras.push_back(m);
        else m->buildMenu(g_castRoot.submenu(m->title(), m->description()));
    }
    wheelBuildMenu(g_castRoot.submenu("Weapon wheel", "Modded weapons (Ninja Arts, Cursed Techniques) behind Fists in the weapon wheel."));

    // Garage: the main list is "which vehicle do you want?"; settings live one level down.
    for (VehicleModule* v : vehicles)
        g_garageRoot.action(v->title(), [v] { v->spawn(); }, v->description());
    for (Module* m : garageExtras) m->buildMenu(g_garageRoot.submenu(m->title(), m->description()));
    Menu& settings = g_garageRoot.submenu("Vehicle settings", "Paint, plate, extras and more for each vehicle.");
    for (VehicleModule* v : vehicles) v->buildMenu(settings.submenu(v->title(), v->description()));
    g_garageRoot.action("Delete all my spawned vehicles", [vehicles] { for (VehicleModule* v : vehicles) v->despawn(); });
    addSaveItem(g_garageRoot);
    addSaveItem(g_castRoot);

    notify("~p~Silly Trainer~s~ loaded. ~y~F6~s~ = vehicles, ~y~F7~s~ = characters.");
    warnAboutOldCopies();

    for (;;)
    {
        updateInput();
        wheelTick();
        for (Module* m : mods) m->tick();
        g_garage.tick();
        g_cast.tick();
        shv::scriptWait(0);
    }
}

SHV_MOD("SillyTrainer", ScriptMain)
