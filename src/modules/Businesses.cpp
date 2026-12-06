// Online: Businesses - buy online-style businesses in story mode. Each one fills its safe with
// income while you play; walk up to it and press the context button (E) to collect, or collect
// remotely from F7 for a manager's cut. Upgrades raise the income and the safe's size.
#include "../common/module.h"
#include "../common/player.h"

class Businesses : public Module
{
    static const int CTRL_CONTEXT = 51;  // E / D-pad right

    struct Business
    {
        const char* key;      // .ini key prefix
        const char* name;
        const char* area;
        Vec3 home;            // default entrance
        int price, perMinute, safeMax;

        // state (bound to the .ini)
        int level = -1;       // -1 not owned, 0 owned, 1-2 upgrades
        int safe = 0;
        std::string pos;      // "x,y,z" when moved by the player
        float carry = 0;
        float groundZ = 0;
        bool grounded = false;
        int blip = 0;
        Menu* menu = nullptr;
        bool dirty = false;   // menu needs rebuilding (done in tick, never while one of its items runs)

        Business(const char* k, const char* n, const char* a, Vec3 h, int p, int income, int safeSize)
            : key(k), name(n), area(a), home(h), price(p), perMinute(income), safeMax(safeSize) {}
    };

    std::vector<Business> list = {
        { "Nightclub",   "Nightclub",              "Del Perro",           { -1388.6f, -586.4f, 30.2f },  1500000, 3000, 250000 },
        { "Bar",         "Rock Bar",               "West Vinewood",       { -564.6f, 276.0f, 83.1f },     650000, 1200, 120000 },
        { "CarWash",     "Car Wash",               "Strawberry",          { 25.0f, -1391.5f, 29.3f },     400000,  800,  80000 },
        { "Dispensary",  "Weed Dispensary",        "Vespucci Beach",      { -1172.0f, -1572.0f, 4.7f },   550000, 1100, 110000 },
        { "AutoShop",    "Auto Shop",              "La Mesa",             { 731.0f, -1088.0f, 22.2f },    900000, 1800, 160000 },
        { "Arcade",      "Arcade",                 "Del Perro Pier",      { -1650.0f, -1000.0f, 13.0f },  800000, 1500, 140000 },
        { "Office",      "Executive Office",       "Pillbox Hill",        { -68.0f, -801.0f, 44.2f },    2000000, 4000, 300000 },
        { "Hangar",      "Hangar",                 "LSIA",                { -1266.0f, -3380.0f, 13.9f }, 1300000, 2600, 220000 },
        { "MethLab",     "Meth Lab",               "Sandy Shores",        { 1391.0f, 3608.0f, 34.9f },   1100000, 2400, 200000 },
        { "Cocaine",     "Cocaine Lockup",         "Elysian Island",      { 482.0f, -3110.0f, 6.1f },    1700000, 3500, 280000 },
        { "Counterfeit", "Counterfeit Cash",       "Paleto Bay",          { -110.0f, 6462.0f, 31.6f },    850000, 1600, 150000 },
        { "Bunker",      "Bunker",                 "Grand Senora Desert", { 2490.0f, 3165.0f, 49.0f },   2300000, 4500, 350000 },
    };

    bool on = true, pay = true, showForSale = true;
    float incomeMult = 1.0f;
    int remoteFee = 10;
    DWORD lastTick = 0, lastSave = 0;
    int pendingBuy = -1;
    DWORD pendingUntil = 0;

    static const char* levelName(int level)
    {
        static const char* const names[] = { "Basic", "Upgraded", "Fully upgraded" };
        return level >= 0 && level <= 2 ? names[level] : "For sale";
    }

    int income(const Business& b) const { return (int)(b.perMinute * (1.0f + 0.5f * b.level) * incomeMult); }
    int capacity(const Business& b) const { return (int)(b.safeMax * (1.0f + 0.5f * b.level) * std::max(1.0f, incomeMult)); }
    int upgradeCost(const Business& b) const { return b.price / 2; }

    Vec3 entrance(Business& b)
    {
        Vec3 p = b.home;
        float x, y, z;
        if (!b.pos.empty() && std::sscanf(b.pos.c_str(), "%f,%f,%f", &x, &y, &z) == 3) p = Vec3{ x, y, z };
        if (b.grounded) p.z = b.groundZ;
        return p;
    }

    void saveOne(Business& b)
    {
        auto put = [&](const char* k, const std::string& v) {
            WritePrivateProfileStringA(id(), (std::string(b.key) + k).c_str(), v.c_str(), g_mod.ini.c_str());
        };
        put("Level", std::to_string(b.level));
        put("Safe", std::to_string(b.safe));
        put("Pos", b.pos);
    }

    void refreshBlip(Business& b)
    {
        removeBlip(b.blip);
        if (!on) return;
        bool mine = b.level >= 0;
        if (!mine && !showForSale) return;
        Vec3 p = entrance(b);
        b.blip = addBlip(p.x, p.y, p.z, 0, mine ? 374 : 375,  // radar_business / radar_business_for_sale
                         mine ? 2 : 0,
                         mine ? std::string(b.name) : std::string(b.name) + " (for sale)", !mine);
    }

    void refreshAll()
    {
        for (Business& b : list) { refreshBlip(b); rebuildMenu(b); }
    }

    void collect(Business& b, bool remote)
    {
        if (b.level < 0) return;
        if (b.safe <= 0) { notify(std::string(b.name) + ": the safe is empty."); return; }
        int amount = b.safe;
        if (remote) amount -= amount * remoteFee / 100;
        b.safe = 0;
        money::add(amount);
        saveOne(b);
        PLAY_SOUND_FRONTEND(-1, "LOCAL_PLYR_CASH_COUNTER_COMPLETE", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS", TRUE);
        notify(std::string("~g~+") + dollars(amount) + "~s~ from your " + b.name + (remote ? " (manager took " + std::to_string(remoteFee) + "%)" : "") +
               " to " + money::owner() + ".");
        rebuildMenu(b);
    }

    void buy(int index)
    {
        Business& b = list[(size_t)index];
        if (b.level >= 0) return;
        DWORD now = GetTickCount();
        if (pendingBuy != index || (int)(now - pendingUntil) > 0)
        {
            pendingBuy = index;
            pendingUntil = now + 4000;
            notify(std::string("Buy the ~y~") + b.name + "~s~ in " + b.area + " for ~g~" + (pay ? dollars(b.price) : "free") +
                   "~s~? Select it again to confirm.");
            return;
        }
        pendingBuy = -1;
        if (pay && !money::spend(b.price, std::string("the ") + b.name)) return;
        b.level = 0;
        b.safe = 0;
        b.carry = 0;
        saveOne(b);
        PLAY_SOUND_FRONTEND(-1, "PROPERTY_PURCHASE", "HUD_AWARDS", TRUE);
        notify(std::string("~g~You own the ") + b.name + "!~s~ Income: " + dollars(income(b)) + " a minute into the safe.");
        refreshBlip(b);
        rebuildMenu(b);
    }

    void upgrade(Business& b)
    {
        if (b.level < 0 || b.level >= 2) return;
        if (pay && !money::spend(upgradeCost(b), std::string("the ") + b.name + " upgrade")) return;
        ++b.level;
        saveOne(b);
        notify(std::string(b.name) + " is now ~y~" + levelName(b.level) + "~s~: " + dollars(income(b)) + "/min.");
        rebuildMenu(b);
    }

    void sell(Business& b)
    {
        if (b.level < 0) return;
        collect(b, false);
        int value = pay ? (b.price + upgradeCost(b) * b.level) / 2 : 0;
        b.level = -1;
        b.safe = 0;
        saveOne(b);
        if (value) money::add(value);
        notify(std::string("Sold the ") + b.name + (value ? " for ~g~" + dollars(value) : std::string()) + "~s~.");
        refreshBlip(b);
        rebuildMenu(b);
    }

    void moveHere(Business& b)
    {
        Vec3 p = toVec(GET_ENTITY_COORDS(PLAYER_PED_ID(), TRUE));
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.1f,%.1f,%.1f", p.x, p.y, p.z - 1.0f);
        b.pos = buf;
        b.grounded = false;
        saveOne(b);
        refreshBlip(b);
        notify(std::string(b.name) + ": entrance moved to where you're standing.");
    }

    void rebuildMenu(Business& b) { b.dirty = true; }

    void buildBusinessMenu(Business& b)
    {
        b.dirty = false;
        if (!b.menu) return;
        Menu& m = *b.menu;
        m.items.clear();
        int index = (int)(&b - &list[0]);
        if (b.level < 0)
        {
            m.action("Buy for " + (pay ? dollars(b.price) : std::string("free")), [this, index] { buy(index); },
                     "Earns " + dollars(income(b)) + " a minute into its safe (holds " + dollars(capacity(b)) + "). Select twice.");
        }
        else
        {
            m.action("Safe: " + dollars(b.safe) + " / " + dollars(capacity(b)), [this, &b] { rebuildMenu(b); },
                     std::string(levelName(b.level)) + ", earning " + dollars(income(b)) + " a minute. Select to refresh.");
            m.action("Collect remotely", [this, &b] { collect(b, true); },
                     "Your manager brings it over and keeps " + std::to_string(remoteFee) + "%. Collect in person for all of it.");
            if (b.level < 2)
                m.action("Upgrade (" + (pay ? dollars(upgradeCost(b)) : std::string("free")) + ")", [this, &b] { upgrade(b); },
                         "+50% income and a bigger safe.");
            m.action("Sell (half price)", [this, &b] { sell(b); });
        }
        m.action("Set waypoint", [this, &b] { Vec3 p = entrance(b); SET_NEW_WAYPOINT(p.x, p.y); notify(std::string(b.name) + ": waypoint set."); });
        m.action("Move entrance to where I'm standing", [this, &b] { moveHere(b); }, "If the marker is somewhere awkward.");
        if (!b.pos.empty())
            m.action("Reset entrance", [this, &b] { b.pos.clear(); b.grounded = false; saveOne(b); refreshBlip(b); rebuildMenu(b); });
        if (m.selected >= (int)m.items.size()) m.selected = 0;
    }

    // Income accrues in real time while the game is running and not paused.
    void accrue()
    {
        DWORD now = GetTickCount();
        DWORD dt = lastTick ? now - lastTick : 0;
        lastTick = now;
        if (dt > 2000 || IS_PAUSE_MENU_ACTIVE()) return;
        for (Business& b : list)
        {
            if (b.level < 0 || b.safe >= capacity(b)) continue;
            b.carry += income(b) * dt / 60000.0f;
            if (b.carry >= 1.0f)
            {
                int whole = (int)b.carry;
                b.carry -= whole;
                b.safe = std::min(capacity(b), b.safe + whole);
            }
        }
        if ((int)(now - lastSave) > 30000)
        {
            lastSave = now;
            for (Business& b : list) if (b.level >= 0) saveOne(b);
        }
    }

    void atTheDoor()
    {
        int me = PLAYER_PED_ID();
        Vec3 p = toVec(GET_ENTITY_COORDS(me, TRUE));
        bool onFoot = !IS_PED_IN_ANY_VEHICLE(me, FALSE);
        for (int i = 0; i < (int)list.size(); ++i)
        {
            Business& b = list[(size_t)i];
            if (b.level < 0 && !showForSale) continue;
            Vec3 e = entrance(b);
            float d = dist2d(p, e);
            if (d > 60.0f) continue;
            if (!b.grounded)
            {
                float gz = 0;
                if (GET_GROUND_Z_FOR_3D_COORD(e.x, e.y, e.z + 3.0f, &gz, FALSE, FALSE) && std::fabs(gz - e.z) < 6.0f)
                {
                    b.groundZ = gz;
                    b.grounded = true;
                    e.z = gz;
                }
            }
            bool mine = b.level >= 0;
            DRAW_MARKER(1, e.x, e.y, e.z - 0.05f, 0, 0, 0, 0, 0, 0, 1.4f, 1.4f, 0.6f,
                        mine ? 90 : 240, mine ? 200 : 200, mine ? 90 : 60, 140, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
            if (d > 1.6f || !onFoot || std::fabs(p.z - e.z) > 3.0f || g_menusOpen > 0) continue;
            if (mine)
            {
                helpText("~b~" + std::string(b.name) + "~s~  Safe: ~g~" + dollars(b.safe) + "~s~~n~Press ~INPUT_CONTEXT~ to collect.");
                if (IS_CONTROL_JUST_PRESSED(0, CTRL_CONTEXT)) collect(b, false);
            }
            else
            {
                helpText(std::string(b.name) + " for sale: ~g~" + (pay ? dollars(b.price) : std::string("free")) +
                         "~s~~n~Press ~INPUT_CONTEXT~ to buy.");
                if (IS_CONTROL_JUST_PRESSED(0, CTRL_CONTEXT)) buy(i);
            }
        }
    }

public:
    const char* id() const override { return "Businesses"; }
    const char* title() const override { return "Online: Businesses"; }
    const char* description() const override { return "Buy online-style businesses; they fill a safe with cash while you play."; }

    void load() override
    {
        bindBool(id(), "Enabled", &on, true);
        bindBool(id(), "PayWithGameMoney", &pay, true);
        bindBool(id(), "ShowForSaleOnMap", &showForSale, true);
        bindFloat(id(), "IncomeMultiplier", &incomeMult, 1.0f);
        bindInt(id(), "RemoteCollectFeePercent", &remoteFee, 10);
        if (incomeMult < 0) incomeMult = 0;
        remoteFee = std::max(0, std::min(100, remoteFee));
        for (Business& b : list)
        {
            std::string k = b.key;
            bindInt(id(), (k + "Level").c_str(), &b.level, -1);
            bindInt(id(), (k + "Safe").c_str(), &b.safe, 0);
            bindString(id(), (k + "Pos").c_str(), &b.pos, "");
            if (b.level > 2) b.level = 2;
        }
    }

    void buildMenu(Menu& m) override
    {
        m.toggle("Enabled", &on, [this] { refreshAll(); });
        Menu& owned = m.submenu("Businesses", "Buy, upgrade, collect and find each business.");
        for (Business& b : list)
        {
            b.menu = &owned.submenu(std::string(b.name) + " (" + b.area + ")");
            buildBusinessMenu(b);
        }
        m.action("Collect every safe remotely", [this] {
            int n = 0;
            for (Business& b : list) if (b.level >= 0 && b.safe > 0) { collect(b, true); ++n; }
            if (!n) notify("Nothing to collect.");
        }, "Managers keep their cut.");
        m.toggle("Pay with game money", &pay, [this] { for (Business& b : list) rebuildMenu(b); },
                 "On: costs the current character's cash. Off: businesses are free.");
        m.number("Income multiplier", &incomeMult, 0.0f, 10.0f, 0.25f, [this] { for (Business& b : list) rebuildMenu(b); });
        m.number("Remote collection fee %", &remoteFee, 0, 100, 5, [this] { for (Business& b : list) rebuildMenu(b); });
        m.toggle("Show businesses for sale on the map", &showForSale, [this] { refreshAll(); });
        refreshAll();
    }

    void tick() override
    {
        for (Business& b : list) if (b.dirty) buildBusinessMenu(b);
        if (!on) return;
        accrue();
        if (pendingBuy >= 0 && (int)(GetTickCount() - pendingUntil) > 0) pendingBuy = -1;
        atTheDoor();
    }
};

REGISTER_MODULE(Businesses)
