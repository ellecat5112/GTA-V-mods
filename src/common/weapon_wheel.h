// Modded weapons in the game's real weapon wheel (handgun section).
//
// GTA V can't show brand-new wheel entries without an add-on weapon pack (custom models plus
// edits to the game's archives, so no drag-and-drop). Instead each modded weapon borrows one
// handgun: the trainer puts it in your inventory, and while it's selected the gun is hidden,
// it can't fire, and the module that registered it takes over (hand prop, triggers, HUD).
//
// For a module: call wheelRegister() in load() for each weapon, then each frame use
// wheelHeld() to see which of yours is selected and wheelSelect() to switch to one.
// [WeaponWheel] Handguns in the .ini lists the handguns to borrow, in order of registration.
#pragma once
#include "menu.h"

struct WheelWeapon
{
    std::string name, blurb;
    Hash proxy = 0;
};

namespace wheel
{
    inline bool enabled = true;
    inline std::string poolRaw;
    inline std::vector<WheelWeapon> weapons;
    inline int lastPed = 0;
    inline DWORD nextCheck = 0;

    // Least-missed first: online-only handguns, then the rarer story-mode ones.
    inline const char* DEFAULT_POOL =
        "WEAPON_GADGETPISTOL,WEAPON_NAVYREVOLVER,WEAPON_CERAMICPISTOL,WEAPON_PISTOLXM3,"
        "WEAPON_SNSPISTOL_MK2,WEAPON_PISTOL_MK2,WEAPON_REVOLVER_MK2,WEAPON_MARKSMANPISTOL,"
        "WEAPON_DOUBLEACTION,WEAPON_FLAREGUN,WEAPON_SNSPISTOL,WEAPON_VINTAGEPISTOL,WEAPON_REVOLVER";

    inline std::string gunName(Hash h)
    {
        static const char* names[][2] = {
            { "WEAPON_GADGETPISTOL", "Perico Pistol" }, { "WEAPON_NAVYREVOLVER", "Navy Revolver" },
            { "WEAPON_CERAMICPISTOL", "Ceramic Pistol" }, { "WEAPON_PISTOLXM3", "WM 29 Pistol" },
            { "WEAPON_SNSPISTOL_MK2", "SNS Pistol Mk II" }, { "WEAPON_PISTOL_MK2", "Pistol Mk II" },
            { "WEAPON_REVOLVER_MK2", "Heavy Revolver Mk II" }, { "WEAPON_MARKSMANPISTOL", "Marksman Pistol" },
            { "WEAPON_DOUBLEACTION", "Double-Action Revolver" }, { "WEAPON_FLAREGUN", "Flare Gun" },
            { "WEAPON_SNSPISTOL", "SNS Pistol" }, { "WEAPON_VINTAGEPISTOL", "Vintage Pistol" },
            { "WEAPON_REVOLVER", "Heavy Revolver" }, { "WEAPON_PISTOL", "Pistol" },
            { "WEAPON_COMBATPISTOL", "Combat Pistol" }, { "WEAPON_APPISTOL", "AP Pistol" },
            { "WEAPON_PISTOL50", "Pistol .50" }, { "WEAPON_HEAVYPISTOL", "Heavy Pistol" },
            { "WEAPON_RAYPISTOL", "Up-n-Atomizer" }, { "WEAPON_STUNGUN", "Stun Gun" },
        };
        for (auto& n : names)
            if (joaat(n[0]) == h) return n[1];
        return "another weapon";
    }

    inline void assign()
    {
        std::vector<std::string> pool;
        std::string s = poolRaw + ",";
        size_t start = 0, comma;
        while ((comma = s.find(',', start)) != std::string::npos)
        {
            std::string item = trim(s.substr(start, comma - start));
            if (!item.empty()) pool.push_back(item);
            start = comma + 1;
        }
        for (size_t i = 0; i < weapons.size(); ++i)
            weapons[i].proxy = i < pool.size() ? joaat(pool[i].c_str()) : 0;
        nextCheck = 0;
    }

    inline void removeBorrowed()
    {
        int p = PLAYER_PED_ID();
        for (const WheelWeapon& w : weapons)
            if (w.proxy && HAS_PED_GOT_WEAPON(p, w.proxy, FALSE)) REMOVE_WEAPON_FROM_PED(p, w.proxy);
    }

    inline void hudText(const std::string& s, float x, float y, float scale, int r, int g, int b)
    {
        SET_TEXT_FONT(4);
        SET_TEXT_SCALE(0.0f, scale);
        SET_TEXT_COLOUR(r, g, b, 255);
        SET_TEXT_JUSTIFICATION(0);
        SET_TEXT_WRAP(0.0f, 1.0f);
        SET_TEXT_OUTLINE();
        BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
        ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(s.substr(0, 99).c_str());
        END_TEXT_COMMAND_DISPLAY_TEXT(x, y, 0);
    }
}

// Returns the weapon's index. Call from Module::load().
inline int wheelRegister(const std::string& name, const std::string& blurb)
{
    wheel::weapons.push_back(WheelWeapon{ name, blurb, 0 });
    wheel::assign();
    return (int)wheel::weapons.size() - 1;
}

// The handgun a registered weapon borrows, or 0 if it isn't in the wheel.
inline Hash wheelProxy(int index)
{
    if (!wheel::enabled || index < 0 || index >= (int)wheel::weapons.size()) return 0;
    return wheel::weapons[(size_t)index].proxy;
}

// Index of the registered weapon the player has selected right now, or -1.
inline int wheelHeld()
{
    if (!wheel::enabled) return -1;
    Hash sel = GET_SELECTED_PED_WEAPON(PLAYER_PED_ID());
    for (size_t i = 0; i < wheel::weapons.size(); ++i)
        if (wheel::weapons[i].proxy && wheel::weapons[i].proxy == sel) return (int)i;
    return -1;
}

inline void wheelSelect(int index)
{
    Hash h = wheelProxy(index);
    if (h) SET_CURRENT_PED_WEAPON(PLAYER_PED_ID(), h, TRUE);
}

// Call from main.cpp after every module's load().
inline void wheelLoad()
{
    bindBool("WeaponWheel", "Enabled", &wheel::enabled, true);
    bindString("WeaponWheel", "Handguns", &wheel::poolRaw, wheel::DEFAULT_POOL);
    wheel::assign();
}

// Once per frame from main.cpp.
inline void wheelTick()
{
    if (!wheel::enabled || wheel::weapons.empty()) return;
    int p = PLAYER_PED_ID();
    if (!exists(p) || IS_PED_DEAD_OR_DYING(p, TRUE)) return;

    // Keep them in the inventory (each character has their own). Missions that take your
    // weapons away are left alone.
    DWORD t = GetTickCount();
    if ((p != wheel::lastPed || (int)(t - wheel::nextCheck) >= 0) && !GET_MISSION_FLAG())
    {
        for (const WheelWeapon& w : wheel::weapons)
        {
            if (!w.proxy) continue;
            if (!HAS_PED_GOT_WEAPON(p, w.proxy, FALSE)) GIVE_WEAPON_TO_PED(p, w.proxy, 100, FALSE, FALSE);
            else if (GET_AMMO_IN_PED_WEAPON(p, w.proxy) <= 0) SET_PED_AMMO(p, w.proxy, 100, FALSE);
        }
        wheel::lastPed = p;
        wheel::nextCheck = t + 2000;
    }

    // While one is selected: hide the borrowed gun, its ammo counter and reticle, and never fire it.
    if (wheelHeld() >= 0)
    {
        SET_PED_CURRENT_WEAPON_VISIBLE(p, FALSE, FALSE, FALSE, FALSE);
        HIDE_HUD_COMPONENT_THIS_FRAME(2);   // weapon icon / ammo
        HIDE_HUD_COMPONENT_THIS_FRAME(14);  // reticle
        for (int c : { 24, 257, 45, 140, 141, 142, 143, 263, 264 }) DISABLE_CONTROL_ACTION(0, c, TRUE);
    }

    // Weapon wheel open: label the borrowed gun with the modded weapon's real name.
    if (IS_CONTROL_PRESSED(0, 37) || IS_DISABLED_CONTROL_PRESSED(0, 37))
    {
        Hash h = HUD_GET_WEAPON_WHEEL_CURRENTLY_HIGHLIGHTED();
        for (const WheelWeapon& w : wheel::weapons)
        {
            if (!w.proxy || w.proxy != h) continue;
            DRAW_RECT(0.5f, 0.655f, 0.22f, 0.075f, 0, 0, 0, 200, FALSE);
            wheel::hudText(w.name, 0.5f, 0.622f, 0.55f, 255, 160, 40);
            wheel::hudText(w.blurb, 0.5f, 0.657f, 0.3f, 230, 230, 230);
            break;
        }
    }
}

inline void wheelBuildMenu(Menu& m)
{
    m.toggle("Show in weapon wheel", &wheel::enabled, [] {
        if (wheel::enabled) wheel::nextCheck = 0;
        else wheel::removeBorrowed();
    }, "Modded weapons sit in the handgun section of the weapon wheel (Tab).");
    for (size_t i = 0; i < wheel::weapons.size(); ++i)
    {
        const WheelWeapon& w = wheel::weapons[i];
        int idx = (int)i;
        m.action(w.name, [idx] { wheelSelect(idx); },
                 w.proxy ? "Handgun section, in place of the " + wheel::gunName(w.proxy) + ". Select to equip."
                         : std::string("Not in the wheel: add another handgun to Handguns in the .ini."));
    }
    m.text("Borrowed handguns", &wheel::poolRaw, 250, [] { wheel::removeBorrowed(); wheel::assign(); },
           "Comma-separated weapon names, one per modded weapon, in menu order.");
    m.action("Remove borrowed handguns", [] { wheel::removeBorrowed(); },
             "Takes them out of this character's inventory (they come back while the wheel is on).");
}
