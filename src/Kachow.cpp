// Kachow.asi - spawns a red #95-style stock car with a sound-effect horn and a speed boost.
// Uses the game's Hotring Sabre by default; put an add-on car's model name first in Kachow.ini.
#include "common/util.h"

static const int INPUT_VEH_HORN = 86;
static const int MOD_LIVERY = 48;

static int spawnKey, liveryKey, boostKey;
static std::vector<std::string> models;
static int primaryColor, secondaryColor, pearlColor, livery;
static std::string plate;
static bool maxUpgrades, neon, replaceHorn;
static float powerMultiplier, boostForce;
static int neonR, neonG, neonB;
static SoundBank hornSounds;
static int car;
static bool wasBoosting;

static bool inOurCar(int me)
{
    return exists(car) && IS_PED_IN_VEHICLE(me, car, FALSE) && GET_PED_IN_VEHICLE_SEAT(car, -1, FALSE) == me;
}

static void playHorn()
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

static void nextLivery()
{
    int count = liveryCount(car);
    if (count <= 0) { notify("This car has no liveries."); return; }
    livery = (livery + 1) % count;
    setLivery(car, livery);
    notify("Livery ~y~" + std::to_string(livery) + "~s~ of " + std::to_string(count - 1) + ". Save it as Livery in Kachow.ini");
}

static void dress(int v)
{
    SET_VEHICLE_MOD_KIT(v, 0);
    SET_VEHICLE_COLOURS(v, primaryColor, secondaryColor);
    SET_VEHICLE_EXTRA_COLOURS(v, pearlColor, 156);
    SET_VEHICLE_NUMBER_PLATE_TEXT(v, plate.substr(0, 8).c_str());
    if (livery >= 0) setLivery(v, livery);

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

    if (neon)
    {
        for (int i = 0; i < 4; i++) SET_VEHICLE_NEON_ENABLED(v, i, TRUE);
        SET_VEHICLE_NEON_COLOUR(v, neonR, neonG, neonB);
    }
    MODIFY_VEHICLE_TOP_SPEED(v, powerMultiplier);
}

static void spawn()
{
    int me = PLAYER_PED_ID();
    if (!exists(me) || IS_PED_DEAD_OR_DYING(me, TRUE)) return;

    Hash model = 0;
    for (const std::string& name : models)
    {
        Hash h = joaat(name.c_str());
        if (IS_MODEL_IN_CDIMAGE(h) && IS_MODEL_A_VEHICLE(h) && requestModel(h, 2000)) { model = h; break; }
    }
    if (!model)
    {
        notify("Kachow: none of the car Models could be loaded. Check Kachow.ini.");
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

    notify("~r~KA-CHOW!~s~ Horn = sounds, hold boost key to boost.");
    playHorn();
}

static void tick()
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

static void ScriptMain()
{
    std::srand(GetTickCount());
    spawnKey        = iniKey("Keys", "SpawnKey", "F6");
    liveryKey       = iniKey("Keys", "NextLiveryKey", "F11");
    boostKey        = iniKey("Keys", "BoostKey", "X");
    models          = iniList("Car", "Models", "hotring,sabregt2,banshee2");
    primaryColor    = iniInt("Car", "PrimaryColor", 28);
    secondaryColor  = iniInt("Car", "SecondaryColor", 89);
    pearlColor      = iniInt("Car", "PearlColor", 89);
    livery          = iniInt("Car", "Livery", -1);
    plate           = iniString("Car", "Plate", "KACHOW");
    maxUpgrades     = iniBool("Car", "MaxUpgrades", true);
    powerMultiplier = iniFloat("Car", "EnginePowerMultiplier", 25.0f);
    boostForce      = iniFloat("Car", "BoostStrength", 0.6f);
    neon            = iniBool("Car", "Neon", true);
    neonR           = iniInt("Car", "NeonR", 255);
    neonG           = iniInt("Car", "NeonG", 200);
    neonB           = iniInt("Car", "NeonB", 0);
    replaceHorn     = iniBool("Horn", "ReplaceHorn", true);
    hornSounds.load(g_mod.dir + "\\Kachow\\Sounds");

    for (;;)
    {
        tick();
        shv::scriptWait(0);
    }
}

SHV_MOD("Kachow", ScriptMain)
