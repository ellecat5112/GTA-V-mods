// Modded weapons in the game's weapon wheel.
//
// GTA V can't show brand-new wheel entries without an add-on weapon pack (custom models plus
// edits to the game's archives, so no drag-and-drop). Two ways round that:
//
//   Standalone (default): the modded weapons live behind the Fists slot. Open the wheel,
//     highlight Fists and scroll to pick one; nothing in your inventory is touched.
//   Borrow handguns: each modded weapon borrows one handgun from [WeaponWheel] Handguns. While
//     it's selected the gun is hidden and can't fire.
//
// For a module: call wheelRegister() in load() for each weapon, then each frame use wheelHeld()
// to see which of yours is selected, wheelSelect() to switch to one, wheelProxy() for the game
// weapon the player holds meanwhile (Fists in standalone mode) and wheelPutAway() when done.
#pragma once
#include "menu.h"
#include <algorithm>

struct WheelWeapon
{
    std::string name, blurb, group;
    int rank = 0;         // list order behind Fists: lower first, then registration order
    bool borrow = true;   // may take a handgun in borrow mode
    Hash proxy = 0;
};

namespace wheel
{
    inline bool enabled = true;
    inline int mode = 0;          // 0 standalone (behind Fists), 1 borrow handguns
    inline int chosen = -1;       // standalone: the modded weapon "in" the fists, -1 = plain fists
    inline int browse = -1;       // standalone: what the open wheel is showing
    inline bool wasOpen = false, highlightedFists = false;
    inline DWORD chosenAt = 0;
    inline Hash unarmed() { return joaat("WEAPON_UNARMED"); }
    inline bool borrowing() { return enabled && mode == 1; }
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

    inline std::vector<std::string> pool()
    {
        std::vector<std::string> v;
        std::string s = poolRaw + ",";
        size_t start = 0, comma;
        while ((comma = s.find(',', start)) != std::string::npos)
        {
            std::string item = trim(s.substr(start, comma - start));
            if (!item.empty()) v.push_back(item);
            start = comma + 1;
        }
        return v;
    }

    // Weapon indices in the order they're listed behind Fists.
    inline std::vector<int> view()
    {
        std::vector<int> v;
        for (size_t i = 0; i < weapons.size(); ++i) v.push_back((int)i);
        std::stable_sort(v.begin(), v.end(), [](int a, int b) { return weapons[(size_t)a].rank < weapons[(size_t)b].rank; });
        return v;
    }

    inline void assign()
    {
        std::vector<std::string> p = pool();
        size_t next = 0;
        for (WheelWeapon& w : weapons)
            w.proxy = mode == 1 && w.borrow && next < p.size() ? joaat(p[next++].c_str()) : 0;
        nextCheck = 0;
    }

    // Takes away the handguns borrow mode hands out (one per borrowing modded weapon).
    inline void removeBorrowed()
    {
        int ped = PLAYER_PED_ID();
        std::vector<std::string> p = pool();
        size_t borrowers = 0;
        for (const WheelWeapon& w : weapons) if (w.borrow) ++borrowers;
        for (size_t i = 0; i < borrowers && i < p.size(); ++i)
        {
            Hash h = joaat(p[i].c_str());
            if (HAS_PED_GOT_WEAPON(ped, h, FALSE)) REMOVE_WEAPON_FROM_PED(ped, h);
        }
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

// Returns the weapon's index. Call from Module::load(). `group` (e.g. "Ninja Arts") is shown in
// the list behind Fists, and left/right jumps between groups. `rank` orders modules in that list
// (modules load alphabetically). `borrow` = false keeps a weapon out of borrow mode (menu only there).
inline int wheelRegister(const std::string& name, const std::string& blurb, const std::string& group = "",
                         int rank = 0, bool borrow = true)
{
    wheel::weapons.push_back(WheelWeapon{ name, blurb, group, rank, borrow, 0 });
    wheel::assign();
    return (int)wheel::weapons.size() - 1;
}

// The game weapon the player holds while a modded weapon is out: the borrowed handgun, or 0
// (meaning Fists) in standalone mode or when the wheel is off.
inline Hash wheelProxy(int index)
{
    if (!wheel::borrowing() || index < 0 || index >= (int)wheel::weapons.size()) return 0;
    return wheel::weapons[(size_t)index].proxy;
}

// Index of the registered weapon the player has selected right now, or -1.
inline int wheelHeld()
{
    if (!wheel::enabled) return -1;
    Hash sel = GET_SELECTED_PED_WEAPON(PLAYER_PED_ID());
    if (wheel::mode == 0) return sel == wheel::unarmed() ? wheel::chosen : -1;
    for (size_t i = 0; i < wheel::weapons.size(); ++i)
        if (wheel::weapons[i].proxy && wheel::weapons[i].proxy == sel) return (int)i;
    return -1;
}

// Switch to a registered weapon (also call it when your module equips one some other way).
inline void wheelSelect(int index)
{
    if (index < 0 || index >= (int)wheel::weapons.size()) return;
    if (wheel::enabled && wheel::mode == 0) { wheel::chosen = index; wheel::chosenAt = GetTickCount(); }
    Hash h = wheelProxy(index);
    SET_CURRENT_PED_WEAPON(PLAYER_PED_ID(), h ? h : wheel::unarmed(), TRUE);
}

// The module put its weapon away: back to plain fists.
inline void wheelPutAway(int index)
{
    if (wheel::chosen == index) wheel::chosen = -1;
    Hash h = wheelProxy(index);
    if (h && GET_SELECTED_PED_WEAPON(PLAYER_PED_ID()) == h) SET_CURRENT_PED_WEAPON(PLAYER_PED_ID(), wheel::unarmed(), TRUE);
}

// Call from main.cpp after every module's load().
inline void wheelLoad()
{
    bindBool("WeaponWheel", "Enabled", &wheel::enabled, true);
    bindInt("WeaponWheel", "Mode", &wheel::mode, 0);
    bindString("WeaponWheel", "Handguns", &wheel::poolRaw, wheel::DEFAULT_POOL);
    if (wheel::mode != 1) wheel::mode = 0;
    wheel::assign();
}

namespace wheel
{
// Standalone mode: the modded weapons are a list behind the Fists slot of the open wheel.
inline void tickStandalone(int p)
{
    bool open = IS_CONTROL_PRESSED(0, 37) || IS_DISABLED_CONTROL_PRESSED(0, 37);
    Hash sel = GET_SELECTED_PED_WEAPON(p);
    // Picked a real weapon (or the game took the fists away): the modded weapon goes too.
    if (chosen >= 0 && sel != unarmed() && (int)(GetTickCount() - chosenAt) > 1000 && !open) chosen = -1;

    if (open)
    {
        std::vector<int> order = view();
        int n = (int)weapons.size();
        if (!wasOpen)
        {
            browse = -1;
            for (int i = 0; i < n; ++i) if (order[(size_t)i] == chosen) browse = i;
        }
        Hash h = HUD_GET_WEAPON_WHEEL_CURRENTLY_HIGHLIGHTED();
        highlightedFists = h == unarmed();
        if (highlightedFists)
        {
            auto pressed = [](int c) { return IS_CONTROL_JUST_PRESSED(0, c) || IS_DISABLED_CONTROL_JUST_PRESSED(0, c); };
            auto wrap = [n](int b) { return ((b + 1) % (n + 1) + n + 1) % (n + 1) - 1; };  // -1 .. n-1
            auto groupOf = [&order](int b) { return b < 0 ? std::string("\1fists") : weapons[(size_t)order[(size_t)b]].group; };
            int step = 0, jump = 0;
            for (int c : { 14, 16, 241 }) if (pressed(c)) step = 1;
            for (int c : { 15, 17, 242 }) if (pressed(c)) step = -1;
            if (pressed(175)) jump = 1;   // right: first weapon of the next group
            if (pressed(174)) jump = -1;
            if (step) browse = wrap(browse + step);
            else if (jump > 0)
            {
                std::string g = groupOf(browse);
                for (int i = 0; i <= n && groupOf(browse) == g; ++i) browse = wrap(browse + 1);
            }
            else if (jump < 0)  // left: first weapon of the previous group
            {
                std::string g = groupOf(browse);
                for (int i = 0; i <= n && groupOf(browse) == g; ++i) browse = wrap(browse - 1);
                g = groupOf(browse);
                for (int i = 0; i <= n && browse >= 0 && wrap(browse - 1) >= 0 && groupOf(wrap(browse - 1)) == g; ++i) browse = wrap(browse - 1);
            }
            DRAW_RECT(0.5f, 0.648f, 0.26f, 0.1f, 0, 0, 0, 200, FALSE);
            if (browse < 0)
            {
                hudText("< Fists >", 0.5f, 0.617f, 0.55f, 255, 255, 255);
                hudText("Scroll for modded weapons (" + std::to_string(n) + "), left/right jumps groups", 0.5f, 0.655f, 0.3f, 230, 230, 230);
            }
            else
            {
                const WheelWeapon& w = weapons[(size_t)order[(size_t)browse]];
                if (!w.group.empty()) hudText(w.group + "  (left/right: other groups)", 0.5f, 0.596f, 0.26f, 200, 200, 200);
                hudText("< " + w.name + " >", 0.5f, 0.617f, 0.55f, 255, 160, 40);
                hudText(w.blurb, 0.5f, 0.655f, 0.3f, 230, 230, 230);
            }
            hudText(std::to_string(browse + 2) + " / " + std::to_string(n + 1), 0.5f, 0.68f, 0.26f, 180, 180, 180);
        }
        else
            hudText("Modded weapons: highlight Fists", 0.5f, 0.66f, 0.3f, 200, 200, 200);
    }
    else if (wasOpen && highlightedFists)
    {
        // Closed on Fists: that's the pick.
        chosen = browse < 0 ? -1 : view()[(size_t)browse];
        chosenAt = GetTickCount();
        SET_CURRENT_PED_WEAPON(p, unarmed(), TRUE);
    }
    wasOpen = open;

    if (chosen >= 0 && sel == unarmed())
        for (int c : { 24, 257, 140, 141, 142, 143, 263, 264 }) DISABLE_CONTROL_ACTION(0, c, TRUE);  // no punching
}
}

// Once per frame from main.cpp.
inline void wheelTick()
{
    if (!wheel::enabled || wheel::weapons.empty()) return;
    int p = PLAYER_PED_ID();
    if (!exists(p) || IS_PED_DEAD_OR_DYING(p, TRUE)) { wheel::chosen = -1; return; }
    if (wheel::mode == 0) { wheel::tickStandalone(p); return; }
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
        else { if (wheel::mode == 1) wheel::removeBorrowed(); wheel::chosen = -1; }
    }, "Off: modded weapons are only picked from their own menus.");
    m.list("Where they go", &wheel::mode, { "Behind Fists (standalone)", "Borrow handguns" }, [] {
        if (wheel::mode == 0) wheel::removeBorrowed();  // left borrow mode: hand the guns back
        wheel::chosen = -1;
        wheel::assign();
    }, "Behind Fists: open the wheel, highlight Fists, scroll. Nothing is replaced.");
    // The weapons, one submenu per group, in the order they're listed behind Fists.
    std::vector<std::pair<std::string, Menu*>> groups;
    for (int idx : wheel::view())
    {
        const WheelWeapon& w = wheel::weapons[(size_t)idx];
        Menu* sub = &m;
        if (!w.group.empty())
        {
            sub = nullptr;
            for (auto& g : groups) if (g.first == w.group) sub = g.second;
            if (!sub) { sub = &m.submenu(w.group); groups.push_back({ w.group, sub }); }
        }
        sub->action(w.name, [idx] { wheelSelect(idx); }, [&w] {
            if (wheel::mode == 0) return std::string("Behind Fists in the weapon wheel. Select to equip.");
            if (!w.borrow) return std::string("Borrow mode: not in the wheel, equip it from its own menu.");
            return w.proxy ? "Handgun section, in place of the " + wheel::gunName(w.proxy) + ". Select to equip."
                           : std::string("Not in the wheel: add another handgun to Handguns in the .ini.");
        }());
    }
    m.text("Borrowed handguns", &wheel::poolRaw, 250, [] { wheel::assign(); },
           "Borrow mode only. Comma-separated weapon names, one per modded weapon, in menu order.");
    m.action("Remove borrowed handguns", [] { wheel::removeBorrowed(); },
             "Takes the handguns borrow mode (or an older version) gave you out of this character's inventory.");
}
