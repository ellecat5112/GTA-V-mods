// FranklinMouseEars.asi - sticks a pair of round "mouse ears" to Franklin's head.
#include "common/util.h"

static const int SKEL_HEAD = 31086;

static bool on, failed;
static int toggleKey;
static std::vector<std::string> models;
static Vec3 leftOffset, rightOffset, rotation;
static int leftEar, rightEar, ownerPed;

static void removeEars()
{
    deleteEntity(leftEar);
    deleteEntity(rightEar);
    ownerPed = 0;
}

static void attach(int prop, int ped, Vec3 o)
{
    if (!exists(prop)) return;
    int bone = GET_PED_BONE_INDEX(ped, SKEL_HEAD);
    SET_ENTITY_COLLISION(prop, FALSE, FALSE);
    ATTACH_ENTITY_TO_ENTITY(prop, ped, bone, o.x, o.y, o.z, rotation.x, rotation.y, rotation.z,
                            FALSE, FALSE, FALSE, FALSE, 2, TRUE, 0);
}

static void spawnEars(int me)
{
    Hash model = 0;
    for (const std::string& name : models)
    {
        Hash h = joaat(name.c_str());
        if (requestModel(h, 1000)) { model = h; break; }
    }
    if (!model)
    {
        failed = true;
        notify("FranklinMouseEars: none of the EarModels could be loaded. Check the .ini.");
        return;
    }

    Vec3 p = toVec(GET_ENTITY_COORDS(me, TRUE));
    leftEar  = CREATE_OBJECT(model, p.x, p.y, p.z + 3.0f, FALSE, TRUE, FALSE);
    rightEar = CREATE_OBJECT(model, p.x, p.y, p.z + 3.0f, FALSE, TRUE, FALSE);
    SET_MODEL_AS_NO_LONGER_NEEDED(model);
    attach(leftEar, me, leftOffset);
    attach(rightEar, me, rightOffset);
    ownerPed = me;
}

static void tick()
{
    if (keyJustPressed(toggleKey))
    {
        on = !on;
        failed = false;
        notify(std::string("Franklin's mouse ears ") + onOff(on));
    }

    int me = PLAYER_PED_ID();
    bool want = on && !failed && exists(me) && !IS_PED_DEAD_OR_DYING(me, TRUE) && isPlayerModel(me, "player_one");
    if (!want) { removeEars(); return; }

    if (!exists(leftEar) || !exists(rightEar) || ownerPed != me)
    {
        removeEars();
        spawnEars(me);
    }
}

static void ScriptMain()
{
    on          = iniBool("Settings", "Enabled", true);
    toggleKey   = iniKey("Settings", "ToggleKey", "F8");
    models      = iniList("Settings", "EarModels", "prop_bowling_ball,prop_beachball_02,prop_roadcone02a");
    leftOffset  = iniVec("Settings", "LeftEarOffset",  Vec3{ 0.20f, 0.02f,  0.13f });
    rightOffset = iniVec("Settings", "RightEarOffset", Vec3{ 0.20f, 0.02f, -0.13f });
    rotation    = iniVec("Settings", "EarRotation",    Vec3{ 0.0f, 90.0f, 0.0f });

    for (;;)
    {
        tick();
        shv::scriptWait(0);
    }
}

SHV_MOD("FranklinMouseEars", ScriptMain)
