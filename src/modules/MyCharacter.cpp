// Online: My Character - a fourth playable character: your own created character (the online
// freemode body), built in a character creator in F7. Switch to it and back from the menu; it keeps
// its own look, wallet, weapons and spot in the world, and the story characters keep theirs.
// It doesn't take part in the story: story missions switch you back to the character you left.
#include "../common/module.h"
#include "../common/player.h"

class MyCharacter : public Module
{
    static const int FEATURES = 20, OVERLAYS = 13;
    static const int CLOTH_COUNT = 8, PROP_COUNT = 5;
    static const int MAX_DRAW = 999, MAX_TEX = 99;

    // Clothes components and props offered in the creator.
    static constexpr int CLOTH_IDS[CLOTH_COUNT] = { 11, 8, 3, 4, 6, 7, 5, 1 };
    static constexpr int PROP_IDS[PROP_COUNT] = { 0, 1, 2, 6, 7 };

    bool autoBack = true, created = false, hasPos = false;
    std::string name = "Me", weaponsRaw;
    int gender = 0, mother = 21, father = 0, eyes = 0, hair = 4, hairColour = 2, hairHighlight = 2;
    float shapeMix = 0.5f, skinMix = 0.5f;
    float face[FEATURES] = {};
    int overlay[OVERLAYS], overlayColour[OVERLAYS] = {};
    float overlayOpacity[OVERLAYS];
    int cloth[CLOTH_COUNT], clothTex[CLOTH_COUNT] = {}, prop[PROP_COUNT], propTex[PROP_COUNT] = {};
    int cash = 50000, armour = 0, transfer = 10000;
    float px = 0, py = 0, pz = 0, ph = 0;

    // While playing as your character: the story character you left.
    bool active = false;
    Hash storyModel = 0;
    Outfit storyOutfit;
    std::vector<WeaponAmmo> storyWeapons;
    Vec3 storyPos{};
    float storyHeading = 0;
    int storyHealth = 200, storyArmour = 0;
    DWORD lastPersist = 0;

    static const char* modelName(int g) { return g ? "mp_f_freemode_01" : "mp_m_freemode_01"; }
    static bool tinted(int o) { return o == 1 || o == 2 || o == 5 || o == 8 || o == 10; }
    static int tintType(int o) { return o == 5 || o == 8 ? 2 : 1; }

    int me() const { return active ? PLAYER_PED_ID() : 0; }

    // ------------------------------------------------------------ look

    void applyLook(int ped)
    {
        SET_PED_HEAD_BLEND_DATA(ped, mother, father, 0, mother, father, 0, shapeMix, skinMix, 0.0f, FALSE);
        for (int i = 0; i < FEATURES; ++i) SET_PED_MICRO_MORPH(ped, i, face[i]);
        for (int o = 0; o < OVERLAYS; ++o)
        {
            SET_PED_HEAD_OVERLAY(ped, o, overlay[o] < 0 ? 255 : overlay[o], overlayOpacity[o]);
            if (tinted(o)) SET_PED_HEAD_OVERLAY_TINT(ped, o, tintType(o), overlayColour[o], overlayColour[o]);
        }
        SET_PED_COMPONENT_VARIATION(ped, 2, hair, 0, 0);
        SET_PED_HAIR_TINT(ped, hairColour, hairHighlight);
        SET_HEAD_BLEND_EYE_COLOR(ped, eyes);
        for (int i = 0; i < CLOTH_COUNT; ++i)
            if (cloth[i] >= 0) SET_PED_COMPONENT_VARIATION(ped, CLOTH_IDS[i], cloth[i], clothTex[i], 0);
        for (int i = 0; i < PROP_COUNT; ++i)
        {
            if (prop[i] < 0) CLEAR_PED_PROP(ped, PROP_IDS[i], 0);
            else SET_PED_PROP_INDEX(ped, PROP_IDS[i], prop[i], propTex[i], TRUE, 0);
        }
    }

    void restyle() { if (int ped = me()) applyLook(ped); }

    // Menu numbers run 0..999 (or -1..999); wrap them to what this body actually has.
    static void wrap(int& v, int count, int low, int top)
    {
        if (count <= 0 || v < count) return;
        v = v == top ? count - 1 : low;
    }

    void fixHair()
    {
        if (int ped = me()) wrap(hair, GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped, 2), 0, MAX_DRAW);
        restyle();
    }

    void fixCloth(int i, bool drawableChanged)
    {
        if (drawableChanged) clothTex[i] = 0;
        if (int ped = me())
        {
            wrap(cloth[i], GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped, CLOTH_IDS[i]), -1, MAX_DRAW);
            if (cloth[i] >= 0) wrap(clothTex[i], GET_NUMBER_OF_PED_TEXTURE_VARIATIONS(ped, CLOTH_IDS[i], cloth[i]), 0, MAX_TEX);
            if (cloth[i] < 0) SET_PED_DEFAULT_COMPONENT_VARIATION(ped);
        }
        restyle();
    }

    void fixProp(int i, bool drawableChanged)
    {
        if (drawableChanged) propTex[i] = 0;
        if (int ped = me())
        {
            wrap(prop[i], GET_NUMBER_OF_PED_PROP_DRAWABLE_VARIATIONS(ped, PROP_IDS[i]), -1, MAX_DRAW);
            if (prop[i] >= 0) wrap(propTex[i], GET_NUMBER_OF_PED_PROP_TEXTURE_VARIATIONS(ped, PROP_IDS[i], prop[i]), 0, MAX_TEX);
        }
        restyle();
    }

    static float rnd(float lo, float hi) { return lo + (hi - lo) * (float)std::rand() / RAND_MAX; }

    void randomFace()
    {
        mother = 21 + std::rand() % 21;
        father = std::rand() % 21;
        shapeMix = std::round(rnd(0, 1) * 10) / 10;
        skinMix = std::round(rnd(0, 1) * 10) / 10;
        for (float& f : face) f = std::round(rnd(-0.5f, 0.5f) * 10) / 10;
        eyes = std::rand() % 8;
        hairColour = std::rand() % 20;
        hairHighlight = hairColour;
        hair = std::rand() % 30;
        overlay[1] = gender == 0 && std::rand() % 2 ? std::rand() % 20 : -1;
        overlayColour[1] = overlayColour[2] = hairColour;
        fixHair();
    }

    void randomOutfit()
    {
        int ped = me();
        if (!ped) { notify("Switch to your character first, so the outfit fits the body."); return; }
        for (int i = 0; i < CLOTH_COUNT; ++i)
        {
            int c = CLOTH_IDS[i];
            if (c == 1 || c == 5) { cloth[i] = -1; continue; }  // no mask or bag
            int n = GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped, c);
            cloth[i] = n > 0 ? std::rand() % n : -1;
            int t = cloth[i] >= 0 ? GET_NUMBER_OF_PED_TEXTURE_VARIATIONS(ped, c, cloth[i]) : 0;
            clothTex[i] = t > 0 ? std::rand() % t : 0;
        }
        SET_PED_DEFAULT_COMPONENT_VARIATION(ped);
        restyle();
    }

    // ------------------------------------------------------------ switching

    void persist()
    {
        auto put = [this](const char* k, const std::string& v) { WritePrivateProfileStringA(id(), k, v.c_str(), g_mod.ini.c_str()); };
        char buf[32];
        put("Cash", std::to_string(cash));
        put("Weapons", weaponsRaw);
        put("Armour", std::to_string(armour));
        put("HasPosition", hasPos ? "true" : "false");
        for (auto kv : { std::make_pair("X", px), std::make_pair("Y", py), std::make_pair("Z", pz), std::make_pair("Heading", ph) })
        {
            std::snprintf(buf, sizeof(buf), "%.2f", kv.second);
            put(kv.first, buf);
        }
        put("Created", "true");
    }

    void remember()
    {
        int ped = me();
        if (!ped) return;
        Vec3 p = toVec(GET_ENTITY_COORDS(ped, TRUE));
        px = p.x; py = p.y; pz = p.z; ph = GET_ENTITY_HEADING(ped);
        hasPos = true;
        weaponsRaw = encodeWeapons(collectWeapons(ped));
        armour = GET_PED_ARMOUR(ped);
        persist();
    }

    bool readyToSwitch()
    {
        int ped = PLAYER_PED_ID();
        if (IS_CUTSCENE_PLAYING() || IS_PLAYER_SWITCH_IN_PROGRESS() || IS_PED_DEAD_OR_DYING(ped, TRUE))
        {
            notify("Can't switch characters right now.");
            return false;
        }
        if (GET_MISSION_FLAG()) { notify("Finish (or fail) the story mission first."); return false; }
        return true;
    }

    // Changes the player's body, keeping weapons, and dresses it.
    bool setBody(Hash model)
    {
        if (!requestModel(model, 5000)) return false;
        SET_PLAYER_MODEL(PLAYER_ID(), model);
        SET_MODEL_AS_NO_LONGER_NEEDED(model);
        int ped = PLAYER_PED_ID();
        SET_PED_DEFAULT_COMPONENT_VARIATION(ped);
        return GET_ENTITY_MODEL(ped) == model;
    }

    void becomeMe()
    {
        if (active) { notify("You're already playing as " + name + "."); return; }
        if (!readyToSwitch()) return;
        Hash model = joaat(modelName(gender));
        if (!IS_MODEL_IN_CDIMAGE(model)) { notify("~r~The online character model is missing from this game."); return; }

        int ped = PLAYER_PED_ID();
        money::currentStory();  // note whose wallet we're leaving
        storyModel = GET_ENTITY_MODEL(ped);
        storyOutfit.capture(ped);
        storyWeapons = collectWeapons(ped);
        storyPos = toVec(GET_ENTITY_COORDS(ped, TRUE));
        storyHeading = GET_ENTITY_HEADING(ped);
        storyHealth = GET_ENTITY_HEALTH(ped);
        storyArmour = GET_PED_ARMOUR(ped);

        fadeOut(600);
        if (!setBody(model)) { DO_SCREEN_FADE_IN(300); notify("~r~Couldn't load your character."); return; }
        ped = PLAYER_PED_ID();
        active = true;
        applyLook(ped);
        REMOVE_ALL_PED_WEAPONS(ped, TRUE);
        if (!created)
        {
            GIVE_WEAPON_TO_PED(ped, joaat("WEAPON_PISTOL"), 120, FALSE, FALSE);
            GIVE_WEAPON_TO_PED(ped, joaat("WEAPON_KNIFE"), 1, FALSE, FALSE);
            created = true;
        }
        else giveWeapons(ped, decodeWeapons(weaponsRaw));
        if (hasPos) teleportPlayer(px, py, pz, ph);
        SET_ENTITY_HEALTH(ped, GET_ENTITY_MAX_HEALTH(ped), 0, 0);
        SET_PED_ARMOUR(ped, armour);
        money::customWallet = &cash;
        money::customName = name;
        money::changedAt = GetTickCount();
        remember();
        DO_SCREEN_FADE_IN(800);
        notify("Now playing as ~b~" + name + "~s~. Switch back from F7 > Online: My Character.");
    }

    // stayHere: keep the current spot (a story mission is starting here).
    void becomeStory(bool stayHere)
    {
        if (!active) return;
        remember();
        if (!stayHere) fadeOut(600);
        Hash back = storyModel ? storyModel : joaat("player_zero");
        float hereHeading = GET_ENTITY_HEADING(PLAYER_PED_ID());
        money::customWallet = nullptr;
        active = false;
        if (setBody(back))
        {
            int ped = PLAYER_PED_ID();
            storyOutfit.apply(ped);
            REMOVE_ALL_PED_WEAPONS(ped, TRUE);
            giveWeapons(ped, storyWeapons);
            if (stayHere) SET_ENTITY_HEADING(ped, hereHeading);
            else teleportPlayer(storyPos.x, storyPos.y, storyPos.z, storyHeading);
            SET_ENTITY_HEALTH(ped, std::max(storyHealth, 101), 0, 0);
            SET_PED_ARMOUR(ped, storyArmour);
        }
        if (!stayHere) DO_SCREEN_FADE_IN(800);
        money::changedAt = GetTickCount();
    }

    void regender()
    {
        for (int i = 0; i < CLOTH_COUNT; ++i) { cloth[i] = -1; clothTex[i] = 0; }
        for (int i = 0; i < PROP_COUNT; ++i) { prop[i] = -1; propTex[i] = 0; }
        if (gender == 1) overlay[1] = -1;
        if (!active) return;
        std::vector<WeaponAmmo> w = collectWeapons(PLAYER_PED_ID());
        if (setBody(joaat(modelName(gender))))
        {
            int ped = PLAYER_PED_ID();
            applyLook(ped);
            giveWeapons(ped, w);
        }
    }

    void moveMoney(bool toMe)
    {
        if (active) { notify("Switch to a story character to move money between wallets."); return; }
        if (toMe)
        {
            if (!money::spend(transfer, "that transfer")) return;
            cash += transfer;
        }
        else
        {
            int n = std::min(cash, transfer);
            cash -= n;
            money::add(n);
        }
        persist();
        notify(name + ": " + dollars(cash) + "   " + money::owner() + ": " + dollars(money::get()));
    }

    void drawCash()
    {
        SET_TEXT_FONT(7);
        SET_TEXT_SCALE(0.0f, 0.55f);
        SET_TEXT_COLOUR(114, 204, 114, 255);
        SET_TEXT_JUSTIFICATION(2);
        SET_TEXT_WRAP(0.0f, 0.985f);
        SET_TEXT_OUTLINE();
        BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
        ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(dollars(cash).c_str());
        END_TEXT_COMMAND_DISPLAY_TEXT(0.0f, 0.035f, 0);
    }

public:
    MyCharacter()
    {
        for (int o = 0; o < OVERLAYS; ++o) { overlay[o] = -1; overlayOpacity[o] = 1.0f; }
        overlay[2] = 0;  // eyebrows
        for (int i = 0; i < CLOTH_COUNT; ++i) cloth[i] = -1;
        for (int i = 0; i < PROP_COUNT; ++i) prop[i] = -1;
    }

    const char* id() const override { return "MyCharacter"; }
    const char* title() const override { return "Online: My Character (4th slot)"; }
    const char* description() const override { return "Your own created character as a fourth playable character."; }

    void load() override
    {
        const char* s = id();
        bindString(s, "Name", &name, "Me");
        bindInt(s, "Gender", &gender, 0);
        bindInt(s, "Mother", &mother, 21);
        bindInt(s, "Father", &father, 0);
        bindFloat(s, "Resemblance", &shapeMix, 0.5f);
        bindFloat(s, "SkinTone", &skinMix, 0.5f);
        bindInt(s, "EyeColour", &eyes, 0);
        bindInt(s, "Hair", &hair, 4);
        bindInt(s, "HairColour", &hairColour, 2);
        bindInt(s, "HairHighlight", &hairHighlight, 2);
        for (int i = 0; i < FEATURES; ++i) bindFloat(s, ("Face" + std::to_string(i)).c_str(), &face[i], 0.0f);
        for (int o = 0; o < OVERLAYS; ++o)
        {
            std::string n = std::to_string(o);
            bindInt(s, ("Overlay" + n).c_str(), &overlay[o], overlay[o]);
            bindFloat(s, ("OverlayOpacity" + n).c_str(), &overlayOpacity[o], 1.0f);
            bindInt(s, ("OverlayColour" + n).c_str(), &overlayColour[o], 0);
        }
        for (int i = 0; i < CLOTH_COUNT; ++i)
        {
            std::string n = std::to_string(CLOTH_IDS[i]);
            bindInt(s, ("Clothes" + n).c_str(), &cloth[i], -1);
            bindInt(s, ("ClothesTexture" + n).c_str(), &clothTex[i], 0);
        }
        for (int i = 0; i < PROP_COUNT; ++i)
        {
            std::string n = std::to_string(PROP_IDS[i]);
            bindInt(s, ("Prop" + n).c_str(), &prop[i], -1);
            bindInt(s, ("PropTexture" + n).c_str(), &propTex[i], 0);
        }
        bindInt(s, "Cash", &cash, 50000);
        bindString(s, "Weapons", &weaponsRaw, "");
        bindInt(s, "Armour", &armour, 0);
        bindBool(s, "HasPosition", &hasPos, false);
        bindFloat(s, "X", &px, 0.0f);
        bindFloat(s, "Y", &py, 0.0f);
        bindFloat(s, "Z", &pz, 0.0f);
        bindFloat(s, "Heading", &ph, 0.0f);
        bindBool(s, "Created", &created, false);
        bindBool(s, "SwitchBackForMissions", &autoBack, true);
        gender = gender ? 1 : 0;
    }

    void buildMenu(Menu& m) override
    {
        m.action("Switch to my character", [this] { becomeMe(); }, "Fades out and swaps you into your own character.");
        m.action("Switch back to the story", [this] {
            if (!active) { notify("You're already a story character."); return; }
            if (readyToSwitch()) becomeStory(false);
        }, "Back to Michael, Franklin or Trevor, wherever you left him.");
        m.text("Name", &name, 20, [this] { if (name.empty()) name = "Me"; if (active) money::customName = name; });
        m.action("Check my cash", [this] { notify(name + " has ~g~" + dollars(cash) + "~s~."); });

        Menu& wallet = m.submenu("Move money", "Move cash between your character and the story character you're playing.");
        wallet.number("Amount", &transfer, 1000, 1000000, 1000);
        wallet.action("Story character -> my character", [this] { moveMoney(true); });
        wallet.action("My character -> story character", [this] { moveMoney(false); });

        auto look = [this] { restyle(); };
        Menu& heritage = m.submenu("Heritage", "Parents, resemblance, skin tone and eyes.");
        heritage.list("Body", &gender, { "Male", "Female" }, [this] { regender(); });
        heritage.number("Mum", &mother, 0, 45, 1, look, "Online's parent faces (0-45).");
        heritage.number("Dad", &father, 0, 45, 1, look);
        heritage.number("Resemblance (mum -> dad)", &shapeMix, 0.0f, 1.0f, 0.05f, look);
        heritage.number("Skin tone (mum -> dad)", &skinMix, 0.0f, 1.0f, 0.05f, look);
        heritage.number("Eye colour", &eyes, 0, 31, 1, look);
        heritage.action("Randomize face", [this] { randomFace(); });

        static const char* const FEATURE_NAMES[FEATURES] = {
            "Nose width", "Nose peak height", "Nose peak length", "Nose bone height", "Nose peak lowering",
            "Nose bone twist", "Brow height", "Brow depth", "Cheekbone height", "Cheekbone width", "Cheek width",
            "Eye opening", "Lip thickness", "Jaw width", "Jaw shape", "Chin height", "Chin depth", "Chin width",
            "Chin hole", "Neck thickness",
        };
        Menu& features = m.submenu("Face shape", "Fine-tune the face (-1 to 1).");
        for (int i = 0; i < FEATURES; ++i) features.number(FEATURE_NAMES[i], &face[i], -1.0f, 1.0f, 0.1f, look);

        static const char* const OVERLAY_NAMES[OVERLAYS] = {
            "Blemishes", "Facial hair", "Eyebrows", "Ageing", "Makeup", "Blush", "Complexion", "Sun damage",
            "Lipstick", "Freckles", "Chest hair", "Body blemishes", "More body blemishes",
        };
        static const int OVERLAY_MAX[OVERLAYS] = { 23, 28, 33, 14, 74, 6, 11, 10, 9, 17, 16, 11, 1 };
        Menu& hairMenu = m.submenu("Hair & makeup", "Hair, beard, brows, makeup and skin details.");
        hairMenu.number("Hair style", &hair, 0, MAX_DRAW, 1, [this] { fixHair(); });
        hairMenu.number("Hair colour", &hairColour, 0, 63, 1, look);
        hairMenu.number("Hair highlight", &hairHighlight, 0, 63, 1, look);
        for (int o = 0; o < OVERLAYS; ++o)
        {
            hairMenu.number(OVERLAY_NAMES[o], &overlay[o], -1, OVERLAY_MAX[o], 1, look, "-1 = none.");
            hairMenu.number(std::string(OVERLAY_NAMES[o]) + " opacity", &overlayOpacity[o], 0.0f, 1.0f, 0.1f, look);
            if (tinted(o)) hairMenu.number(std::string(OVERLAY_NAMES[o]) + " colour", &overlayColour[o], 0, 63, 1, look);
        }

        static const char* const CLOTH_NAMES[CLOTH_COUNT] = { "Top", "Undershirt", "Arms / gloves", "Legs", "Shoes",
                                                              "Accessory", "Bag", "Mask" };
        static const char* const PROP_NAMES[PROP_COUNT] = { "Hat", "Glasses", "Earrings", "Watch", "Bracelet" };
        Menu& clothes = m.submenu("Clothes", "Switch to your character first to see what you're picking.");
        for (int i = 0; i < CLOTH_COUNT; ++i)
        {
            clothes.number(CLOTH_NAMES[i], &cloth[i], -1, MAX_DRAW, 1, [this, i] { fixCloth(i, true); }, "-1 = default.");
            clothes.number(std::string(CLOTH_NAMES[i]) + " style", &clothTex[i], 0, MAX_TEX, 1, [this, i] { fixCloth(i, false); });
        }
        for (int i = 0; i < PROP_COUNT; ++i)
        {
            clothes.number(PROP_NAMES[i], &prop[i], -1, MAX_DRAW, 1, [this, i] { fixProp(i, true); }, "-1 = none.");
            clothes.number(std::string(PROP_NAMES[i]) + " style", &propTex[i], 0, MAX_TEX, 1, [this, i] { fixProp(i, false); });
        }
        clothes.action("Random outfit", [this] { randomOutfit(); });

        m.toggle("Switch back for story missions", &autoBack, {},
                 "If a story mission starts while you're your character, you become the story character on the spot.");
        m.action("Forget where my character was", [this] { hasPos = false; persist(); },
                 "Next time you switch, your character appears where you are.");
    }

    void tick() override
    {
        if (!active) return;
        int ped = PLAYER_PED_ID();
        Hash model = GET_ENTITY_MODEL(ped);
        if (model != joaat("mp_m_freemode_01") && model != joaat("mp_f_freemode_01"))
        {
            // The game (or another mod) changed the body: you're a story character again.
            active = false;
            money::customWallet = nullptr;
            return;
        }
        if (autoBack && GET_MISSION_FLAG() && !IS_PED_DEAD_OR_DYING(ped, TRUE))
        {
            notify("A story mission started: switching back.");
            becomeStory(true);
            return;
        }
        DISABLE_CONTROL_ACTION(0, 19, TRUE);  // the story character wheel
        for (int c = 166; c <= 169; ++c) DISABLE_CONTROL_ACTION(0, c, TRUE);  // character quick-switch keys

        // The HUD's cash belongs to the story characters; show our wallet instead.
        HIDE_HUD_COMPONENT_THIS_FRAME(3);
        HIDE_HUD_COMPONENT_THIS_FRAME(4);
        if ((int)(GetTickCount() - money::changedAt) < 6000 || IS_DISABLED_CONTROL_PRESSED(0, 37) || IS_CONTROL_PRESSED(0, 20))
            drawCash();

        if ((int)(GetTickCount() - lastPersist) > 30000)
        {
            lastPersist = GetTickCount();
            if (!IS_PED_DEAD_OR_DYING(ped, TRUE)) remember();
        }
    }
};

REGISTER_MODULE(MyCharacter)
