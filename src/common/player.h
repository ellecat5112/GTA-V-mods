// Player helpers shared by the modules that swap the player's body or handle money:
// weapon loadouts, outfits, fades, teleports, and whose wallet is in use.
#pragma once
#include "util.h"
#include <cstdio>

// Every weapon worth remembering across a player model change.
static const char* const PLAYER_WEAPONS[] = {
    "WEAPON_KNIFE", "WEAPON_NIGHTSTICK", "WEAPON_HAMMER", "WEAPON_BAT", "WEAPON_GOLFCLUB", "WEAPON_CROWBAR",
    "WEAPON_BOTTLE", "WEAPON_DAGGER", "WEAPON_HATCHET", "WEAPON_KNUCKLE", "WEAPON_MACHETE", "WEAPON_FLASHLIGHT",
    "WEAPON_SWITCHBLADE", "WEAPON_POOLCUE", "WEAPON_WRENCH", "WEAPON_BATTLEAXE", "WEAPON_STONE_HATCHET",
    "WEAPON_PISTOL", "WEAPON_PISTOL_MK2", "WEAPON_COMBATPISTOL", "WEAPON_APPISTOL", "WEAPON_PISTOL50",
    "WEAPON_SNSPISTOL", "WEAPON_SNSPISTOL_MK2", "WEAPON_HEAVYPISTOL", "WEAPON_VINTAGEPISTOL",
    "WEAPON_MARKSMANPISTOL", "WEAPON_REVOLVER", "WEAPON_REVOLVER_MK2", "WEAPON_DOUBLEACTION",
    "WEAPON_CERAMICPISTOL", "WEAPON_NAVYREVOLVER", "WEAPON_GADGETPISTOL", "WEAPON_STUNGUN", "WEAPON_FLAREGUN",
    "WEAPON_RAYPISTOL", "WEAPON_MICROSMG", "WEAPON_SMG", "WEAPON_SMG_MK2", "WEAPON_ASSAULTSMG", "WEAPON_COMBATPDW",
    "WEAPON_MACHINEPISTOL", "WEAPON_MINISMG", "WEAPON_RAYCARBINE", "WEAPON_PUMPSHOTGUN", "WEAPON_PUMPSHOTGUN_MK2",
    "WEAPON_SAWNOFFSHOTGUN", "WEAPON_ASSAULTSHOTGUN", "WEAPON_BULLPUPSHOTGUN", "WEAPON_MUSKET",
    "WEAPON_HEAVYSHOTGUN", "WEAPON_DBSHOTGUN", "WEAPON_AUTOSHOTGUN", "WEAPON_COMBATSHOTGUN",
    "WEAPON_ASSAULTRIFLE", "WEAPON_ASSAULTRIFLE_MK2", "WEAPON_CARBINERIFLE", "WEAPON_CARBINERIFLE_MK2",
    "WEAPON_ADVANCEDRIFLE", "WEAPON_SPECIALCARBINE", "WEAPON_SPECIALCARBINE_MK2", "WEAPON_BULLPUPRIFLE",
    "WEAPON_BULLPUPRIFLE_MK2", "WEAPON_COMPACTRIFLE", "WEAPON_MILITARYRIFLE", "WEAPON_HEAVYRIFLE",
    "WEAPON_TACTICALRIFLE", "WEAPON_MG", "WEAPON_COMBATMG", "WEAPON_COMBATMG_MK2", "WEAPON_GUSENBERG",
    "WEAPON_SNIPERRIFLE", "WEAPON_HEAVYSNIPER", "WEAPON_HEAVYSNIPER_MK2", "WEAPON_MARKSMANRIFLE",
    "WEAPON_MARKSMANRIFLE_MK2", "WEAPON_PRECISIONRIFLE", "WEAPON_RPG", "WEAPON_GRENADELAUNCHER",
    "WEAPON_GRENADELAUNCHER_SMOKE", "WEAPON_MINIGUN", "WEAPON_FIREWORK", "WEAPON_RAILGUN", "WEAPON_HOMINGLAUNCHER",
    "WEAPON_COMPACTLAUNCHER", "WEAPON_RAYMINIGUN", "WEAPON_EMPLAUNCHER", "WEAPON_GRENADE", "WEAPON_BZGAS",
    "WEAPON_MOLOTOV", "WEAPON_STICKYBOMB", "WEAPON_PROXMINE", "WEAPON_SNOWBALL", "WEAPON_PIPEBOMB", "WEAPON_BALL",
    "WEAPON_SMOKEGRENADE", "WEAPON_FLARE", "WEAPON_PETROLCAN", "GADGET_PARACHUTE", "WEAPON_FIREEXTINGUISHER",
    "WEAPON_HAZARDCAN",
};

struct WeaponAmmo { Hash weapon; int ammo; };

inline std::vector<WeaponAmmo> collectWeapons(int ped)
{
    std::vector<WeaponAmmo> v;
    for (const char* name : PLAYER_WEAPONS)
    {
        Hash w = joaat(name);
        if (HAS_PED_GOT_WEAPON(ped, w, FALSE)) v.push_back({ w, GET_AMMO_IN_PED_WEAPON(ped, w) });
    }
    return v;
}

inline void giveWeapons(int ped, const std::vector<WeaponAmmo>& v)
{
    for (const WeaponAmmo& w : v) GIVE_WEAPON_TO_PED(ped, w.weapon, w.ammo, FALSE, FALSE);
}

// "hash:ammo,hash:ammo" for the .ini
inline std::string encodeWeapons(const std::vector<WeaponAmmo>& v)
{
    std::string s;
    for (const WeaponAmmo& w : v)
    {
        if (!s.empty()) s += ',';
        s += std::to_string(w.weapon) + ":" + std::to_string(w.ammo);
    }
    return s;
}

inline std::vector<WeaponAmmo> decodeWeapons(const std::string& s)
{
    std::vector<WeaponAmmo> v;
    size_t i = 0;
    while (i < s.size())
    {
        size_t end = s.find(',', i);
        if (end == std::string::npos) end = s.size();
        unsigned long long w = 0;
        int ammo = 0;
        if (std::sscanf(s.substr(i, end - i).c_str(), "%llu:%d", &w, &ammo) == 2 && w)
            v.push_back({ (Hash)w, ammo });
        i = end + 1;
    }
    return v;
}

// Clothes and props, so a story character gets his own outfit back after a model swap.
struct Outfit
{
    int draw[12] = {}, tex[12] = {}, pal[12] = {};
    int prop[8] = {}, propTex[8] = {};

    void capture(int ped)
    {
        for (int c = 0; c < 12; ++c)
        {
            draw[c] = GET_PED_DRAWABLE_VARIATION(ped, c);
            tex[c] = GET_PED_TEXTURE_VARIATION(ped, c);
            pal[c] = GET_PED_PALETTE_VARIATION(ped, c);
        }
        for (int p = 0; p < 8; ++p)
        {
            prop[p] = GET_PED_PROP_INDEX(ped, p, 0);
            propTex[p] = GET_PED_PROP_TEXTURE_INDEX(ped, p);
        }
    }

    void apply(int ped) const
    {
        for (int c = 0; c < 12; ++c) SET_PED_COMPONENT_VARIATION(ped, c, draw[c], tex[c], pal[c]);
        for (int p = 0; p < 8; ++p)
        {
            if (prop[p] < 0) CLEAR_PED_PROP(ped, p, 0);
            else SET_PED_PROP_INDEX(ped, p, prop[p], propTex[p], TRUE, 0);
        }
    }
};

inline void fadeOut(int ms)
{
    DO_SCREEN_FADE_OUT(ms);
    DWORD until = GetTickCount() + (DWORD)ms + 1500;
    while (!IS_SCREEN_FADED_OUT() && (int)(GetTickCount() - until) < 0) waitFrame();
}

// Moves the player (out of any vehicle) and waits for the ground to load.
inline void teleportPlayer(float x, float y, float z, float heading)
{
    int me = PLAYER_PED_ID();
    if (IS_PED_IN_ANY_VEHICLE(me, FALSE)) CLEAR_PED_TASKS_IMMEDIATELY(me);
    SET_ENTITY_COORDS_NO_OFFSET(me, x, y, z, FALSE, FALSE, FALSE);
    SET_ENTITY_HEADING(me, heading);
    DWORD until = GetTickCount() + 4000;
    while (!HAS_COLLISION_LOADED_AROUND_ENTITY(me) && (int)(GetTickCount() - until) < 0)
    {
        REQUEST_COLLISION_AT_COORD(x, y, z);
        waitFrame();
    }
}

inline float dist2d(Vec3 a, Vec3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }

inline std::string dollars(long long n)
{
    std::string digits = std::to_string(n < 0 ? -n : n), s;
    for (size_t i = 0; i < digits.size(); ++i)
    {
        if (i && (digits.size() - i) % 3 == 0) s += ',';
        s += digits[i];
    }
    return (n < 0 ? "-$" : "$") + s;
}

// ------------------------------------------------------------------ money
// Story characters keep their cash in the game's own stats (SP0/1/2_TOTAL_CASH), so the HUD and
// the shops agree. Your created character (My Character) has its own wallet.
namespace money
{
inline int lastStory = 0;              // 0 Michael, 1 Franklin, 2 Trevor: last story character seen
inline int* customWallet = nullptr;    // set by My Character while you play as your own character
inline std::string customName;
inline DWORD changedAt = 0;            // for HUD cash displays

inline int storyIndex(int ped)
{
    Hash m = GET_ENTITY_MODEL(ped);
    if (m == joaat("player_zero")) return 0;
    if (m == joaat("player_one")) return 1;
    if (m == joaat("player_two")) return 2;
    return -1;
}

// Whose money is being used: the story character, even while his body is swapped (Ogre Michael).
inline int currentStory()
{
    int i = storyIndex(PLAYER_PED_ID());
    if (i >= 0) lastStory = i;
    return lastStory;
}

inline Hash statFor(int story)
{
    static const char* const stats[] = { "SP0_TOTAL_CASH", "SP1_TOTAL_CASH", "SP2_TOTAL_CASH" };
    return joaat(stats[story]);
}

inline std::string owner()
{
    static const char* const names[] = { "Michael", "Franklin", "Trevor" };
    return customWallet ? customName : names[currentStory()];
}

inline int get()
{
    if (customWallet) return *customWallet;
    int v = 0;
    STAT_GET_INT(statFor(currentStory()), &v, -1);
    return v;
}

inline void add(int amount)
{
    long long v = (long long)get() + amount;
    if (v < 0) v = 0;
    if (v > 2000000000) v = 2000000000;
    if (customWallet) *customWallet = (int)v;
    else STAT_SET_INT(statFor(currentStory()), (int)v, TRUE);
    changedAt = GetTickCount();
}

// Takes the money if there's enough; otherwise says so and returns false.
inline bool spend(int amount, const std::string& what)
{
    if (amount <= 0) return true;
    if (get() < amount)
    {
        notify("~r~" + owner() + " can't afford " + what + "~s~ (" + dollars(amount) + ", has " + dollars(get()) + ").");
        return false;
    }
    add(-amount);
    return true;
}
}

// One help-text message at the top left this frame ("Press ~INPUT_CONTEXT~ to ...").
inline void helpText(const std::string& s)
{
    BEGIN_TEXT_COMMAND_DISPLAY_HELP("STRING");
    ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(s.substr(0, 99).c_str());
    END_TEXT_COMMAND_DISPLAY_HELP(0, FALSE, FALSE, -1);
}

// Named map blip. sprite/colour: GTA blip ids.
inline int addBlip(float x, float y, float z, int entity, int sprite, int colour, const std::string& name, bool shortRange)
{
    int b = entity ? ADD_BLIP_FOR_ENTITY(entity) : ADD_BLIP_FOR_COORD(x, y, z);
    SET_BLIP_SPRITE(b, sprite);
    SET_BLIP_COLOUR(b, colour);
    SET_BLIP_AS_SHORT_RANGE(b, shortRange);
    BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
    ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(name.substr(0, 60).c_str());
    END_TEXT_COMMAND_SET_BLIP_NAME(b);
    return b;
}

inline void removeBlip(int& blip)
{
    if (blip && DOES_BLIP_EXIST(blip)) REMOVE_BLIP(&blip);
    blip = 0;
}
