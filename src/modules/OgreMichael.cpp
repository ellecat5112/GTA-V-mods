// Michael: Ogre - Michael becomes an ogre stand-in, and in cutscenes the ogre hides the real
// Michael, takes his spot and dances like he wandered in from the wrong movie.
#include "../common/module.h"
#include "../common/player.h"


class OgreMichael : public Module
{
    const char* DANCE_DICT = "missfbi3_sniping";
    const char* DANCE_ANIM = "dance_m_default";

    bool on = true, swapPlayer = true, restoreOnMission = true, cutsceneCrasher = true, photobomb = true;
    bool loadFailed = false;
    std::string ogreModelName;
    Hash ogreModel = 0;
    bool michaelIsOgre = false;
    int cutsceneOgre = 0, cutsceneMichael = 0, nextMichaelSearch = 0;

    // ------------------------------------------------------------ player model

    bool changePlayerModel(Hash model)
    {
        if (!requestModel(model, 2000))
        {
            loadFailed = true;
            notify("Ogre Michael: can't load ped model '" + ogreModelName + "'.");
            return false;
        }

        // Changing model wipes weapons, so remember them.
        std::vector<WeaponAmmo> weapons = collectWeapons(PLAYER_PED_ID());
        SET_PLAYER_MODEL(PLAYER_ID(), model);
        SET_MODEL_AS_NO_LONGER_NEEDED(model);

        int now = PLAYER_PED_ID();
        SET_PED_DEFAULT_COMPONENT_VARIATION(now);
        giveWeapons(now, weapons);
        return GET_ENTITY_MODEL(now) == model;
    }

    void restoreMichael()
    {
        int me = PLAYER_PED_ID();
        if (michaelIsOgre && exists(me) && GET_ENTITY_MODEL(me) == ogreModel) changePlayerModel(joaat("player_zero"));
        michaelIsOgre = false;
    }

    void tickPlayer(int me)
    {
        if (!swapPlayer || loadFailed) return;
        if (isPlayerModel(me, "player_one") || isPlayerModel(me, "player_two")) { michaelIsOgre = false; return; }
        if (IS_PED_DEAD_OR_DYING(me, TRUE) || IS_CUTSCENE_PLAYING() || IS_PLAYER_SWITCH_IN_PROGRESS()) return;

        bool onMission = GET_MISSION_FLAG();
        if (isPlayerModel(me, "player_zero") && !(restoreOnMission && onMission))
        {
            if (changePlayerModel(ogreModel)) michaelIsOgre = true;
        }
        else if (michaelIsOgre && GET_ENTITY_MODEL(me) == ogreModel && restoreOnMission && onMission)
        {
            // Story missions check that you're really Michael, so hand his body back.
            // He turns back into the ogre once the mission ends.
            restoreMichael();
        }
    }

    // ------------------------------------------------------------ cutscenes

    void cleanupCutscene()
    {
        deleteEntity(cutsceneOgre);
        if (exists(cutsceneMichael)) SET_ENTITY_VISIBLE(cutsceneMichael, TRUE, FALSE);
        cutsceneMichael = 0;
    }

    static int findCutsceneMichael()
    {
        Hash michael = joaat("player_zero");
        const char* names[] = { "Michael", "MICHAEL", "michael" };
        for (const char* n : names)
        {
            int h = GET_ENTITY_INDEX_OF_CUTSCENE_ENTITY(n, michael);
            if (!h) h = GET_ENTITY_INDEX_OF_CUTSCENE_ENTITY(n, 0);
            if (exists(h)) return h;
        }
        return 0;
    }

    void placeInFrontOfCamera()
    {
        Vec3 cam = toVec(GET_FINAL_RENDERED_CAM_COORD());
        Vec3 rot = toVec(GET_FINAL_RENDERED_CAM_ROT(2));
        double yaw = rot.z * 3.14159265358979 / 180.0;
        Vec3 pos{ cam.x - (float)std::sin(yaw) * 3.5f, cam.y + (float)std::cos(yaw) * 3.5f, cam.z };

        float ground = 0.0f;
        if (GET_GROUND_Z_FOR_3D_COORD(pos.x, pos.y, pos.z + 2.0f, &ground, FALSE, FALSE) && ground > 0.0f)
            pos.z = ground + 1.0f;
        else
            pos.z = cam.z - 0.6f;

        SET_ENTITY_COORDS_NO_OFFSET(cutsceneOgre, pos.x, pos.y, pos.z, FALSE, FALSE, FALSE);
        SET_ENTITY_HEADING(cutsceneOgre, (float)(std::atan2(-(cam.x - pos.x), cam.y - pos.y) * 180.0 / 3.14159265358979));
    }

    void keepDancing(int ped)
    {
        if (IS_ENTITY_PLAYING_ANIM(ped, DANCE_DICT, DANCE_ANIM, 3)) return;
        REQUEST_ANIM_DICT(DANCE_DICT);
        if (!HAS_ANIM_DICT_LOADED(DANCE_DICT)) return;
        TASK_PLAY_ANIM(ped, DANCE_DICT, DANCE_ANIM, 8.0f, -8.0f, -1, 1, 0.0f, FALSE, FALSE, FALSE);
    }

    void tickCutscene()
    {
        if (!cutsceneCrasher || loadFailed || !IS_CUTSCENE_PLAYING()) { cleanupCutscene(); return; }

        if (!exists(cutsceneMichael) && GET_GAME_TIMER() >= nextMichaelSearch)
        {
            nextMichaelSearch = GET_GAME_TIMER() + 500;
            cutsceneMichael = findCutsceneMichael();
        }
        bool haveMichael = exists(cutsceneMichael);
        if (!haveMichael && !photobomb) { deleteEntity(cutsceneOgre); return; }

        if (!exists(cutsceneOgre))
        {
            if (!requestModel(ogreModel, 1000)) return;
            Vec3 cam = toVec(GET_FINAL_RENDERED_CAM_COORD());
            cutsceneOgre = CREATE_PED(26, ogreModel, cam.x, cam.y, cam.z - 20.0f, 0.0f, FALSE, TRUE);
            SET_MODEL_AS_NO_LONGER_NEEDED(ogreModel);
            if (!exists(cutsceneOgre)) return;
            SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(cutsceneOgre, TRUE);
            SET_ENTITY_INVINCIBLE(cutsceneOgre, TRUE, FALSE);
            FREEZE_ENTITY_POSITION(cutsceneOgre, TRUE);
            SET_ENTITY_COLLISION(cutsceneOgre, FALSE, FALSE);
            if (!haveMichael) placeInFrontOfCamera();
        }

        if (haveMichael)
        {
            SET_ENTITY_VISIBLE(cutsceneMichael, FALSE, FALSE);
            Vec3 p = toVec(GET_ENTITY_COORDS(cutsceneMichael, FALSE));
            SET_ENTITY_COORDS_NO_OFFSET(cutsceneOgre, p.x, p.y, p.z, FALSE, FALSE, FALSE);
            SET_ENTITY_HEADING(cutsceneOgre, GET_ENTITY_HEADING(cutsceneMichael));
        }
        else if (!IS_ENTITY_ON_SCREEN(cutsceneOgre))
        {
            placeInFrontOfCamera(); // camera cut away: wander into the new shot
        }

        keepDancing(cutsceneOgre);
    }

    void setEnabled(bool value)
    {
        on = value;
        if (!on)
        {
            cleanupCutscene();
            restoreMichael();
        }
    }

public:
    const char* id() const override { return "Michael"; }
    const char* title() const override { return "Michael: Ogre"; }
    const char* description() const override { return "Michael becomes an ogre who crashes cutscenes."; }

    void load() override
    {
        bindBool("Michael", "Enabled", &on, true);
        bindString("Michael", "OgreModel", &ogreModelName, "ig_orleans");
        bindBool("Michael", "SwapPlayerModel", &swapPlayer, true);
        bindBool("Michael", "RestoreDuringMissions", &restoreOnMission, true);
        bindBool("Michael", "CutsceneCrasher", &cutsceneCrasher, true);
        bindBool("Michael", "PhotobombOtherCutscenes", &photobomb, true);
        ogreModel = joaat(ogreModelName.c_str());
    }

    void buildMenu(Menu& m) override
    {
        m.toggle("Enabled", &on, [this] { setEnabled(on); }, "Turning this off gives Michael his body back.");
        m.text("Ogre model", &ogreModelName, 40, [this] {
            restoreMichael(); // uses the old model, then switch to the new one
            ogreModel = joaat(ogreModelName.c_str());
            loadFailed = false;
            cleanupCutscene();
        }, "Ped model name. ig_orleans = Bigfoot. Use an add-on Shrek ped's name for the real thing.");
        m.toggle("Turn Michael into the ogre", &swapPlayer, [this] { if (!swapPlayer) restoreMichael(); });
        m.toggle("Restore during missions", &restoreOnMission, {}, "Story missions break if Michael isn't Michael.");
        m.toggle("Cutscene crasher", &cutsceneCrasher, {}, "In cutscenes, the ogre takes Michael's place and dances.");
        m.toggle("Photobomb other cutscenes", &photobomb, {}, "If Michael isn't in a cutscene, the ogre shows up anyway.");
    }

    void tick() override
    {
        if (!on) return;
        int me = PLAYER_PED_ID();
        if (!exists(me)) return;
        tickPlayer(me);
        tickCutscene();
    }
};

REGISTER_MODULE(OgreMichael)
