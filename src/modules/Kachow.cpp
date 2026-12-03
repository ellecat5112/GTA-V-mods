// Kachow Race Car - spawns a red #95-style stock car with a sound-effect horn and a speed boost.
// Uses the game's Hotring Sabre by default; put an add-on car's model name first in Models.
#include "../common/module.h"

class Kachow : public Module
{
    static const int INPUT_VEH_HORN = 86;
    static const int MOD_LIVERY = 48;

    std::string modelsRaw, plate, spawnKeyName, liveryKeyName, boostKeyName;
    int spawnKey = 0, liveryKey = 0, boostKey = 0;
    int primaryColor = 28, secondaryColor = 89, pearlColor = 89, livery = -1;
    bool maxUpgrades = true, neon = true, replaceHorn = true;
    float powerMultiplier = 25.0f, boostForce = 0.6f;
    int neonR = 255, neonG = 200, neonB = 0;
    SoundBank hornSounds;
    int car = 0;
    bool wasBoosting = false;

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

    bool inOurCar(int me) const
    {
        return exists(car) && IS_PED_IN_VEHICLE(me, car, FALSE) && GET_PED_IN_VEHICLE_SEAT(car, -1, FALSE) == me;
    }

    void playHorn()
    {
        if (!IS_PAUSE_MENU_ACTIVE()) hornSounds.playRandom();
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

    void nextLivery()
    {
        int count = liveryCount(car);
        if (count <= 0) { notify("This car has no liveries."); return; }
        livery = (livery + 1) % count;
        setLivery(car, livery);
        notify("Livery ~y~" + std::to_string(livery) + "~s~ of " + std::to_string(count - 1));
    }

    void dress(int v)
    {
        SET_VEHICLE_MOD_KIT(v, 0);
        SET_VEHICLE_COLOURS(v, primaryColor, secondaryColor);
        SET_VEHICLE_EXTRA_COLOURS(v, pearlColor, 156);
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
    }

    // Re-apply settings to the car that's already out, so menu changes show up live.
    void restyle()
    {
        if (exists(car)) dress(car);
    }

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
            notify("Kachow: none of the car models could be loaded. Check SillyTrainer.ini.");
            return;
        }

        // Clean up the previous one if nobody is in it.
        if (exists(car) && !IS_PED_IN_VEHICLE(me, car, FALSE)) deleteEntity(car);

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

        notify("~r~KA-CHOW!~s~ Horn = sounds, hold ~y~" + boostKeyName + "~s~ to boost.");
        playHorn();
    }

public:
    const char* id() const override { return "Kachow"; }
    const char* title() const override { return "Kachow Race Car"; }
    const char* description() const override { return "Spawn a red #95 stock car with a sound horn and a speed boost."; }

    void load() override
    {
        bindString("Kachow", "SpawnKey", &spawnKeyName, "");
        bindString("Kachow", "NextLiveryKey", &liveryKeyName, "F11");
        bindString("Kachow", "BoostKey", &boostKeyName, "X");
        spawnKey = parseKey(spawnKeyName);
        liveryKey = parseKey(liveryKeyName);
        boostKey = parseKey(boostKeyName);

        bindString("Kachow", "Models", &modelsRaw, "hotring,sabregt2,banshee2");
        bindInt("Kachow", "PrimaryColor", &primaryColor, 28);
        bindInt("Kachow", "SecondaryColor", &secondaryColor, 89);
        bindInt("Kachow", "PearlColor", &pearlColor, 89);
        bindInt("Kachow", "Livery", &livery, -1);
        bindString("Kachow", "Plate", &plate, "KACHOW");
        bindBool("Kachow", "MaxUpgrades", &maxUpgrades, true);
        bindFloat("Kachow", "EnginePowerMultiplier", &powerMultiplier, 25.0f);
        bindFloat("Kachow", "BoostStrength", &boostForce, 0.6f);
        bindBool("Kachow", "Neon", &neon, true);
        bindInt("Kachow", "NeonR", &neonR, 255);
        bindInt("Kachow", "NeonG", &neonG, 200);
        bindInt("Kachow", "NeonB", &neonB, 0);
        bindBool("Kachow", "ReplaceHorn", &replaceHorn, true);
        hornSounds.load(dataDir() + "\\Sounds");
    }

    void buildMenu(Menu& m) override
    {
        auto r = [this] { restyle(); };
        m.action("Spawn the car", [this] { spawn(); }, "Spawns it in front of you and puts you in the driver's seat.");
        m.number("Livery", &livery, -1, 60, 1, r, "-1 = default. The Hotring has numbered race liveries.");
        m.text("License plate", &plate, 8, r);
        m.number("Main colour", &primaryColor, 0, 160, 1, r, "GTA paint ID. 28 = Torino Red.");
        m.number("Trim colour", &secondaryColor, 0, 160, 1, r, "GTA paint ID. 89 = Race Yellow.");
        m.number("Pearl colour", &pearlColor, 0, 160, 1, r);
        m.number("Engine power", &powerMultiplier, 0.0f, 100.0f, 5.0f, r, "0 = normal. Higher = faster.");
        m.number("Boost strength", &boostForce, 0.0f, 3.0f, 0.1f, {}, "Hold the boost key (default X) while driving.");
        m.toggle("Max upgrades", &maxUpgrades, r, "Applies to the next car you spawn if turned off.");
        Menu& glow = m.submenu("Underglow");
        glow.toggle("Neon on", &neon, r);
        glow.number("Red", &neonR, 0, 255, 15, r);
        glow.number("Green", &neonG, 0, 255, 15, r);
        glow.number("Blue", &neonB, 0, 255, 15, r);
        m.toggle("Sound effect horn", &replaceHorn, {}, "Horn plays a random .wav from SillyTrainer\\Kachow\\Sounds.");
        m.text("Car models", &modelsRaw, 60, {}, "Tried left to right. Put an add-on car's spawn name first.");
    }

    void tick() override
    {
        if (keyJustPressed(spawnKey)) spawn();

        int me = PLAYER_PED_ID();
        if (!exists(me) || !inOurCar(me))
        {
            keyJustPressed(liveryKey); // ignore presses while not driving it
            wasBoosting = false;
            return;
        }

        if (keyJustPressed(liveryKey)) nextLivery();

        MODIFY_VEHICLE_TOP_SPEED(car, powerMultiplier);

        if (replaceHorn && !hornSounds.empty())
        {
            DISABLE_CONTROL_ACTION(0, INPUT_VEH_HORN, TRUE);
            if (IS_DISABLED_CONTROL_JUST_PRESSED(0, INPUT_VEH_HORN)) playHorn();
        }

        // "I am speed." Hold the boost key for a shove forward.
        bool boosting = keyHeld(boostKey);
        if (boosting && !wasBoosting) playHorn();
        wasBoosting = boosting;
        if (boosting && IS_VEHICLE_ON_ALL_WHEELS(car))
            APPLY_FORCE_TO_ENTITY(car, 3, 0.0f, boostForce, 0.0f, 0.0f, 0.0f, 0.0f, 0, TRUE, TRUE, TRUE, FALSE, TRUE);
    }
};

REGISTER_MODULE(Kachow)
