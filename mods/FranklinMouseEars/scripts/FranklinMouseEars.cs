// FranklinMouseEars - sticks a pair of round "mouse ears" to Franklin's head.
// Needs ScriptHookVDotNet 3. C# 5 syntax on purpose so every SHVDN compiler can build it.

using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Windows.Forms;
using GTA;
using GTA.Math;
using GTA.Native;

public class FranklinMouseEars : Script
{
    const int SKEL_HEAD = 31086;

    bool on = true, failed;
    Keys toggleKey;
    readonly List<string> models = new List<string>();
    Vector3 leftOffset, rightOffset, rotation;
    Prop left, right;
    int ownerHandle;

    public FranklinMouseEars()
    {
        ScriptSettings ini = ScriptSettings.Load(Path.Combine(BaseDirectory, "FranklinMouseEars.ini"));
        on        = ini.GetValue("Settings", "Enabled", true);
        toggleKey = ini.GetValue("Settings", "ToggleKey", Keys.F8);
        foreach (string m in ini.GetValue("Settings", "EarModels", "prop_bowling_ball,prop_beachball_02,prop_roadcone02a").Split(','))
            if (m.Trim().Length > 0) models.Add(m.Trim());
        leftOffset  = ReadVector(ini, "LeftEarOffset",  new Vector3(0.20f, 0.02f,  0.13f));
        rightOffset = ReadVector(ini, "RightEarOffset", new Vector3(0.20f, 0.02f, -0.13f));
        rotation    = ReadVector(ini, "EarRotation",    new Vector3(0f, 90f, 0f));

        Tick += OnTick;
        KeyDown += OnKeyDown;
        Aborted += delegate { Remove(); };
    }

    static Vector3 ReadVector(ScriptSettings ini, string key, Vector3 fallback)
    {
        string[] p = ini.GetValue("Settings", key, "").Split(',');
        float x, y, z;
        if (p.Length == 3
            && float.TryParse(p[0].Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out x)
            && float.TryParse(p[1].Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out y)
            && float.TryParse(p[2].Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out z))
            return new Vector3(x, y, z);
        return fallback;
    }

    void OnKeyDown(object sender, KeyEventArgs e)
    {
        if (e.KeyCode != toggleKey) return;
        on = !on;
        failed = false;
        if (!on) Remove();
        GTA.UI.Notification.Show("Franklin's mouse ears " + (on ? "~g~ON" : "~r~OFF"));
    }

    void OnTick(object sender, EventArgs e)
    {
        Ped me = Game.Player.Character;
        bool want = on && !failed && me != null && me.Exists() && !me.IsDead
                    && me.Model.Hash == new Model(PedHash.Franklin).Hash;
        if (!want) { Remove(); return; }

        bool attached = left != null && left.Exists() && right != null && right.Exists() && ownerHandle == me.Handle;
        if (!attached) { Remove(); Spawn(me); }
    }

    void Spawn(Ped me)
    {
        Model model = null;
        foreach (string name in models)
        {
            Model m = new Model(name);
            if (m.IsInCdImage && m.Request(1000)) { model = m; break; }
        }
        if (model == null)
        {
            failed = true;
            GTA.UI.Notification.Show("FranklinMouseEars: none of the EarModels could be loaded. Check the .ini.");
            return;
        }

        Vector3 at = me.Position + new Vector3(0f, 0f, 3f);
        left  = World.CreateProp(model, at, false, false);
        right = World.CreateProp(model, at, false, false);
        model.MarkAsNoLongerNeeded();
        Attach(left, me, leftOffset);
        Attach(right, me, rightOffset);
        ownerHandle = me.Handle;
    }

    void Attach(Prop prop, Ped ped, Vector3 o)
    {
        if (prop == null || !prop.Exists()) return;
        int bone = Function.Call<int>(Hash.GET_PED_BONE_INDEX, ped, SKEL_HEAD);
        Function.Call(Hash.SET_ENTITY_COLLISION, prop, false, false);
        Function.Call(Hash.ATTACH_ENTITY_TO_ENTITY, prop, ped, bone, o.X, o.Y, o.Z,
            rotation.X, rotation.Y, rotation.Z, false, false, false, false, 2, true);
    }

    void Remove()
    {
        if (left != null && left.Exists()) left.Delete();
        if (right != null && right.Exists()) right.Delete();
        left = right = null;
        ownerHandle = 0;
    }
}
