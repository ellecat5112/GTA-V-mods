// SillyTrainer.asi - one trainer menu (F6) that hosts every mod in src/modules/.
#include "common/module.h"

static Menu g_root("Main menu");
static MenuController g_menu(&g_root);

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

static void ScriptMain()
{
    std::srand(GetTickCount());

    std::string openKeyName;
    bindString("Menu", "OpenKey", &openKeyName, "F6");
    g_menu.openKey = parseKey(openKeyName);
    if (!g_menu.openKey) g_menu.openKey = VK_F6;
    g_menu.onClose = [] { saveSettings(); };

    std::vector<Module*> mods = moduleRegistry();
    std::sort(mods.begin(), mods.end(), [](Module* a, Module* b) { return std::string(a->title()) < b->title(); });
    for (Module* m : mods)
    {
        m->load();
        m->buildMenu(g_root.submenu(m->title(), m->description()));
    }
    g_root.action("Save settings now", [] { saveSettings(); notify("Settings saved to SillyTrainer.ini"); },
                  "Settings are also saved every time you close the menu.");

    notify("~p~Silly Trainer~s~ loaded. Press ~y~" + openKeyName + "~s~ to open.");
    warnAboutOldCopies();

    for (;;)
    {
        updateInput();
        for (Module* m : mods) m->tick();
        g_menu.tick();
        shv::scriptWait(0);
    }
}

SHV_MOD("SillyTrainer", ScriptMain)
