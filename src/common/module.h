// A module is one mod inside SillyTrainer. Each lives in its own file in src/modules/,
// registers itself with REGISTER_MODULE, and gets its own submenu, .ini section and data folder.
// Vehicle mods derive from VehicleModule (vehicle_module.h) instead and appear in the F6 garage.
#pragma once
#include "util.h"
#include "menu.h"
#include <algorithm>

// Which menu a module appears in: F6 garage (Vehicle: a spawnable VehicleModule; Garage: any other
// vehicle feature, shown as its own submenu in F6) or F7 cast (characters and everything else).
enum class Category { Vehicle, Character, Garage };

struct Module
{
    virtual ~Module() {}

    virtual Category category() const { return Category::Character; }

    // Short id: used as the .ini section and the data folder name (SillyTrainer\<id>\).
    virtual const char* id() const = 0;
    // Shown in the trainer's main menu.
    virtual const char* title() const = 0;
    // One-line description shown under the menu.
    virtual const char* description() const { return ""; }

    // Read settings with bindBool/bindInt/... (section = id()). Natives are safe to call here.
    virtual void load() {}
    // Add this module's items to its submenu.
    virtual void buildMenu(Menu& menu) = 0;
    // Called every frame, whether or not the menu is open.
    virtual void tick() {}

    // Folder for this module's files: <GTA V>\SillyTrainer\<id>
    std::string dataDir() const { return g_mod.dir + "\\SillyTrainer\\" + id(); }
};

inline std::vector<Module*>& moduleRegistry()
{
    static std::vector<Module*> v;
    return v;
}

struct ModuleRegistrar
{
    explicit ModuleRegistrar(Module* m) { moduleRegistry().push_back(m); }
};

#define REGISTER_MODULE(TYPE)                 \
    static TYPE g_module_instance_##TYPE;     \
    static ModuleRegistrar g_module_registrar_##TYPE(&g_module_instance_##TYPE);
