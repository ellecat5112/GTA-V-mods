// Online: Properties - buy homes, Dynasty 8 style, from a cot at the rescue mission to a
// presidential residence, plus a super yacht and an aircraft carrier. Owned homes get a map blip,
// let you rest at the door (sleep, heal, armour by tier), fast travel, and count as a "base" for
// heist drop-offs. The yacht and carrier are online map pieces: owning one loads it.
#include "../common/module.h"
#include "../common/jobs.h"

class Properties : public Module
{
    static const int CTRL_CONTEXT = 51;

    struct Home
    {
        const char* key;
        const char* name;
        const char* area;
        int tier;
        Vec3 door;
        int price;
        std::vector<const char*> ipls;  // online map pieces (yacht, carrier)

        bool owned = false;
        std::string pos;
        int blip = 0;
        float groundZ = 0;
        bool grounded = false;
        Menu* menu = nullptr;
        bool dirty = false;

        Home(const char* k, const char* n, const char* a, int t, Vec3 d, int p, std::vector<const char*> i = {})
            : key(k), name(n), area(a), tier(t), door(d), price(p), ipls(std::move(i)) {}
    };

    static const char* tierName(int t)
    {
        static const char* const names[] = { "Rock bottom", "Motels & trailers", "Apartments", "Houses", "Mansions", "Ultra-luxury" };
        return names[t];
    }

    std::vector<Home> homes = {
        { "Bench", "Park Bench", "Legion Square", 0, { 195.0f, -935.0f, 30.7f }, 1 },
        { "Shelter", "Cot at the Rescue Mission", "Strawberry", 0, { 165.0f, -1290.0f, 29.3f }, 250 },
        { "Box", "Cardboard Box Village", "Railyard, La Mesa", 0, { 500.0f, -600.0f, 24.7f }, 500 },
        { "MotorMotel", "Motor Motel Room", "Sandy Shores", 1, { 1142.0f, 2663.0f, 38.1f }, 9000 },
        { "PerreraMotel", "Perrera Beach Motel Room", "Del Perro", 1, { -1478.0f, -671.0f, 29.0f }, 12000 },
        { "PinkCage", "Pink Cage Motel Room", "Vinewood", 1, { 313.0f, -225.0f, 54.2f }, 15000 },
        { "Trailer", "Double-Wide Trailer", "Sandy Shores", 1, { 1915.0f, 3830.0f, 32.4f }, 25000 },
        { "AltaSt", "Alta Street Apartment", "Pillbox Hill", 2, { -260.0f, -969.0f, 31.2f }, 120000 },
        { "Integrity", "4 Integrity Way, Apt 28", "Pillbox Hill", 2, { -47.0f, -585.0f, 37.9f }, 250000 },
        { "Weazel", "Weazel Plaza, Apt 70", "Rockford Hills", 2, { -914.0f, -455.0f, 39.6f }, 320000 },
        { "Richards", "Richards Majestic, Apt 51", "Burton", 2, { -936.0f, -379.0f, 38.0f }, 380000 },
        { "Tinsel", "Tinsel Towers, Apt 42", "Rockford Hills", 2, { -614.0f, 37.0f, 43.6f }, 420000 },
        { "DelPerroHts", "Del Perro Heights, Apt 7", "Del Perro", 2, { -1447.0f, -538.0f, 34.7f }, 450000 },
        { "Eclipse", "Eclipse Towers Penthouse", "West Vinewood", 2, { -773.0f, 312.0f, 85.7f }, 1100000 },
        { "Milton", "2117 Milton Road", "Vinewood Hills", 3, { -559.0f, 664.0f, 145.5f }, 700000 },
        { "Hillcrest", "2862 Hillcrest Avenue", "Vinewood Hills", 3, { -686.0f, 596.0f, 143.6f }, 750000 },
        { "Whispymound", "3677 Whispymound Drive", "Vinewood Hills", 3, { 119.0f, 564.0f, 183.9f }, 800000 },
        { "NorthConker", "2044 North Conker Avenue", "Vinewood Hills", 3, { 346.0f, 440.0f, 147.7f }, 850000 },
        { "WildOats", "3655 Wild Oats Drive", "Vinewood Hills", 3, { -174.0f, 497.0f, 137.6f }, 1000000 },
        { "GalileoVilla", "Galileo Hilltop Villa", "Vinewood Hills", 4, { -420.0f, 1150.0f, 326.0f }, 12000000 },
        { "KortzEstate", "The Kortz Estate", "Pacific Bluffs", 4, { -2300.0f, 300.0f, 169.6f }, 15000000 },
        { "MazePenthouse", "Maze Bank Tower Sky Penthouse", "Pillbox Hill", 5, { -75.0f, -818.0f, 326.2f }, 25000000 },
        { "Presidential", "The Presidential Residence", "Richman (practically the White House)", 5, { -1475.0f, 167.0f, 55.0f }, 50000000 },
        { "Yacht", "Super Yacht", "off Del Perro beach", 5, { -2043.97f, -1031.58f, 11.98f }, 9000000,
          { "hei_yacht_heist", "hei_yacht_heist_Bar", "hei_yacht_heist_Bedrm", "hei_yacht_heist_Bridge",
            "hei_yacht_heist_DistantLights", "hei_yacht_heist_enginrm", "hei_yacht_heist_LODLights", "hei_yacht_heist_Lounge" } },
        { "Carrier", "Aircraft Carrier", "off the east coast", 5, { 3084.7f, -4770.7f, 15.3f }, 75000000,
          { "hei_carrier", "hei_carrier_DistantLights", "hei_Carrier_int1", "hei_Carrier_int2", "hei_Carrier_int3",
            "hei_Carrier_int4", "hei_Carrier_int5", "hei_Carrier_int6", "hei_carrier_LODLights" } },
    };

    bool on = true, pay = true, showForSale = false, loadOnlineMap = true;
    float priceMult = 1.0f;
    bool mapsLoaded = false, started = false;
    int pendingBuy = -1;
    DWORD pendingUntil = 0;

    int price(const Home& h) const { return (int)std::min(2000000000.0, (double)h.price * priceMult); }

    Vec3 door(Home& h)
    {
        Vec3 p = h.door;
        float x, y, z;
        if (!h.pos.empty() && std::sscanf(h.pos.c_str(), "%f,%f,%f", &x, &y, &z) == 3) p = Vec3{ x, y, z };
        if (h.grounded) p.z = h.groundZ;
        return p;
    }

    void save(Home& h)
    {
        WritePrivateProfileStringA(id(), (std::string(h.key) + "Owned").c_str(), h.owned ? "true" : "false", g_mod.ini.c_str());
        WritePrivateProfileStringA(id(), (std::string(h.key) + "Pos").c_str(), h.pos.c_str(), g_mod.ini.c_str());
    }

    void loadMapPieces(Home& h)
    {
        if (h.ipls.empty() || !h.owned) return;
        if (!mapsLoaded && loadOnlineMap)
        {
            ON_ENTER_MP();  // story mode only has the online map pieces once this is called
            mapsLoaded = true;
        }
        for (const char* ipl : h.ipls) REQUEST_IPL(ipl);
    }

    void refreshBlip(Home& h)
    {
        removeBlip(h.blip);
        auto& b = jobs::bases();
        b.erase(std::remove_if(b.begin(), b.end(), [&](const std::pair<std::string, Vec3>& x) { return x.first == h.name; }), b.end());
        if (!on || (!h.owned && !showForSale)) return;
        Vec3 d = door(h);
        int sprite = std::string(h.key) == "Yacht" ? 455 : std::string(h.key) == "Carrier" ? 423 : 40;
        h.blip = addBlip(d.x, d.y, d.z, 0, sprite, h.owned ? 2 : 0, h.owned ? std::string(h.name) : std::string(h.name) + " (for sale)", !h.owned);
        if (h.owned && h.ipls.empty()) b.push_back({ h.name, d });
    }

    void buy(int index)
    {
        Home& h = homes[(size_t)index];
        if (h.owned) return;
        DWORD now = GetTickCount();
        if (pendingBuy != index || (int)(now - pendingUntil) > 0)
        {
            pendingBuy = index;
            pendingUntil = now + 4000;
            notify(std::string("Buy ~y~") + h.name + "~s~ for ~g~" + (pay ? dollars(price(h)) : "free") + "~s~? Select again to confirm.");
            return;
        }
        pendingBuy = -1;
        if (pay && !money::spend(price(h), h.name)) return;
        h.owned = true;
        save(h);
        loadMapPieces(h);
        refreshBlip(h);
        h.dirty = true;
        PLAY_SOUND_FRONTEND(-1, "PROPERTY_PURCHASE", "HUD_AWARDS", TRUE);
        notify(std::string("~g~Welcome home!~s~ You own ") + h.name + ". Fast travel there from F7 > Online: Properties.");
    }

    void sell(Home& h)
    {
        if (!h.owned) return;
        int value = pay ? price(h) / 2 : 0;
        h.owned = false;
        save(h);
        refreshBlip(h);
        h.dirty = true;
        if (value) money::add(value);
        notify(std::string("Sold ") + h.name + (value ? " for ~g~" + dollars(value) : std::string()) + "~s~.");
    }

    void travel(Home& h)
    {
        if (!h.owned) return;
        if (GET_PLAYER_WANTED_LEVEL(PLAYER_ID()) > 0) { notify("Lose the cops first."); return; }
        if (GET_MISSION_FLAG()) { notify("Not during a story mission."); return; }
        if (!h.ipls.empty() && !IS_IPL_ACTIVE(h.ipls[0]))
        {
            loadMapPieces(h);
            if (!IS_IPL_ACTIVE(h.ipls[0])) { notify(std::string("~r~The ") + h.name + " didn't load in this game."); return; }
        }
        Vec3 d = door(h);
        fadeOut(500);
        teleportPlayer(d.x, d.y, d.z + 0.5f, GET_ENTITY_HEADING(PLAYER_PED_ID()));
        float gz = 0;
        if (h.ipls.empty() && GET_GROUND_Z_FOR_3D_COORD(d.x, d.y, d.z + 3.0f, &gz, FALSE, FALSE) && std::fabs(gz - d.z) < 8.0f)
            SET_ENTITY_COORDS_NO_OFFSET(PLAYER_PED_ID(), d.x, d.y, gz + 1.0f, FALSE, FALSE, FALSE);
        DO_SCREEN_FADE_IN(700);
    }

    void rest(Home& h)
    {
        int me = PLAYER_PED_ID();
        if (GET_PLAYER_WANTED_LEVEL(PLAYER_ID()) > 0) { notify("You can't rest with the cops after you."); return; }
        fadeOut(800);
        ADD_TO_CLOCK_TIME(h.tier == 0 ? 4 : 8, 0, 0);
        SET_ENTITY_HEALTH(me, GET_ENTITY_MAX_HEALTH(me), 0, 0);
        if (h.tier >= 2) SET_PED_ARMOUR(me, h.tier >= 4 ? 100 : 50);
        DWORD until = GetTickCount() + 1200;
        while ((int)(GetTickCount() - until) < 0) waitFrame();
        DO_SCREEN_FADE_IN(1000);
        static const char* const lines[] = {
            "You slept rough. It was cold. At least nobody stole your shoes.",
            "The motel bed creaked all night, but you're rested.",
            "You slept well in your apartment.",
            "You slept like a baby in your own house.",
            "Your staff turned down the bed. Fully healed and armoured.",
            "Silk sheets, a butler and a security detail. Fully healed and armoured.",
        };
        notify(lines[h.tier]);
    }

    void moveHere(Home& h)
    {
        Vec3 p = toVec(GET_ENTITY_COORDS(PLAYER_PED_ID(), TRUE));
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.1f,%.1f,%.1f", p.x, p.y, p.z - 1.0f);
        h.pos = buf;
        h.grounded = false;
        save(h);
        refreshBlip(h);
        h.dirty = true;
        notify(std::string(h.name) + ": door moved to where you're standing.");
    }

    void buildHomeMenu(Home& h)
    {
        h.dirty = false;
        if (!h.menu) return;
        Menu& m = *h.menu;
        m.items.clear();
        int index = (int)(&h - &homes[0]);
        if (!h.owned)
            m.action("Buy for " + (pay ? dollars(price(h)) : std::string("free")), [this, index] { buy(index); },
                     std::string(tierName(h.tier)) + ", " + h.area + ". Select twice to buy.");
        else
        {
            m.action("Fast travel there", [this, &h] { travel(h); });
            m.action("Sell (half price)", [this, &h] { sell(h); });
        }
        m.action("Set waypoint", [this, &h] { Vec3 d = door(h); SET_NEW_WAYPOINT(d.x, d.y); });
        if (h.ipls.empty())
        {
            m.action("Move the door to where I'm standing", [this, &h] { moveHere(h); }, "If the marker is somewhere awkward.");
            if (!h.pos.empty())
                m.action("Reset the door", [this, &h] { h.pos.clear(); h.grounded = false; save(h); refreshBlip(h); h.dirty = true; });
        }
        if (m.selected >= (int)m.items.size()) m.selected = 0;
    }

    void atTheDoor()
    {
        int me = PLAYER_PED_ID();
        Vec3 p = toVec(GET_ENTITY_COORDS(me, TRUE));
        bool onFoot = !IS_PED_IN_ANY_VEHICLE(me, FALSE);
        for (int i = 0; i < (int)homes.size(); ++i)
        {
            Home& h = homes[(size_t)i];
            if (!h.owned && (!showForSale || !h.ipls.empty())) continue;
            Vec3 d = door(h);
            float dist = dist2d(p, d);
            if (dist > 50.0f) continue;
            if (!h.grounded)
            {
                float gz = 0;
                if (GET_GROUND_Z_FOR_3D_COORD(d.x, d.y, d.z + 3.0f, &gz, FALSE, FALSE) && std::fabs(gz - d.z) < 6.0f)
                { h.groundZ = gz; h.grounded = true; d.z = gz; }
            }
            DRAW_MARKER(1, d.x, d.y, d.z - 0.05f, 0, 0, 0, 0, 0, 0, 1.2f, 1.2f, 0.5f, h.owned ? 90 : 240, 200, h.owned ? 255 : 60, 140,
                        FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
            if (dist > 1.5f || !onFoot || std::fabs(p.z - d.z) > 3.0f || g_menusOpen > 0) continue;
            if (h.owned)
            {
                helpText(std::string("~b~") + h.name + "~s~~n~Press ~INPUT_CONTEXT~ to rest.");
                if (IS_CONTROL_JUST_PRESSED(0, CTRL_CONTEXT)) rest(h);
            }
            else
            {
                helpText(std::string(h.name) + " for sale: ~g~" + (pay ? dollars(price(h)) : std::string("free")) + "~s~~n~Press ~INPUT_CONTEXT~ to buy.");
                if (IS_CONTROL_JUST_PRESSED(0, CTRL_CONTEXT)) buy(i);
            }
        }
    }

public:
    const char* id() const override { return "Properties"; }
    const char* title() const override { return "Online: Properties"; }
    const char* description() const override { return "Buy homes from a park bench to a presidential residence, a yacht and a carrier."; }

    void load() override
    {
        bindBool(id(), "Enabled", &on, true);
        bindBool(id(), "PayWithGameMoney", &pay, true);
        bindBool(id(), "ShowForSaleOnMap", &showForSale, false);
        bindFloat(id(), "PriceMultiplier", &priceMult, 1.0f);
        bindBool(id(), "LoadOnlineMapForYachtAndCarrier", &loadOnlineMap, true);
        if (priceMult < 0.01f) priceMult = 0.01f;
        for (Home& h : homes)
        {
            std::string k = h.key;
            bindBool(id(), (k + "Owned").c_str(), &h.owned, false);
            bindString(id(), (k + "Pos").c_str(), &h.pos, "");
        }
    }

    void buildMenu(Menu& m) override
    {
        m.toggle("Enabled", &on, [this] { for (Home& h : homes) refreshBlip(h); });
        Menu& mine = m.submenu("My properties", "Fast travel, waypoints and selling.");
        Menu& shop = m.submenu("Buy property", "Dynasty 8, but for everyone. Sorted from rock bottom to ultra-luxury.");
        std::vector<Menu*> tiers(6, nullptr);
        for (Home& h : homes)
        {
            if (!tiers[(size_t)h.tier]) tiers[(size_t)h.tier] = &shop.submenu(tierName(h.tier));
            h.menu = &tiers[(size_t)h.tier]->submenu(std::string(h.name) + "  " + dollars(price(h)), h.area);
            buildHomeMenu(h);
        }
        mine.action("Fast travel to my best home", [this] {
            Home* best = nullptr;
            for (Home& h : homes) if (h.owned && h.ipls.empty() && (!best || h.price > best->price)) best = &h;
            if (best) travel(*best); else notify("You don't own a home yet.");
        });
        mine.action("List what I own", [this] {
            std::string s;
            int n = 0;
            for (Home& h : homes) if (h.owned) { s += (n++ ? ", " : "") + std::string(h.name); }
            notify(n ? "You own: " + s : std::string("You don't own any property yet."));
        }, "Each property's own menu (under Buy property) has fast travel and selling.");
        m.toggle("Pay with game money", &pay, [this] { for (Home& h : homes) h.dirty = true; });
        m.number("Price multiplier", &priceMult, 0.1f, 5.0f, 0.1f, [this] { for (Home& h : homes) h.dirty = true; });
        m.toggle("Show homes for sale on the map", &showForSale, [this] { for (Home& h : homes) refreshBlip(h); });
        m.toggle("Load online map for yacht/carrier", &loadOnlineMap, {},
                 "Needed for the yacht and carrier to appear. It also adds other online map changes to story mode.");
        for (Home& h : homes) refreshBlip(h);
    }

    void tick() override
    {
        for (Home& h : homes) if (h.dirty) buildHomeMenu(h);
        if (!on) return;
        if (!started)
        {
            started = true;
            for (Home& h : homes) loadMapPieces(h);
        }
        if (pendingBuy >= 0 && (int)(GetTickCount() - pendingUntil) > 0) pendingBuy = -1;
        atTheDoor();
    }
};

REGISTER_MODULE(Properties)
