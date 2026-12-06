// Online Dealership - buy the online-only (DLC) vehicles in story mode with your character's money.
// Bought vehicles are yours for good: request any of them as your personal vehicle and it's
// delivered to the nearest road, with a blip, like online. Lives in the F6 garage.
#include "../common/module.h"
#include "../common/player.h"
#include "../common/vehicle_catalog.h"
#include <set>

struct WaterSpot { const char* name; Vec3 pos; };

class OnlineDealership : public Module
{
    struct Listing { Menu* menu; size_t item; int car; };

    bool pay = true, deliverInto = false, upgrades = false, showBlip = true;
    float priceMult = 1.0f;
    std::string ownedRaw, plate;
    std::set<std::string> owned;

    std::vector<Listing> listings;
    Menu* garageMenu = nullptr;
    int pv = 0, pvBlip = 0, pvCar = -1;
    int pendingBuy = -1;
    DWORD pendingUntil = 0;

    static const int CATALOG_SIZE = (int)(sizeof(CATALOG) / sizeof(CATALOG[0]));

    int price(int car) const
    {
        long long p = (long long)(CATALOG[car].price * priceMult);
        return (int)std::min<long long>(p, 2000000000);
    }

    bool isOwned(int car) const { return owned.count(CATALOG[car].model) > 0; }

    void saveOwned()
    {
        ownedRaw.clear();
        for (const std::string& m : owned) ownedRaw += (ownedRaw.empty() ? "" : ",") + m;
        WritePrivateProfileStringA(id(), "Owned", ownedRaw.c_str(), g_mod.ini.c_str());
    }

    void relabel()
    {
        for (const Listing& l : listings)
        {
            MenuItem& it = l.menu->items[l.item];
            const CatalogVehicle& c = CATALOG[l.car];
            if (isOwned(l.car))
            {
                it.label = std::string(c.name) + "  (owned)";
                it.help = "You own this. Select it to have it delivered.";
            }
            else
            {
                it.label = std::string(c.name) + "  " + (pay ? dollars(price(l.car)) : "free");
                it.help = pay ? "Select twice to buy it with " + money::owner() + "'s money." : "Select twice to add it to your garage.";
            }
        }
    }

    void rebuildGarage()
    {
        if (!garageMenu) return;
        garageMenu->items.clear();
        garageMenu->selected = garageMenu->scroll = 0;
        for (int i = 0; i < CATALOG_SIZE; ++i)
            if (isOwned(i)) garageMenu->action(CATALOG[i].name, [this, i] { deliver(i); }, "Deliver it as your personal vehicle.");
        if (garageMenu->items.empty())
            garageMenu->action("(nothing yet)", [] { notify("Buy something first: F6 > Online Dealership > Buy vehicles."); });
    }

    void choose(int car)
    {
        if (isOwned(car)) { deliver(car); return; }
        DWORD now = GetTickCount();
        if (pendingBuy != car || (int)(now - pendingUntil) > 0)
        {
            pendingBuy = car;
            pendingUntil = now + 4000;
            notify(std::string("Buy the ~y~") + CATALOG[car].name + "~s~ for ~g~" + (pay ? dollars(price(car)) : "free") +
                   "~s~? Select it again to confirm.");
            return;
        }
        pendingBuy = -1;
        if (pay && !money::spend(price(car), CATALOG[car].name)) return;
        owned.insert(CATALOG[car].model);
        saveOwned();
        relabel();
        rebuildGarage();
        PLAY_SOUND_FRONTEND(-1, "PROPERTY_PURCHASE", "HUD_AWARDS", TRUE);
        notify(std::string("~g~Purchased:~s~ ") + CATALOG[car].name + ". It's on its way.");
        deliver(car);
    }

    void returnVehicle()
    {
        removeBlip(pvBlip);
        int me = PLAYER_PED_ID();
        if (exists(pv) && IS_PED_IN_VEHICLE(me, pv, FALSE)) CLEAR_PED_TASKS_IMMEDIATELY(me);
        deleteEntity(pv);
        pvCar = -1;
    }

    void deliver(int car)
    {
        Hash model = joaat(CATALOG[car].model);
        if (!requestModel(model, 6000))
        {
            notify(std::string("~r~Can't load the ") + CATALOG[car].name + "~s~ (" + CATALOG[car].model +
                   "). Your game version may not have it.");
            return;
        }
        returnVehicle();

        int me = PLAYER_PED_ID();
        Vec3 p = toVec(GET_ENTITY_COORDS(me, TRUE));
        Vec3 f = toVec(GET_ENTITY_FORWARD_VECTOR(me));
        float heading = GET_ENTITY_HEADING(me);
        bool air = IS_THIS_MODEL_A_PLANE(model) || IS_THIS_MODEL_A_HELI(model);
        if (IS_THIS_MODEL_A_BOAT(model) || std::string(CATALOG_CLASSES[CATALOG[car].cls]) == "Boats & Submarines")
        {
            deliverByWater(car, model, p);
            return;
        }
        Vec3 at{ p.x + f.x * (air ? 14.0f : 5.0f), p.y + f.y * (air ? 14.0f : 5.0f), p.z + (air ? 1.0f : 0.0f) };

        Vector3 node{};
        float nodeHeading = 0;
        if (!deliverInto && !air &&
            GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(p.x + f.x * 15.0f, p.y + f.y * 15.0f, p.z, &node, &nodeHeading, 1, 3.0f, 0.0f))
        {
            Vec3 n = toVec(node);
            if (dist2d(n, p) < 90.0f && std::fabs(n.z - p.z) < 15.0f) { at = n; heading = nodeHeading; }
        }

        pv = CREATE_VEHICLE(model, at.x, at.y, at.z, heading, FALSE, TRUE, FALSE);
        SET_MODEL_AS_NO_LONGER_NEEDED(model);
        if (!exists(pv)) { pv = 0; notify("~r~The delivery failed.~s~ Try again somewhere more open."); return; }
        pvCar = car;
        SET_VEHICLE_ON_GROUND_PROPERLY(pv, 5.0f);
        SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(pv, TRUE);
        std::string text = trim(plate);
        if (!text.empty()) SET_VEHICLE_NUMBER_PLATE_TEXT(pv, upper(text).substr(0, 8).c_str());
        if (upgrades)
        {
            SET_VEHICLE_MOD_KIT(pv, 0);
            for (int type : { 11, 12, 13, 15, 16 })  // engine, brakes, transmission, suspension, armour
            {
                int count = GET_NUM_VEHICLE_MODS(pv, type);
                if (count > 0) SET_VEHICLE_MOD(pv, type, count - 1, FALSE);
            }
            TOGGLE_VEHICLE_MOD(pv, 18, TRUE);  // turbo
        }
        if (deliverInto || air) SET_PED_INTO_VEHICLE(me, pv, -1);
        notify(std::string("Your ~b~") + CATALOG[car].name + "~s~ has been delivered.");
    }

    // Boats and submarines go to the nearest stretch of open water.
    void deliverByWater(int car, Hash model, Vec3 from)
    {
        static const WaterSpot WATER[] = {
            { "off Del Perro beach", { -1950.0f, -1300.0f, 0.5f } }, { "off the Port of Los Santos", { 600.0f, -3600.0f, 0.5f } },
            { "on the Alamo Sea", { 1300.0f, 4050.0f, 31.0f } }, { "off Paleto Bay", { -350.0f, 6750.0f, 0.5f } },
            { "off Chumash", { -3350.0f, 700.0f, 0.5f } },
        };
        const WaterSpot* best = &WATER[0];
        for (const WaterSpot& w : WATER) if (dist2d(w.pos, from) < dist2d(best->pos, from)) best = &w;
        pv = CREATE_VEHICLE(model, best->pos.x, best->pos.y, best->pos.z, 0.0f, FALSE, TRUE, FALSE);
        SET_MODEL_AS_NO_LONGER_NEEDED(model);
        if (!exists(pv)) { pv = 0; notify("~r~The delivery failed."); return; }
        pvCar = car;
        SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(pv, TRUE);
        if (deliverInto) SET_PED_INTO_VEHICLE(PLAYER_PED_ID(), pv, -1);
        else SET_NEW_WAYPOINT(best->pos.x, best->pos.y);
        notify(std::string("Your ~b~") + CATALOG[car].name + "~s~ is waiting " + best->name + (deliverInto ? "." : ". Waypoint set."));
    }

    void sell()
    {
        if (!exists(pv) || pvCar < 0) { notify("Request the vehicle you want to sell first, then sell it here."); return; }
        int value = pay ? price(pvCar) / 2 : 0;
        std::string name = CATALOG[pvCar].name;
        owned.erase(CATALOG[pvCar].model);
        saveOwned();
        returnVehicle();
        if (value > 0) money::add(value);
        relabel();
        rebuildGarage();
        notify("Sold the ~y~" + name + "~s~" + (value > 0 ? " for ~g~" + dollars(value) : std::string()) + "~s~.");
    }

public:
    Category category() const override { return Category::Garage; }
    const char* id() const override { return "Dealership"; }
    const char* title() const override { return "Online Dealership"; }
    const char* description() const override { return "Buy the online-only vehicles; they're delivered like a personal vehicle."; }

    void load() override
    {
        bindBool(id(), "PayWithGameMoney", &pay, true);
        bindFloat(id(), "PriceMultiplier", &priceMult, 1.0f);
        bindBool(id(), "DeliverIntoIt", &deliverInto, false);
        bindBool(id(), "MaxPerformanceUpgrades", &upgrades, false);
        bindBool(id(), "Blip", &showBlip, true);
        bindString(id(), "Plate", &plate, "");
        bindString(id(), "Owned", &ownedRaw, "");
        if (priceMult < 0.05f) priceMult = 0.05f;
        for (const std::string& m : iniList(id(), "Owned", "")) owned.insert(trim(m));
    }

    void buildMenu(Menu& m) override
    {
        Menu& shop = m.submenu("Buy vehicles", std::to_string(CATALOG_SIZE) + " online-only vehicles, by class.");
        const int classes = (int)(sizeof(CATALOG_CLASSES) / sizeof(CATALOG_CLASSES[0]));
        std::vector<Menu*> byClass((size_t)classes, nullptr);
        for (int i = 0; i < CATALOG_SIZE; ++i)
        {
            if (!IS_MODEL_IN_CDIMAGE(joaat(CATALOG[i].model))) continue;  // not in this game version
            int c = CATALOG[i].cls;
            if (!byClass[(size_t)c]) byClass[(size_t)c] = &shop.submenu(CATALOG_CLASSES[c]);
            Menu* page = byClass[(size_t)c];
            page->action(CATALOG[i].name, [this, i] { choose(i); });
            listings.push_back({ page, page->items.size() - 1, i });
        }
        if (shop.items.empty())
            shop.action("(no online vehicles found)", [] {}, "This game version doesn't have the DLC vehicles.");
        relabel();

        garageMenu = &m.submenu("My vehicles", "Everything you've bought. Pick one to have it delivered.");
        rebuildGarage();
        m.action("Return my personal vehicle", [this] { returnVehicle(); }, "Sends it back to the garage (removes it).");
        m.action("Sell my personal vehicle", [this] { sell(); }, "Sells the vehicle you last had delivered, for half its price.");
        m.toggle("Pay with game money", &pay, [this] { relabel(); },
                 "On: costs the current character's cash. Off: everything is free.");
        m.number("Price multiplier", &priceMult, 0.1f, 5.0f, 0.1f, [this] { relabel(); }, "Prices are made up; scale them here.");
        m.toggle("Deliver straight into it", &deliverInto, {}, "Off: it's parked on the nearest road. Aircraft always put you in.");
        m.toggle("Max performance upgrades", &upgrades, {}, "Engine, brakes, transmission, suspension, armour and turbo.");
        m.toggle("Map blip", &showBlip, [this] { if (!showBlip) removeBlip(pvBlip); });
        m.text("Plate text", &plate, 8, {}, "Empty: the game's random plate.");
    }

    void tick() override
    {
        if (pendingBuy >= 0 && (int)(GetTickCount() - pendingUntil) > 0) pendingBuy = -1;
        if (!pv) return;
        if (!exists(pv)) { pv = 0; pvCar = -1; removeBlip(pvBlip); return; }
        if (IS_ENTITY_DEAD(pv, FALSE))
        {
            removeBlip(pvBlip);
            SET_ENTITY_AS_MISSION_ENTITY(pv, FALSE, TRUE);
            pv = 0;
            pvCar = -1;
            notify("Your personal vehicle was destroyed. ~g~It's insured:~s~ request it again from F6 > My vehicles.");
            return;
        }
        bool inside = IS_PED_IN_VEHICLE(PLAYER_PED_ID(), pv, FALSE);
        if ((inside || !showBlip) && pvBlip) removeBlip(pvBlip);
        else if (!inside && showBlip && !pvBlip)
        {
            // radar_helicopter, radar_player_plane, radar_player_boat, radar_gang_vehicle_bikers, radar_gang_vehicle (the online PV icon)
            Hash m = GET_ENTITY_MODEL(pv);
            int sprite = IS_THIS_MODEL_A_HELI(m) ? 64 : IS_THIS_MODEL_A_PLANE(m) ? 423 : IS_THIS_MODEL_A_BOAT(m) ? 427
                       : std::string(CATALOG_CLASSES[CATALOG[pvCar].cls]) == "Motorcycles" ? 226 : 225;
            pvBlip = addBlip(0, 0, 0, pv, sprite, 3, "Personal Vehicle", false);
        }
    }
};

REGISTER_MODULE(OnlineDealership)
