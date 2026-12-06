// Online: Criminal Enterprises - run a business empire, online style.
//
// Simeon's Dealership: buy Premium Deluxe Motorsport off Simeon. Steal high-end cars to stock the
// showroom; stocked cars sell on their own over time (cash goes into the dealership safe) or you
// can deliver one to a premium client for a bigger cut.
//
// The Cartel: buy a hacienda and run product. Buy or steal supplies, the lab turns them into
// product over time, then drive a loaded van to a buyer and get paid at the drop-off.
#include "../common/module.h"
#include "../common/jobs.h"

class Enterprises : public Module
{
    static const int CTRL_CONTEXT = 51;

    struct HQ
    {
        const char* key;
        const char* name;
        Vec3 door;
        int price, sprite;
        bool owned = false;
        int blip = 0;
        float groundZ = 0;
        bool grounded = false;
    };

    HQ dealer{ "Dealership", "Simeon's Dealership (Premium Deluxe Motorsport)", { -56.0f, -1096.0f, 26.4f }, 2500000, 293 };
    HQ cartel{ "Cartel", "The Cartel Hacienda", { 1395.0f, 1141.0f, 114.3f }, 3000000, 497 };

    bool on = true, pay = true, showForSale = true;
    float mult = 1.0f;
    int remoteFee = 10;

    // Dealership
    int stock = 0, safe = 0, saleMinutes = 4, carValue = 70000;
    float saleClock = 0;
    // Cartel
    int supplies = 0, product = 0, unitValue = 2500, labLevel = 0;
    float labClock = 0;
    int carrying = 0;  // product loaded on a sell run

    DWORD lastTick = 0, lastSave = 0;
    int pendingBuy = -1;
    DWORD pendingUntil = 0;
    Menu* dealerMenu = nullptr;
    Menu* cartelMenu = nullptr;
    bool dirty = true;

    static constexpr int MAX_STOCK = 10, MAX_SUPPLIES = 100, MAX_PRODUCT = 100;

    const std::vector<std::string>& highEnd() const
    {
        static const std::vector<std::string> v = { "zentorno", "t20", "osiris", "entityxf", "turismor", "reaper", "tempesta",
                                                    "xa21", "adder", "cheetah", "infernus", "vacca", "banshee2", "italigtb" };
        return v;
    }

    const std::vector<jobs::Place>& carSpots() const
    {
        static const std::vector<jobs::Place> v = {
            { "a car in Rockford Hills", { -800.0f, -180.0f, 37.3f } }, { "a car in Vinewood Hills", { -686.0f, 596.0f, 143.0f } },
            { "a car in Del Perro", { -1450.0f, -550.0f, 34.7f } }, { "a car in Mirror Park", { 1150.0f, -650.0f, 57.0f } },
            { "a car in Richman", { -1475.0f, 167.0f, 55.0f } }, { "a car at the Kortz Center", { -2300.0f, 300.0f, 169.6f } },
        };
        return v;
    }

    const std::vector<jobs::Place>& clients() const
    {
        static const std::vector<jobs::Place> v = {
            { "the client in Vinewood Hills", { 119.0f, 564.0f, 183.0f } }, { "the client in Chumash", { -3150.0f, 1100.0f, 20.8f } },
            { "the client in Sandy Shores", { 1960.0f, 3740.0f, 32.3f } }, { "the client in Paleto Bay", { -130.0f, 6300.0f, 31.4f } },
            { "the client at the Kortz Center", { -2300.0f, 300.0f, 169.6f } }, { "the client in Mirror Park", { 1150.0f, -650.0f, 57.0f } },
        };
        return v;
    }

    const std::vector<jobs::Place>& buyers() const
    {
        static const std::vector<jobs::Place> v = {
            { "the buyers in Sandy Shores", { 1960.0f, 3740.0f, 32.3f } }, { "the buyers in Paleto Bay", { -130.0f, 6300.0f, 31.4f } },
            { "the buyers at the docks", { 1000.0f, -3100.0f, 5.9f } }, { "the buyers in Chamberlain Hills", { -150.0f, -1600.0f, 34.0f } },
            { "the buyers at LSIA", { -1037.0f, -2737.0f, 20.2f } }, { "the buyers in Grapeseed", { 1690.0f, 4820.0f, 42.0f } },
        };
        return v;
    }

    const std::vector<jobs::Place>& supplyTrucks() const
    {
        static const std::vector<jobs::Place> v = {
            { "the supply truck in La Mesa", { 900.0f, -1100.0f, 25.0f } }, { "the supply truck in Cypress Flats", { 900.0f, -2200.0f, 30.0f } },
            { "the supply truck in Harmony", { 600.0f, 2700.0f, 41.9f } }, { "the supply truck in Grapeseed", { 1690.0f, 4820.0f, 42.0f } },
        };
        return v;
    }

    template <class T> static const T& pick(const std::vector<T>& v) { return v[(size_t)std::rand() % v.size()]; }

    void save()
    {
        auto put = [this](const char* k, int v) { WritePrivateProfileStringA(id(), k, std::to_string(v).c_str(), g_mod.ini.c_str()); };
        WritePrivateProfileStringA(id(), "DealershipOwned", dealer.owned ? "true" : "false", g_mod.ini.c_str());
        WritePrivateProfileStringA(id(), "CartelOwned", cartel.owned ? "true" : "false", g_mod.ini.c_str());
        put("Stock", stock);
        put("Safe", safe);
        put("Supplies", supplies);
        put("Product", product);
        put("LabLevel", labLevel);
    }

    Vec3 door(HQ& h)
    {
        Vec3 p = h.door;
        if (h.grounded) p.z = h.groundZ;
        return p;
    }

    void refreshBlip(HQ& h)
    {
        removeBlip(h.blip);
        jobs::bases().erase(std::remove_if(jobs::bases().begin(), jobs::bases().end(),
                                           [&](const std::pair<std::string, Vec3>& b) { return b.first == h.name; }),
                            jobs::bases().end());
        if (!on || (!h.owned && !showForSale)) return;
        h.blip = addBlip(h.door.x, h.door.y, h.door.z, 0, h.sprite, h.owned ? 2 : 0,
                         h.owned ? std::string(h.name) : std::string(h.name) + " (for sale)", !h.owned);
        if (h.owned) jobs::bases().push_back({ h.name, h.door });
    }

    bool buy(HQ& h, int index)
    {
        if (h.owned) return true;
        DWORD now = GetTickCount();
        if (pendingBuy != index || (int)(now - pendingUntil) > 0)
        {
            pendingBuy = index;
            pendingUntil = now + 4000;
            notify(std::string("Buy ~y~") + h.name + "~s~ for ~g~" + (pay ? dollars(h.price) : "free") + "~s~? Select again to confirm.");
            return false;
        }
        pendingBuy = -1;
        if (pay && !money::spend(h.price, h.name)) return false;
        h.owned = true;
        save();
        refreshBlip(h);
        dirty = true;
        PLAY_SOUND_FRONTEND(-1, "PROPERTY_PURCHASE", "HUD_AWARDS", TRUE);
        notify(std::string("~g~You own ") + h.name + "!~s~ Run it from F7 > Online: Criminal Enterprises.");
        return true;
    }

    // ------------------------------------------------------------ dealership

    void sourceCar()
    {
        if (!dealer.owned) { notify("Buy the dealership first."); return; }
        if (stock >= MAX_STOCK) { notify("The showroom is full. Sell some cars first."); return; }
        jobs::Spec s;
        s.name = "Vehicle Source";
        s.kind = jobs::Kind::StealVehicle;
        s.models = highEnd();
        s.target = pick(carSpots());
        s.drop = { "Simeon's Dealership", dealer.door };
        s.guards = 2;
        s.guardModel = "g_m_y_mexgoon_01";
        s.wanted = 1;
        s.payout = 1;
        s.onSuccess = [this](int) {
            ++stock;
            save();
            dirty = true;
            notify("~g~New car in the showroom.~s~ Stock: " + std::to_string(stock) + "/" + std::to_string(MAX_STOCK) + ".");
        };
        jobs::runner().start(s);
    }

    void premiumSale()
    {
        if (!dealer.owned) { notify("Buy the dealership first."); return; }
        if (stock <= 0) { notify("No cars in stock. Source some first."); return; }
        jobs::Spec s;
        s.name = "Premium Delivery";
        s.kind = jobs::Kind::DriveVehicle;
        s.models = highEnd();
        s.target = { "the showroom car", dealer.door };
        s.drop = pick(clients());
        s.loseCops = true;
        s.payout = (int)(carValue * 2 * mult);
        s.scaleByDamage = true;
        --stock;
        save();
        dirty = true;
        s.onSuccess = [this](int amount) {
            money::add(amount);
            notify("~g~The client is happy.~s~ " + money::owner() + " gets ~g~" + dollars(amount) + "~s~.");
        };
        s.onFail = [this] { notify("The car is lost. Stock: " + std::to_string(stock) + "."); dirty = true; };
        if (!jobs::runner().start(s)) { ++stock; save(); }
    }

    void collect(bool remote)
    {
        if (safe <= 0) { notify("The dealership safe is empty."); return; }
        int amount = remote ? safe - safe * remoteFee / 100 : safe;
        safe = 0;
        money::add(amount);
        save();
        dirty = true;
        notify("~g~+" + dollars(amount) + "~s~ from the dealership" + (remote ? " (Simeon kept his cut)" : "") + ".");
    }

    // ------------------------------------------------------------ cartel

    void buySupplies()
    {
        if (!cartel.owned) { notify("Buy the hacienda first."); return; }
        if (supplies >= MAX_SUPPLIES) { notify("Supplies are full."); return; }
        int cost = (int)(75000 * mult);
        if (pay && !money::spend(cost, "supplies")) return;
        supplies = std::min(MAX_SUPPLIES, supplies + 50);
        save();
        dirty = true;
        notify("Supplies delivered: ~y~" + std::to_string(supplies) + "%~s~.");
    }

    void stealSupplies()
    {
        if (!cartel.owned) { notify("Buy the hacienda first."); return; }
        jobs::Spec s;
        s.name = "Supply Run";
        s.kind = jobs::Kind::StealVehicle;
        s.models = { "mule", "pounder", "benson" };
        s.target = pick(supplyTrucks());
        s.drop = { "the hacienda", cartel.door };
        s.guards = 3;
        s.guardModel = "g_m_y_salvagoon_01";
        s.guardWeapon = "WEAPON_MICROSMG";
        s.wanted = 2;
        s.payout = 1;
        s.onSuccess = [this](int) {
            supplies = std::min(MAX_SUPPLIES, supplies + 50);
            save();
            dirty = true;
            notify("~g~Supplies stolen.~s~ The lab is at " + std::to_string(supplies) + "% supplies.");
        };
        jobs::runner().start(s);
    }

    void sellProduct()
    {
        if (!cartel.owned) { notify("Buy the hacienda first."); return; }
        if (product < 10) { notify("Not enough product to sell yet (" + std::to_string(product) + " units)."); return; }
        jobs::Spec s;
        s.name = "Sell Run";
        s.kind = jobs::Kind::DriveVehicle;
        s.models = { "burrito3", "speedo", "youga" };
        s.target = { "the loaded van", cartel.door };
        s.drop = pick(buyers());
        s.wanted = std::rand() % 3 == 0 ? 2 : 0;  // sometimes the cops are tipped off
        carrying = product;
        s.payout = (int)(carrying * unitValue * mult);
        s.scaleByDamage = true;
        product = 0;
        save();
        dirty = true;
        s.onSuccess = [this](int amount) {
            carrying = 0;
            money::add(amount);
            notify("~g~Product sold!~s~ " + money::owner() + " gets ~g~" + dollars(amount) + "~s~.");
        };
        s.onFail = [this] {
            product = std::min(MAX_PRODUCT, product + carrying / 2);  // half of it makes it back
            carrying = 0;
            save();
            dirty = true;
            notify("Half the product made it back to the hacienda.");
        };
        if (!jobs::runner().start(s)) { product = carrying; carrying = 0; save(); }
    }

    void dealersSell()
    {
        if (!cartel.owned || product <= 0) { notify("No product to sell."); return; }
        int amount = (int)(product * unitValue * mult / 2);
        product = 0;
        money::add(amount);
        save();
        dirty = true;
        notify("Street dealers moved it for half price: ~g~" + dollars(amount) + "~s~.");
    }

    void upgradeLab()
    {
        if (!cartel.owned || labLevel >= 2) return;
        int cost = (int)(1100000 * mult);
        if (pay && !money::spend(cost, "the lab upgrade")) return;
        ++labLevel;
        save();
        dirty = true;
        notify("Lab upgraded: production is now x" + std::to_string(labLevel + 1) + ".");
    }

    // ------------------------------------------------------------ menus

    void rebuild()
    {
        dirty = false;
        if (dealerMenu)
        {
            Menu& m = *dealerMenu;
            m.items.clear();
            if (!dealer.owned)
                m.action("Buy from Simeon: " + (pay ? dollars(dealer.price) : std::string("free")), [this] { buy(dealer, 0); },
                         "Select twice. Then steal cars to stock the showroom; they sell while you play.");
            else
            {
                m.action("Stock: " + std::to_string(stock) + "/" + std::to_string(MAX_STOCK) + "   Safe: " + dollars(safe),
                         [this] { dirty = true; }, "A car sells every " + std::to_string(saleMinutes) + " min for " + dollars((int)(carValue * mult)) + ". Select to refresh.");
                m.action("Source a car (steal one)", [this] { sourceCar(); }, "Steal a high-end car and bring it to the showroom.");
                m.action("Premium delivery (sell one)", [this] { premiumSale(); }, "Drive a stocked car to a client for double the price.");
                m.action("Collect the safe remotely", [this] { collect(true); }, "Simeon keeps " + std::to_string(remoteFee) + "%. Collect in person at the showroom for all of it.");
            }
            m.action("Set waypoint", [this] { SET_NEW_WAYPOINT(dealer.door.x, dealer.door.y); });
            if (m.selected >= (int)m.items.size()) m.selected = 0;
        }
        if (cartelMenu)
        {
            Menu& m = *cartelMenu;
            m.items.clear();
            if (!cartel.owned)
                m.action("Buy the hacienda: " + (pay ? dollars(cartel.price) : std::string("free")), [this] { buy(cartel, 1); },
                         "Select twice. Supplies in, product out, sell runs for big money.");
            else
            {
                m.action("Supplies: " + std::to_string(supplies) + "%   Product: " + std::to_string(product) + "/" + std::to_string(MAX_PRODUCT),
                         [this] { dirty = true; }, "Product is worth " + dollars((int)(product * unitValue * mult)) + ". Select to refresh.");
                m.action("Buy supplies (" + (pay ? dollars((int)(75000 * mult)) : std::string("free")) + ")", [this] { buySupplies(); }, "+50% supplies.");
                m.action("Steal supplies", [this] { stealSupplies(); }, "Hijack a supply truck and bring it to the hacienda. Free, +50%.");
                m.action("Sell run", [this] { sellProduct(); }, "Drive the product to the buyers. Full price, paid at the drop-off.");
                m.action("Let street dealers sell it", [this] { dealersSell(); }, "Instant, but half price.");
                if (labLevel < 2)
                    m.action("Upgrade the lab (" + (pay ? dollars((int)(1100000 * mult)) : std::string("free")) + ")", [this] { upgradeLab(); }, "Faster production.");
            }
            m.action("Set waypoint", [this] { SET_NEW_WAYPOINT(cartel.door.x, cartel.door.y); });
            if (m.selected >= (int)m.items.size()) m.selected = 0;
        }
    }

    void run()
    {
        DWORD now = GetTickCount();
        float minutes = lastTick ? (now - lastTick) / 60000.0f : 0;
        lastTick = now;
        if (minutes > 0.05f || IS_PAUSE_MENU_ACTIVE()) return;
        if (dealer.owned && stock > 0 && saleMinutes > 0)
        {
            saleClock += minutes;
            if (saleClock >= saleMinutes)
            {
                saleClock = 0;
                --stock;
                safe += (int)(carValue * mult);
                dirty = true;
                notify("~b~Simeon:~s~ sold a car off the floor. " + dollars((int)(carValue * mult)) + " in the safe.");
            }
        }
        if (cartel.owned && supplies > 0 && product < MAX_PRODUCT)
        {
            labClock += minutes * (labLevel + 1);
            while (labClock >= 0.5f && supplies > 0 && product < MAX_PRODUCT)  // 2 units a minute at level 0
            {
                labClock -= 0.5f;
                --supplies;
                ++product;
                dirty = true;
            }
        }
        if ((int)(now - lastSave) > 30000) { lastSave = now; save(); }
    }

    void atTheDoor(HQ& h, int index)
    {
        if (!h.owned && !showForSale) return;
        int me = PLAYER_PED_ID();
        Vec3 p = toVec(GET_ENTITY_COORDS(me, TRUE));
        Vec3 d = door(h);
        float dist = dist2d(p, d);
        if (dist > 60.0f) return;
        if (!h.grounded)
        {
            float gz = 0;
            if (GET_GROUND_Z_FOR_3D_COORD(d.x, d.y, d.z + 3.0f, &gz, FALSE, FALSE) && std::fabs(gz - d.z) < 6.0f)
            { h.groundZ = gz; h.grounded = true; d.z = gz; }
        }
        DRAW_MARKER(1, d.x, d.y, d.z - 0.05f, 0, 0, 0, 0, 0, 0, 1.4f, 1.4f, 0.6f, h.owned ? 90 : 240, 200, h.owned ? 90 : 60, 140,
                    FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
        if (dist > 1.6f || IS_PED_IN_ANY_VEHICLE(me, FALSE) || std::fabs(p.z - d.z) > 3.0f || g_menusOpen > 0) return;
        if (!h.owned)
        {
            helpText(std::string(h.name) + ": ~g~" + (pay ? dollars(h.price) : std::string("free")) + "~s~~n~Press ~INPUT_CONTEXT~ to buy.");
            if (IS_CONTROL_JUST_PRESSED(0, CTRL_CONTEXT)) buy(h, index);
        }
        else if (&h == &dealer)
        {
            helpText("Showroom: " + std::to_string(stock) + " cars. Safe: ~g~" + dollars(safe) + "~s~~n~Press ~INPUT_CONTEXT~ to collect.");
            if (IS_CONTROL_JUST_PRESSED(0, CTRL_CONTEXT)) collect(false);
        }
        else
            helpText("Supplies " + std::to_string(supplies) + "%, product " + std::to_string(product) + " units.~n~Run it from F7.");
    }

public:
    const char* id() const override { return "Enterprises"; }
    const char* title() const override { return "Online: Criminal Enterprises"; }
    const char* description() const override { return "Run Simeon's dealership and a drug cartel: source, produce, sell."; }

    void load() override
    {
        const char* s = id();
        bindBool(s, "Enabled", &on, true);
        bindBool(s, "PayWithGameMoney", &pay, true);
        bindBool(s, "ShowForSaleOnMap", &showForSale, true);
        bindFloat(s, "PayoutMultiplier", &mult, 1.0f);
        bindInt(s, "RemoteCollectFeePercent", &remoteFee, 10);
        bindBool(s, "DealershipOwned", &dealer.owned, false);
        bindInt(s, "Stock", &stock, 0);
        bindInt(s, "Safe", &safe, 0);
        bindInt(s, "MinutesPerCarSale", &saleMinutes, 4);
        bindInt(s, "CarSalePrice", &carValue, 70000);
        bindBool(s, "CartelOwned", &cartel.owned, false);
        bindInt(s, "Supplies", &supplies, 0);
        bindInt(s, "Product", &product, 0);
        bindInt(s, "ProductUnitValue", &unitValue, 2500);
        bindInt(s, "LabLevel", &labLevel, 0);
        stock = std::max(0, std::min(MAX_STOCK, stock));
        supplies = std::max(0, std::min(MAX_SUPPLIES, supplies));
        product = std::max(0, std::min(MAX_PRODUCT, product));
        labLevel = std::max(0, std::min(2, labLevel));
    }

    void buildMenu(Menu& m) override
    {
        m.toggle("Enabled", &on, [this] { refreshBlip(dealer); refreshBlip(cartel); });
        dealerMenu = &m.submenu("Simeon's Dealership", "Premium Deluxe Motorsport: steal cars, stock the showroom, sell them.");
        cartelMenu = &m.submenu("The Cartel", "Supplies, a lab and sell runs.");
        m.action("Call off the current job", [] { jobs::runner().cancel(); });
        m.toggle("Pay with game money", &pay, [this] { dirty = true; });
        m.number("Payout multiplier", &mult, 0.1f, 10.0f, 0.1f, [this] { dirty = true; });
        m.toggle("Show for sale on the map", &showForSale, [this] { refreshBlip(dealer); refreshBlip(cartel); });
        rebuild();
        refreshBlip(dealer);
        refreshBlip(cartel);
    }

    void tick() override
    {
        if (dirty) rebuild();
        if (!on) return;
        if (pendingBuy >= 0 && (int)(GetTickCount() - pendingUntil) > 0) pendingBuy = -1;
        run();
        atTheDoor(dealer, 0);
        atTheDoor(cartel, 1);
    }
};

REGISTER_MODULE(Enterprises)
