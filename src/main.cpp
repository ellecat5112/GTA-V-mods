// SillyTrainer.asi - one trainer menu (F6) that hosts every mod in src/modules/.
#include "common/module.h"

static Menu g_root("Main menu");
static MenuController g_menu(&g_root);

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

    for (;;)
    {
        for (Module* m : mods) m->tick();
        g_menu.tick();
        shv::scriptWait(0);
    }
}

SHV_MOD("SillyTrainer", ScriptMain)
