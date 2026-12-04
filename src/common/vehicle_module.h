// Base class for vehicle mods in the F6 garage. It handles everything every spawned car shares:
// model fallbacks, paint (GTA paint IDs or custom RGB), plate, livery, performance upgrades,
// engine power, underglow, a sound-effect horn from SillyTrainer\<id>\Sounds, and live restyling.
// A vehicle mod only fills in defaults() and overrides the hooks it needs.
#pragma once
#include "module.h"

struct VehicleDefaults
{
    const char* models = "";        // comma-separated, tried left to right
    const char* plate = "";
    int primary = 0, secondary = 0, pearl = 0; // GTA paint IDs
    bool customPaint = false;       // use the RGB values below instead of paint IDs
    int mainR = 255, mainG = 255, mainB = 255;
    int trimR = 255, trimG = 255, trimB = 255;
    float enginePower = 0.0f;       // 0 = normal
    bool maxUpgrades = true;
    bool neon = false;
    int neonR = 255, neonG = 255, neonB = 255;
};

class VehicleModule : public Module
{
public:
    Category category() const override { return Category::Vehicle; }

    // Spawn this vehicle in front of the player and put them in the driver's seat.
    void spawn()
    {
        int me = PLAYER_PED_ID();
        if (!exists(me) || IS_PED_DEAD_OR_DYING(me, TRUE)) return;

        Hash model = 0;
        for (const std::string& name : modelList())
        {
            Hash h = joaat(name.c_str());
            if (IS_MODEL_IN_CDIMAGE(h) && IS_MODEL_A_VEHICLE(h) && requestModel(h, 2000)) { model = h; break; }
        }
        if (!model)
        {
            notify(std::string(title()) + ": none of the models could be loaded. Check SillyTrainer.ini.");
            return;
        }

        // Replace the previous one if nobody is in it.
        if (exists(car) && !IS_PED_IN_VEHICLE(me, car, FALSE)) despawn();

        Vec3 p = toVec(GET_ENTITY_COORDS(me, TRUE));
        Vec3 f = toVec(GET_ENTITY_FORWARD_VECTOR(me));
        car = CREATE_VEHICLE(model, p.x + f.x * 4.0f, p.y + f.y * 4.0f, p.z, GET_ENTITY_HEADING(me), FALSE, TRUE, FALSE);
        SET_MODEL_AS_NO_LONGER_NEEDED(model);
        if (!exists(car)) return;

        dress(car);
        SET_VEHICLE_ON_GROUND_PROPERLY(car, 5.0f);
        SET_PED_INTO_VEHICLE(me, car, -1);
        SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(car, TRUE);
        SET_VEHICLE_ENGINE_ON(car, TRUE, TRUE, FALSE);

        onSpawned(car);
        if (spawnMessage()[0]) notify(spawnMessage());
        playHorn();
    }

    // Remove this mod's vehicle (and anything onSpawned added).
    void despawn()
    {
        onDespawn();
        deleteEntity(car);
    }

    bool hasVehicle() const { return exists(car); }

    void load() override final
    {
        VehicleDefaults d = defaults();
        const char* s = id();
        bindString(s, "Models", &modelsRaw, d.models);
        bindString(s, "Plate", &plate, d.plate);
        bindInt(s, "PrimaryColor", &primaryColor, d.primary);
        bindInt(s, "SecondaryColor", &secondaryColor, d.secondary);
        bindInt(s, "PearlColor", &pearlColor, d.pearl);
        bindBool(s, "CustomPaint", &customPaint, d.customPaint);
        bindInt(s, "MainR", &mainR, d.mainR);
        bindInt(s, "MainG", &mainG, d.mainG);
        bindInt(s, "MainB", &mainB, d.mainB);
        bindInt(s, "TrimR", &trimR, d.trimR);
        bindInt(s, "TrimG", &trimG, d.trimG);
        bindInt(s, "TrimB", &trimB, d.trimB);
        bindInt(s, "Livery", &livery, -1);
        bindBool(s, "MaxUpgrades", &maxUpgrades, d.maxUpgrades);
        bindFloat(s, "EnginePowerMultiplier", &powerMultiplier, d.enginePower);
        bindBool(s, "Neon", &neon, d.neon);
        bindInt(s, "NeonR", &neonR, d.neonR);
        bindInt(s, "NeonG", &neonG, d.neonG);
        bindInt(s, "NeonB", &neonB, d.neonB);
        bindBool(s, "ReplaceHorn", &replaceHorn, true);
        hornSounds.loadFolderOrEmbedded(dataDir() + "\\Sounds");
        loadExtras();
    }

    void buildMenu(Menu& m) override final
    {
        auto r = [this] { restyle(); };
        m.action("Spawn it", [this] { spawn(); }, "Spawns it in front of you and puts you in the driver's seat.");
        buildExtras(m);
        m.number("Livery", &livery, -1, 60, 1, r, "-1 = the model's default look.");
        m.text("License plate", &plate, 8, r);

        Menu& paint = m.submenu("Paint", "GTA paint IDs, or exact RGB colours.");
        paint.toggle("Use custom RGB paint", &customPaint, r, "ON = the RGB values below. OFF = the paint IDs.");
        paint.number("Main red", &mainR, 0, 255, 5, r);
        paint.number("Main green", &mainG, 0, 255, 5, r);
        paint.number("Main blue", &mainB, 0, 255, 5, r);
        paint.number("Trim red", &trimR, 0, 255, 5, r);
        paint.number("Trim green", &trimG, 0, 255, 5, r);
        paint.number("Trim blue", &trimB, 0, 255, 5, r);
        paint.number("Main paint ID", &primaryColor, 0, 160, 1, r, "Used when custom RGB is OFF.");
        paint.number("Trim paint ID", &secondaryColor, 0, 160, 1, r, "Used when custom RGB is OFF.");
        paint.number("Pearl paint ID", &pearlColor, 0, 160, 1, r);

        m.number("Engine power", &powerMultiplier, 0.0f, 100.0f, 5.0f, r, "0 = normal. Higher = faster.");
        m.toggle("Max upgrades", &maxUpgrades, r, "Turning it off applies to the next one you spawn.");
        Menu& glow = m.submenu("Underglow");
        glow.toggle("Neon on", &neon, r);
        glow.number("Red", &neonR, 0, 255, 15, r);
        glow.number("Green", &neonG, 0, 255, 15, r);
        glow.number("Blue", &neonB, 0, 255, 15, r);
        m.toggle("Sound effect horn", &replaceHorn, {},
                 std::string("Horn plays a random .wav from SillyTrainer\\") + id() + "\\Sounds.");
        m.text("Models", &modelsRaw, 60, {}, "Tried left to right. Put an add-on vehicle's spawn name first.");
        m.action("Delete it", [this] { despawn(); });
    }

    void tick() override final
    {
        int me = PLAYER_PED_ID();
        if (!exists(me) || !exists(car) || !IS_PED_IN_VEHICLE(me, car, FALSE) || GET_PED_IN_VEHICLE_SEAT(car, -1, FALSE) != me)
        {
            onNotDriving();
            return;
        }

        MODIFY_VEHICLE_TOP_SPEED(car, powerMultiplier);
        if (replaceHorn && !hornSounds.empty())
        {
            DISABLE_CONTROL_ACTION(0, INPUT_VEH_HORN, TRUE);
            if (IS_DISABLED_CONTROL_JUST_PRESSED(0, INPUT_VEH_HORN)) playHorn();
        }
        onDrive(car);
    }

protected:
    static const int INPUT_VEH_HORN = 86;
    static const int INPUT_VEH_DUCK = 73; // X on keyboard, A on controller, by default
    static const int MOD_LIVERY = 48;

    int car = 0;

    // ---- what a vehicle mod provides ----
    virtual VehicleDefaults defaults() const = 0;
    virtual const char* spawnMessage() const { return ""; }
    virtual void loadExtras() {}               // bind extra settings (section = id())
    virtual void buildExtras(Menu& m) {}       // extra menu items, shown right under "Spawn it"
    virtual void onDress(int v) {}             // extra styling, also re-run on live restyle
    virtual void onSpawned(int v) {}           // after the player is in the driver's seat
    virtual void onDespawn() {}                // clean up anything onSpawned created
    virtual void onDrive(int v) {}             // every frame while the player drives it
    virtual void onNotDriving() {}             // every frame otherwise

    void playHorn()
    {
        if (!IS_PAUSE_MENU_ACTIVE()) hornSounds.playRandom();
    }

    // Re-apply settings to the vehicle that's already out, so menu changes show up live.
    void restyle()
    {
        if (exists(car)) dress(car);
    }

private:
    std::string modelsRaw, plate;
    int primaryColor = 0, secondaryColor = 0, pearlColor = 0, livery = -1;
    bool customPaint = false, maxUpgrades = true, neon = false, replaceHorn = true;
    int mainR = 255, mainG = 255, mainB = 255, trimR = 255, trimG = 255, trimB = 255;
    float powerMultiplier = 0.0f;
    int neonR = 255, neonG = 255, neonB = 255;
    SoundBank hornSounds;

    std::vector<std::string> modelList() const
    {
        std::vector<std::string> out;
        std::string s = modelsRaw + ",";
        size_t start = 0, comma;
        while ((comma = s.find(',', start)) != std::string::npos)
        {
            std::string item = trim(s.substr(start, comma - start));
            if (!item.empty()) out.push_back(item);
            start = comma + 1;
        }
        return out;
    }

    static int liveryCount(int v)
    {
        int mods = GET_NUM_VEHICLE_MODS(v, MOD_LIVERY);
        return mods > 0 ? mods : GET_VEHICLE_LIVERY_COUNT(v);
    }

    static void setLivery(int v, int index)
    {
        if (GET_NUM_VEHICLE_MODS(v, MOD_LIVERY) > 0) SET_VEHICLE_MOD(v, MOD_LIVERY, index, FALSE);
        else SET_VEHICLE_LIVERY(v, index);
    }

    void dress(int v)
    {
        SET_VEHICLE_MOD_KIT(v, 0);
        SET_VEHICLE_COLOURS(v, primaryColor, secondaryColor);
        SET_VEHICLE_EXTRA_COLOURS(v, pearlColor, 156);
        if (customPaint)
        {
            SET_VEHICLE_CUSTOM_PRIMARY_COLOUR(v, mainR, mainG, mainB);
            SET_VEHICLE_CUSTOM_SECONDARY_COLOUR(v, trimR, trimG, trimB);
        }
        else
        {
            CLEAR_VEHICLE_CUSTOM_PRIMARY_COLOUR(v);
            CLEAR_VEHICLE_CUSTOM_SECONDARY_COLOUR(v);
        }
        SET_VEHICLE_NUMBER_PLATE_TEXT(v, plate.substr(0, 8).c_str());
        if (livery >= 0)
        {
            int count = liveryCount(v);
            if (count > 0) setLivery(v, livery % count);
        }

        if (maxUpgrades)
        {
            const int perf[] = { 11, 12, 13, 15, 16 }; // engine, brakes, transmission, suspension, armour
            for (int type : perf)
            {
                int count = GET_NUM_VEHICLE_MODS(v, type);
                if (count > 0) SET_VEHICLE_MOD(v, type, count - 1, FALSE);
            }
            TOGGLE_VEHICLE_MOD(v, 18, TRUE); // turbo
        }

        for (int i = 0; i < 4; i++) SET_VEHICLE_NEON_ENABLED(v, i, neon ? TRUE : FALSE);
        if (neon) SET_VEHICLE_NEON_COLOUR(v, neonR, neonG, neonB);
        MODIFY_VEHICLE_TOP_SPEED(v, powerMultiplier);
        onDress(v);
    }
};
