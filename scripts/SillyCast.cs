// SillyCast - a chaotic single-player GTA V mod for ScriptHookVDotNet 3.
//
//  * Trevor:   his voice lines are cut off and replaced by random 8-bit sound effects
//              (any .wav files you put in scripts\SillyCast\TrevorSounds\).
//  * Franklin: wears a pair of round "mouse ears" stuck to his head.
//  * Michael:  becomes an ogre-ish stand-in (configurable model), and during cutscenes an
//              ogre barges in, takes Michael's place and dances like he's in the wrong movie.
//
// Toggle everything on/off in game with the ToggleKey from SillyCast.ini (default F10).
// Written in C# 5 syntax on purpose so every ScriptHookVDotNet compiler can build it.

using System;
using System.Collections.Generic;
using System.IO;
using System.Media;
using System.Windows.Forms;
using GTA;
using GTA.Math;
using GTA.Native;

public class SillyCast : Script
{
    const int SKEL_HEAD = 31086;
    const string DanceDict = "missfbi3_sniping";
    const string DanceAnim = "dance_m_default";

    readonly Random rng = new Random();
    bool masterOn = true;
    Keys toggleKey;

    // ---- Trevor ----
    bool trevorEnabled, replaceSpeech, jumpSounds, shootSounds, hurtSounds;
    int soundCooldownMs;
    readonly List<SoundPlayer> trevorSounds = new List<SoundPlayer>();
    SoundPlayer currentSound;
    int nextSoundTime;
    int lastHealth = -1;
    bool wasJumping;

    // ---- Franklin ----
    bool earsEnabled;
    readonly List<string> earModels = new List<string>();
    Vector3 earOffsetLeft, earOffsetRight, earRotation;
    Prop earLeft, earRight;
    int earsOwnerHandle;
    bool earsFailed;

    // ---- Michael ----
    bool swapPlayer, restoreOnMission, cutsceneCrasher, photobomb;
    string ogreModelName;
    bool michaelIsOgre;
    Ped cutsceneOgre;
    Entity cutsceneMichael;
    int nextMichaelSearch;

    public SillyCast()
    {
        LoadSettings();
        LoadSounds();

        Tick += OnTick;
        KeyDown += OnKeyDown;
        Aborted += delegate { RemoveEars(); CleanupCutscene(); };

        GTA.UI.Notification.Show("~g~SillyCast~s~ loaded. Press ~y~" + toggleKey + "~s~ to toggle the chaos.");
    }

    // ------------------------------------------------------------------ setup

    void LoadSettings()
    {
        ScriptSettings ini = ScriptSettings.Load(Path.Combine(BaseDirectory, "SillyCast.ini"));

        toggleKey = ini.GetValue("General", "ToggleKey", Keys.F10);

        trevorEnabled   = ini.GetValue("Trevor", "Enabled", true);
        replaceSpeech   = ini.GetValue("Trevor", "ReplaceVoiceLines", true);
        jumpSounds      = ini.GetValue("Trevor", "SoundOnJump", true);
        shootSounds     = ini.GetValue("Trevor", "SoundOnShoot", false);
        hurtSounds      = ini.GetValue("Trevor", "SoundOnHurt", true);
        soundCooldownMs = ini.GetValue("Trevor", "CooldownMs", 400);

        earsEnabled = ini.GetValue("Franklin", "Enabled", true);
        string models = ini.GetValue("Franklin", "EarModels", "prop_bowling_ball,prop_beachball_02,prop_roadcone02a");
        foreach (string m in models.Split(','))
            if (m.Trim().Length > 0) earModels.Add(m.Trim());
        earOffsetLeft  = ReadVector(ini, "Franklin", "LeftEarOffset",  new Vector3(0.20f, 0.02f,  0.13f));
        earOffsetRight = ReadVector(ini, "Franklin", "RightEarOffset", new Vector3(0.20f, 0.02f, -0.13f));
        earRotation    = ReadVector(ini, "Franklin", "EarRotation",    new Vector3(0f, 90f, 0f));

        ogreModelName    = ini.GetValue("Michael", "OgreModel", "ig_orleans");
        swapPlayer       = ini.GetValue("Michael", "SwapPlayerModel", true);
        restoreOnMission = ini.GetValue("Michael", "RestoreDuringMissions", true);
        cutsceneCrasher  = ini.GetValue("Michael", "CutsceneCrasher", true);
        photobomb        = ini.GetValue("Michael", "PhotobombOtherCutscenes", true);
    }

    static Vector3 ReadVector(ScriptSettings ini, string section, string key, Vector3 fallback)
    {
        string raw = ini.GetValue(section, key, "");
        string[] p = raw.Split(',');
        float x, y, z;
        var ci = System.Globalization.CultureInfo.InvariantCulture;
        var ns = System.Globalization.NumberStyles.Float;
        if (p.Length == 3 && float.TryParse(p[0].Trim(), ns, ci, out x)
                          && float.TryParse(p[1].Trim(), ns, ci, out y)
                          && float.TryParse(p[2].Trim(), ns, ci, out z))
            return new Vector3(x, y, z);
        return fallback;
    }

    void LoadSounds()
    {
        string dir = Path.Combine(BaseDirectory, Path.Combine("SillyCast", "TrevorSounds"));
        if (!Directory.Exists(dir)) return;
        foreach (string file in Directory.GetFiles(dir, "*.wav"))
        {
            try
            {
                SoundPlayer sp = new SoundPlayer(file);
                sp.Load();
                trevorSounds.Add(sp);
            }
            catch (Exception) { /* skip unreadable files */ }
        }
    }

    // ------------------------------------------------------------------ loop

    void OnKeyDown(object sender, KeyEventArgs e)
    {
        if (e.KeyCode != toggleKey) return;
        masterOn = !masterOn;
        if (!masterOn) CleanupAll();
        GTA.UI.Notification.Show("SillyCast " + (masterOn ? "~g~ON" : "~r~OFF"));
    }

    void OnTick(object sender, EventArgs e)
    {
        if (!masterOn) return;
        Ped me = Game.Player.Character;
        if (me == null || !me.Exists()) return;

        TickTrevor(me);
        TickEars(me);
        TickOgrePlayer(me);
        TickCutscene();
    }

    static bool IsModel(Ped p, PedHash h)
    {
        return p.Model.Hash == new Model(h).Hash;
    }

    // ------------------------------------------------------------------ Trevor

    void TickTrevor(Ped me)
    {
        if (!trevorEnabled || trevorSounds.Count == 0 || !IsModel(me, PedHash.Trevor))
        {
            lastHealth = -1;
            wasJumping = false;
            return;
        }

        // Cut off whatever Trevor was about to say and play a sound effect instead.
        if (replaceSpeech && Function.Call<bool>(Hash.IS_ANY_SPEECH_PLAYING, me))
        {
            Function.Call(Hash.STOP_CURRENT_PLAYING_SPEECH, me);
            Function.Call(Hash.STOP_CURRENT_PLAYING_AMBIENT_SPEECH, me);
            PlayRandomSound(150);
        }

        bool jumping = me.IsJumping;
        if (jumpSounds && jumping && !wasJumping) PlayRandomSound(soundCooldownMs);
        wasJumping = jumping;

        if (shootSounds && me.IsShooting) PlayRandomSound(soundCooldownMs);

        int hp = me.Health;
        if (hurtSounds && lastHealth >= 0 && hp < lastHealth) PlayRandomSound(soundCooldownMs);
        lastHealth = hp;
    }

    void PlayRandomSound(int cooldown)
    {
        if (Game.GameTime < nextSoundTime || Game.IsPaused) return;
        nextSoundTime = Game.GameTime + cooldown;
        if (currentSound != null) currentSound.Stop();
        currentSound = trevorSounds[rng.Next(trevorSounds.Count)];
        currentSound.Play();
    }

    // ------------------------------------------------------------------ Franklin

    void TickEars(Ped me)
    {
        bool want = earsEnabled && !earsFailed && IsModel(me, PedHash.Franklin) && !me.IsDead;
        if (!want)
        {
            RemoveEars();
            return;
        }

        bool attached = earLeft != null && earLeft.Exists() && earRight != null && earRight.Exists()
                        && earsOwnerHandle == me.Handle;
        if (!attached)
        {
            RemoveEars();
            SpawnEars(me);
        }
    }

    void SpawnEars(Ped me)
    {
        Model model = null;
        foreach (string name in earModels)
        {
            Model m = new Model(name);
            if (m.IsInCdImage && m.Request(1000)) { model = m; break; }
        }
        if (model == null)
        {
            earsFailed = true;
            GTA.UI.Notification.Show("SillyCast: none of the EarModels could be loaded. Check SillyCast.ini.");
            return;
        }

        Vector3 spawnAt = me.Position + new Vector3(0f, 0f, 3f);
        earLeft  = World.CreateProp(model, spawnAt, false, false);
        earRight = World.CreateProp(model, spawnAt, false, false);
        model.MarkAsNoLongerNeeded();

        AttachToHead(earLeft, me, earOffsetLeft);
        AttachToHead(earRight, me, earOffsetRight);
        earsOwnerHandle = me.Handle;
    }

    void AttachToHead(Prop prop, Ped ped, Vector3 offset)
    {
        if (prop == null || !prop.Exists()) return;
        int bone = Function.Call<int>(Hash.GET_PED_BONE_INDEX, ped, SKEL_HEAD);
        Function.Call(Hash.SET_ENTITY_COLLISION, prop, false, false);
        Function.Call(Hash.ATTACH_ENTITY_TO_ENTITY, prop, ped, bone,
            offset.X, offset.Y, offset.Z, earRotation.X, earRotation.Y, earRotation.Z,
            false, false, false, false, 2, true);
    }

    void RemoveEars()
    {
        if (earLeft != null && earLeft.Exists()) earLeft.Delete();
        if (earRight != null && earRight.Exists()) earRight.Delete();
        earLeft = earRight = null;
        earsOwnerHandle = 0;
    }

    // ------------------------------------------------------------------ Michael

    bool OnMission()
    {
        return Function.Call<bool>(Hash.GET_MISSION_FLAG);
    }

    void TickOgrePlayer(Ped me)
    {
        if (!swapPlayer) return;

        Model ogre = new Model(ogreModelName);
        bool isMichael = IsModel(me, PedHash.Michael);
        bool isOgre = me.Model.Hash == ogre.Hash;

        if (IsModel(me, PedHash.Franklin) || IsModel(me, PedHash.Trevor))
        {
            michaelIsOgre = false;
            return;
        }

        bool busy = me.IsDead || Function.Call<bool>(Hash.IS_CUTSCENE_PLAYING)
                    || Function.Call<bool>(Hash.IS_PLAYER_SWITCH_IN_PROGRESS);
        if (busy) return;

        if (isMichael && !(restoreOnMission && OnMission()))
        {
            if (ChangePlayerModel(ogre)) michaelIsOgre = true;
        }
        else if (isOgre && michaelIsOgre && restoreOnMission && OnMission())
        {
            // Story missions check that you're really Michael, so hand his body back.
            if (ChangePlayerModel(new Model(PedHash.Michael)))
                Function.Call(Hash.SET_PED_DEFAULT_COMPONENT_VARIATION, Game.Player.Character);
        }
    }

    bool ChangePlayerModel(Model model)
    {
        if (!model.IsInCdImage || !model.Request(2000))
        {
            swapPlayer = false;
            GTA.UI.Notification.Show("SillyCast: can't load ped model '" + ogreModelName + "'. Check OgreModel in SillyCast.ini.");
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

    // ------------------------------------------------------------------ cutscenes

    void TickCutscene()
    {
        if (!cutsceneCrasher || !Function.Call<bool>(Hash.IS_CUTSCENE_PLAYING))
        {
            CleanupCutscene();
            return;
        }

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
            // Hide the real Michael and put the ogre in his spot.
            cutsceneMichael.IsVisible = false;
            Vector3 p = cutsceneMichael.Position;
            Function.Call(Hash.SET_ENTITY_COORDS_NO_OFFSET, cutsceneOgre, p.X, p.Y, p.Z, false, false, false);
            cutsceneOgre.Heading = cutsceneMichael.Heading;
        }
        else if (!Function.Call<bool>(Hash.IS_ENTITY_ON_SCREEN, cutsceneOgre))
        {
            // The camera cut away: wander into the new shot.
            PlaceInFrontOfCamera();
        }

        KeepDancing(cutsceneOgre);
    }

    Entity FindCutsceneMichael()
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

    static Vector3 CameraPosition()
    {
        return Function.Call<Vector3>(Hash.GET_FINAL_RENDERED_CAM_COORD);
    }

    void PlaceInFrontOfCamera()
    {
        Vector3 cam = CameraPosition();
        Vector3 rot = Function.Call<Vector3>(Hash.GET_FINAL_RENDERED_CAM_ROT, 2);
        double yaw = rot.Z * Math.PI / 180.0;
        Vector3 forward = new Vector3((float)-Math.Sin(yaw), (float)Math.Cos(yaw), 0f);
        Vector3 pos = cam + forward * 3.5f;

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

    // ------------------------------------------------------------------ cleanup

    void CleanupAll()
    {
        RemoveEars();
        CleanupCutscene();
        if (currentSound != null) currentSound.Stop();

        Ped me = Game.Player.Character;
        if (michaelIsOgre && me != null && me.Exists() && me.Model.Hash == new Model(ogreModelName).Hash)
        {
            if (ChangePlayerModel(new Model(PedHash.Michael)))
                Function.Call(Hash.SET_PED_DEFAULT_COMPONENT_VARIATION, Game.Player.Character);
        }
        michaelIsOgre = false;
    }
}
