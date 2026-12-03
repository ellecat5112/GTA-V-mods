// OgreMichael - Michael becomes an ogre stand-in, and in cutscenes the ogre hides the real
// Michael, takes his spot and dances like he wandered in from the wrong movie.
// Needs ScriptHookVDotNet 3. C# 5 syntax on purpose so every SHVDN compiler can build it.

using System;
using System.Collections.Generic;
using System.IO;
using System.Windows.Forms;
using GTA;
using GTA.Math;
using GTA.Native;

public class OgreMichael : Script
{
    const string DanceDict = "missfbi3_sniping";
    const string DanceAnim = "dance_m_default";

    bool on = true;
    Keys toggleKey;
    string ogreModelName;
    bool swapPlayer, restoreOnMission, cutsceneCrasher, photobomb;
    bool michaelIsOgre;
    Ped cutsceneOgre;
    Entity cutsceneMichael;
    int nextMichaelSearch;

    public OgreMichael()
    {
        ScriptSettings ini = ScriptSettings.Load(Path.Combine(BaseDirectory, "OgreMichael.ini"));
        on               = ini.GetValue("Settings", "Enabled", true);
        toggleKey        = ini.GetValue("Settings", "ToggleKey", Keys.F9);
        ogreModelName    = ini.GetValue("Settings", "OgreModel", "ig_orleans");
        swapPlayer       = ini.GetValue("Settings", "SwapPlayerModel", true);
        restoreOnMission = ini.GetValue("Settings", "RestoreDuringMissions", true);
        cutsceneCrasher  = ini.GetValue("Settings", "CutsceneCrasher", true);
        photobomb        = ini.GetValue("Settings", "PhotobombOtherCutscenes", true);

        Tick += OnTick;
        KeyDown += OnKeyDown;
        Aborted += delegate { CleanupCutscene(); };
    }

    void OnKeyDown(object sender, KeyEventArgs e)
    {
        if (e.KeyCode != toggleKey) return;
        on = !on;
        if (!on)
        {
            CleanupCutscene();
            RestoreMichael();
        }
        GTA.UI.Notification.Show("Ogre Michael " + (on ? "~g~ON" : "~r~OFF"));
    }

    void OnTick(object sender, EventArgs e)
    {
        if (!on) return;
        Ped me = Game.Player.Character;
        if (me == null || !me.Exists()) return;
        TickPlayer(me);
        TickCutscene();
    }

    static bool IsModel(Ped p, PedHash h) { return p.Model.Hash == new Model(h).Hash; }

    static bool OnMission() { return Function.Call<bool>(Hash.GET_MISSION_FLAG); }

    // ------------------------------------------------------------ player model

    void TickPlayer(Ped me)
    {
        if (!swapPlayer) return;
        if (IsModel(me, PedHash.Franklin) || IsModel(me, PedHash.Trevor)) { michaelIsOgre = false; return; }

        bool busy = me.IsDead || Function.Call<bool>(Hash.IS_CUTSCENE_PLAYING)
                    || Function.Call<bool>(Hash.IS_PLAYER_SWITCH_IN_PROGRESS);
        if (busy) return;

        Model ogre = new Model(ogreModelName);
        if (IsModel(me, PedHash.Michael) && !(restoreOnMission && OnMission()))
        {
            if (ChangePlayerModel(ogre)) michaelIsOgre = true;
        }
        else if (michaelIsOgre && me.Model.Hash == ogre.Hash && restoreOnMission && OnMission())
        {
            // Story missions check that you're really Michael, so hand his body back.
            RestoreMichael();
            michaelIsOgre = true; // turn back into the ogre once the mission ends
        }
    }

    void RestoreMichael()
    {
        Ped me = Game.Player.Character;
        if (michaelIsOgre && me != null && me.Exists() && me.Model.Hash == new Model(ogreModelName).Hash)
        {
            if (ChangePlayerModel(new Model(PedHash.Michael)))
                Function.Call(Hash.SET_PED_DEFAULT_COMPONENT_VARIATION, Game.Player.Character);
        }
        michaelIsOgre = false;
    }

    bool ChangePlayerModel(Model model)
    {
        if (!model.IsInCdImage || !model.Request(2000))
        {
            swapPlayer = false;
            GTA.UI.Notification.Show("OgreMichael: can't load ped model '" + ogreModelName + "'. Check OgreModel in the .ini.");
            return false;
        }

        // Changing model wipes weapons, so remember them.
        Ped old = Game.Player.Character;
        var weapons = new List<KeyValuePair<WeaponHash, int>>();
        foreach (WeaponHash w in Enum.GetValues(typeof(WeaponHash)))
        {
            if (w == WeaponHash.Unarmed) continue;
            if (old.Weapons.HasWeapon(w)) weapons.Add(new KeyValuePair<WeaponHash, int>(w, old.Weapons[w].Ammo));
        }

        bool ok = Game.Player.ChangeModel(model);
        model.MarkAsNoLongerNeeded();
        if (!ok) return false;

        Ped now = Game.Player.Character;
        foreach (var kv in weapons) now.Weapons.Give(kv.Key, kv.Value, false, true);
        return true;
    }

    // ------------------------------------------------------------ cutscenes

    void TickCutscene()
    {
        if (!cutsceneCrasher || !Function.Call<bool>(Hash.IS_CUTSCENE_PLAYING)) { CleanupCutscene(); return; }

        if ((cutsceneMichael == null || !cutsceneMichael.Exists()) && Game.GameTime >= nextMichaelSearch)
        {
            nextMichaelSearch = Game.GameTime + 500;
            cutsceneMichael = FindCutsceneMichael();
        }
        bool haveMichael = cutsceneMichael != null && cutsceneMichael.Exists();
        if (!haveMichael && !photobomb) return;

        if (cutsceneOgre == null || !cutsceneOgre.Exists())
        {
            Model ogre = new Model(ogreModelName);
            if (!ogre.IsInCdImage || !ogre.Request(1000)) return;
            cutsceneOgre = World.CreatePed(ogre, CameraPosition() + new Vector3(0f, 0f, -20f));
            ogre.MarkAsNoLongerNeeded();
            if (cutsceneOgre == null) return;
            cutsceneOgre.BlockPermanentEvents = true;
            cutsceneOgre.IsInvincible = true;
            Function.Call(Hash.FREEZE_ENTITY_POSITION, cutsceneOgre, true);
            Function.Call(Hash.SET_ENTITY_COLLISION, cutsceneOgre, false, false);
            if (!haveMichael) PlaceInFrontOfCamera();
        }

        if (haveMichael)
        {
            cutsceneMichael.IsVisible = false;
            Vector3 p = cutsceneMichael.Position;
            Function.Call(Hash.SET_ENTITY_COORDS_NO_OFFSET, cutsceneOgre, p.X, p.Y, p.Z, false, false, false);
            cutsceneOgre.Heading = cutsceneMichael.Heading;
        }
        else if (!Function.Call<bool>(Hash.IS_ENTITY_ON_SCREEN, cutsceneOgre))
        {
            PlaceInFrontOfCamera(); // camera cut away: wander into the new shot
        }

        KeepDancing(cutsceneOgre);
    }

    static Entity FindCutsceneMichael()
    {
        int michaelHash = new Model(PedHash.Michael).Hash;
        string[] names = { "Michael", "MICHAEL", "michael" };
        foreach (string n in names)
        {
            int h = Function.Call<int>(Hash.GET_ENTITY_INDEX_OF_CUTSCENE_ENTITY, n, michaelHash);
            if (h == 0) h = Function.Call<int>(Hash.GET_ENTITY_INDEX_OF_CUTSCENE_ENTITY, n, 0);
            if (h != 0)
            {
                Entity ent = Entity.FromHandle(h);
                if (ent != null && ent.Exists()) return ent;
            }
        }
        return null;
    }

    static Vector3 CameraPosition() { return Function.Call<Vector3>(Hash.GET_FINAL_RENDERED_CAM_COORD); }

    void PlaceInFrontOfCamera()
    {
        Vector3 cam = CameraPosition();
        Vector3 rot = Function.Call<Vector3>(Hash.GET_FINAL_RENDERED_CAM_ROT, 2);
        double yaw = rot.Z * Math.PI / 180.0;
        Vector3 pos = cam + new Vector3((float)-Math.Sin(yaw), (float)Math.Cos(yaw), 0f) * 3.5f;

        float ground = World.GetGroundHeight(pos);
        pos.Z = ground > 0f ? ground + 1.0f : cam.Z - 0.6f;

        Function.Call(Hash.SET_ENTITY_COORDS_NO_OFFSET, cutsceneOgre, pos.X, pos.Y, pos.Z, false, false, false);
        cutsceneOgre.Heading = (float)(Math.Atan2(-(cam.X - pos.X), cam.Y - pos.Y) * 180.0 / Math.PI);
    }

    static void KeepDancing(Ped ped)
    {
        if (Function.Call<bool>(Hash.IS_ENTITY_PLAYING_ANIM, ped, DanceDict, DanceAnim, 3)) return;
        Function.Call(Hash.REQUEST_ANIM_DICT, DanceDict);
        if (!Function.Call<bool>(Hash.HAS_ANIM_DICT_LOADED, DanceDict)) return;
        Function.Call(Hash.TASK_PLAY_ANIM, ped, DanceDict, DanceAnim, 8f, -8f, -1, 1, 0f, false, false, false);
    }

    void CleanupCutscene()
    {
        if (cutsceneOgre != null && cutsceneOgre.Exists()) cutsceneOgre.Delete();
        cutsceneOgre = null;
        if (cutsceneMichael != null && cutsceneMichael.Exists()) cutsceneMichael.IsVisible = true;
        cutsceneMichael = null;
    }
}
