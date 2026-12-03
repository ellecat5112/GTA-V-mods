// Franklin: Mouse Ears - sticks a pair of round "mouse ears" to Franklin's head.
#include "../common/module.h"

class FranklinMouseEars : public Module
{
    static const int SKEL_HEAD = 31086;

    bool on = true, failed = false;
    std::string modelsRaw, toggleKeyName;
    std::vector<std::string> models;
    int modelChoice = 0, toggleKey = 0;
    float height = 0.20f, forward = 0.02f, spread = 0.13f;
    float rotX = 0.0f, rotY = 90.0f, rotZ = 0.0f;
    int leftEar = 0, rightEar = 0, ownerPed = 0;

    void removeEars()
    {
        deleteEntity(leftEar);
        deleteEntity(rightEar);
        ownerPed = 0;
    }

    // Called when a setting changes: drop the ears so tick() re-creates them with the new values.
    void refresh()
    {
        failed = false;
        removeEars();
    }

    void attach(int prop, int ped, float side)
    {
        if (!exists(prop)) return;
        int bone = GET_PED_BONE_INDEX(ped, SKEL_HEAD);
        SET_ENTITY_COLLISION(prop, FALSE, FALSE);
        ATTACH_ENTITY_TO_ENTITY(prop, ped, bone, height, forward, side, rotX, rotY, rotZ,
                                FALSE, FALSE, FALSE, FALSE, 2, TRUE, 0);
    }

    void spawnEars(int me)
    {
        // Try the chosen model first, then the rest of the list as fallbacks.
        std::vector<std::string> order;
        if (modelChoice >= 0 && modelChoice < (int)models.size()) order.push_back(models[modelChoice]);
        for (const std::string& m : models) order.push_back(m);

        Hash model = 0;
        for (const std::string& name : order)
        {
            Hash h = joaat(name.c_str());
            if (requestModel(h, 1000)) { model = h; break; }
        }
        if (!model)
        {
            failed = true;
            notify("Mouse Ears: none of the EarModels could be loaded. Check SillyTrainer.ini.");
            return;
        }

        Vec3 p = toVec(GET_ENTITY_COORDS(me, TRUE));
        leftEar  = CREATE_OBJECT(model, p.x, p.y, p.z + 3.0f, FALSE, TRUE, FALSE);
        rightEar = CREATE_OBJECT(model, p.x, p.y, p.z + 3.0f, FALSE, TRUE, FALSE);
        SET_MODEL_AS_NO_LONGER_NEEDED(model);
        attach(leftEar, me, spread);
        attach(rightEar, me, -spread);
        ownerPed = me;
    }

public:
    const char* id() const override { return "Franklin"; }
    const char* title() const override { return "Franklin: Mouse Ears"; }
    const char* description() const override { return "Franklin wears a pair of round mouse ears."; }

    void load() override
    {
        bindBool("Franklin", "Enabled", &on, true);
        bindString("Franklin", "EarModels", &modelsRaw, "prop_bowling_ball,prop_beachball_02,prop_roadcone02a");
        bindInt("Franklin", "EarModelChoice", &modelChoice, 0);
        bindFloat("Franklin", "EarHeight", &height, 0.20f);
        bindFloat("Franklin", "EarForward", &forward, 0.02f);
        bindFloat("Franklin", "EarSpread", &spread, 0.13f);
        bindFloat("Franklin", "EarRotX", &rotX, 0.0f);
        bindFloat("Franklin", "EarRotY", &rotY, 90.0f);
        bindFloat("Franklin", "EarRotZ", &rotZ, 0.0f);
        bindString("Franklin", "ToggleKey", &toggleKeyName, "");
        toggleKey = parseKey(toggleKeyName);

        models.clear();
        std::string s = modelsRaw + ",";
        size_t start = 0, comma;
        while ((comma = s.find(',', start)) != std::string::npos)
        {
            std::string item = trim(s.substr(start, comma - start));
            if (!item.empty()) models.push_back(item);
            start = comma + 1;
        }
        if (modelChoice < 0 || modelChoice >= (int)models.size()) modelChoice = 0;
    }

    void buildMenu(Menu& m) override
    {
        auto r = [this] { refresh(); };
        m.toggle("Enabled", &on, r);
        m.list("Ear model", &modelChoice, models, r, "Add more prop names to EarModels in SillyTrainer.ini.");
        Menu& pos = m.submenu("Adjust position", "Move the ears live until they sit right.");
        pos.number("Height", &height, -0.5f, 0.8f, 0.01f, r);
        pos.number("Forward / back", &forward, -0.5f, 0.5f, 0.01f, r);
        pos.number("Spread", &spread, 0.0f, 0.5f, 0.01f, r, "Distance of each ear from the middle of the head.");
        pos.number("Rotation X", &rotX, -180.0f, 180.0f, 5.0f, r);
        pos.number("Rotation Y", &rotY, -180.0f, 180.0f, 5.0f, r);
        pos.number("Rotation Z", &rotZ, -180.0f, 180.0f, 5.0f, r);
    }

    void tick() override
    {
        if (keyJustPressed(toggleKey)) { on = !on; refresh(); notify(std::string("Franklin's mouse ears ") + onOff(on)); }

        int me = PLAYER_PED_ID();
        bool want = on && !failed && exists(me) && !IS_PED_DEAD_OR_DYING(me, TRUE) && isPlayerModel(me, "player_one");
        if (!want) { removeEars(); return; }

        if (!exists(leftEar) || !exists(rightEar) || ownerPed != me)
        {
            removeEars();
            spawnEars(me);
        }
    }
};

REGISTER_MODULE(FranklinMouseEars)
