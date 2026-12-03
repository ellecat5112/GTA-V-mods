// Kachow - spawns a red #95-style stock car race car with a sound-effect horn and a speed boost.
// Uses the game's Hotring Sabre by default; put an add-on car's model name first in Kachow.ini
// to spawn that instead. Needs ScriptHookVDotNet 3. C# 5 syntax on purpose.

using System;
using System.Collections.Generic;
using System.IO;
using System.Media;
using System.Windows.Forms;
using GTA;
using GTA.Math;
using GTA.Native;

public class Kachow : Script
{
    readonly Random rng = new Random();
    readonly List<string> models = new List<string>();
    readonly List<SoundPlayer> hornSounds = new List<SoundPlayer>();
    SoundPlayer current;

    Keys spawnKey, liveryKey, boostKey;
    int primaryColor, secondaryColor, pearlColor, livery;
    string plate;
    bool maxUpgrades, neon, replaceHorn;
    float powerMultiplier, boostForce;
    int neonR, neonG, neonB;

    Vehicle car;

    public Kachow()
    {
        ScriptSettings ini = ScriptSettings.Load(Path.Combine(BaseDirectory, "Kachow.ini"));
        spawnKey  = ini.GetValue("Keys", "SpawnKey", Keys.F6);
        liveryKey = ini.GetValue("Keys", "NextLiveryKey", Keys.F11);
        boostKey  = ini.GetValue("Keys", "BoostKey", Keys.X);

        foreach (string m in ini.GetValue("Car", "Models", "hotring,sabregt2,banshee2").Split(','))
            if (m.Trim().Length > 0) models.Add(m.Trim());
        primaryColor    = ini.GetValue("Car", "PrimaryColor", 28);
        secondaryColor  = ini.GetValue("Car", "SecondaryColor", 89);
        pearlColor      = ini.GetValue("Car", "PearlColor", 89);
        livery          = ini.GetValue("Car", "Livery", -1);
        plate           = ini.GetValue("Car", "Plate", "KACHOW");
        maxUpgrades     = ini.GetValue("Car", "MaxUpgrades", true);
        powerMultiplier = ini.GetValue("Car", "EnginePowerMultiplier", 25f);
        boostForce      = ini.GetValue("Car", "BoostStrength", 0.6f);
        neon            = ini.GetValue("Car", "Neon", true);
        neonR = ini.GetValue("Car", "NeonR", 255);
        neonG = ini.GetValue("Car", "NeonG", 200);
        neonB = ini.GetValue("Car", "NeonB", 0);
        replaceHorn     = ini.GetValue("Horn", "ReplaceHorn", true);

        string dir = Path.Combine(BaseDirectory, Path.Combine("Kachow", "Sounds"));
        if (Directory.Exists(dir))
        {
            foreach (string file in Directory.GetFiles(dir, "*.wav"))
            {
                try { SoundPlayer sp = new SoundPlayer(file); sp.Load(); hornSounds.Add(sp); }
                catch (Exception) { }
            }
        }

        Tick += OnTick;
        KeyDown += OnKeyDown;
        Aborted += delegate { if (current != null) current.Stop(); };
    }

    bool InOurCar()
    {
        Ped me = Game.Player.Character;
        return car != null && car.Exists() && me.IsInVehicle(car) && car.Driver == me;
    }

    void OnKeyDown(object sender, KeyEventArgs e)
    {
        if (e.KeyCode == spawnKey) Spawn();
        else if (e.KeyCode == liveryKey && InOurCar()) NextLivery();
    }

    void OnTick(object sender, EventArgs e)
    {
        if (!InOurCar()) return;

        // Keep the extra engine power applied (some game versions reset it).
        car.EnginePowerMultiplier = powerMultiplier;

        if (replaceHorn && hornSounds.Count > 0)
        {
            Game.DisableControlThisFrame(Control.VehicleHorn);
            if (Game.IsDisabledControlJustPressed(Control.VehicleHorn)) PlayHorn();
        }

        // "I am speed." Hold the boost key for a shove forward.
        bool boosting = Game.IsKeyPressed(boostKey);
        if (boosting && !wasBoosting) PlayHorn();
        wasBoosting = boosting;
        if (boosting && car.IsOnAllWheels) car.ApplyForceRelative(new Vector3(0f, boostForce, 0f));
    }

    bool wasBoosting;

    void PlayHorn()
    {
        if (hornSounds.Count == 0 || Game.IsPaused) return;
        if (current != null) current.Stop();
        current = hornSounds[rng.Next(hornSounds.Count)];
        current.Play();
    }

    void Spawn()
    {
        Ped me = Game.Player.Character;
        if (me == null || !me.Exists() || me.IsDead) return;

        Model model = null;
        foreach (string name in models)
        {
            Model m = new Model(name);
            if (m.IsInCdImage && m.IsVehicle && m.Request(2000)) { model = m; break; }
        }
        if (model == null)
        {
            GTA.UI.Notification.Show("Kachow: none of the car Models could be loaded. Check Kachow.ini.");
            return;
        }

        // Clean up the previous one if nobody is in it.
        if (car != null && car.Exists() && !me.IsInVehicle(car)) car.Delete();

        Vector3 pos = me.Position + me.ForwardVector * 4f;
        car = World.CreateVehicle(model, pos, me.Heading);
        model.MarkAsNoLongerNeeded();
        if (car == null) return;

        Dress(car);
        car.PlaceOnGround();
        me.SetIntoVehicle(car, VehicleSeat.Driver);
        Function.Call(Hash.SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER, car, true);
        car.IsEngineRunning = true;

        GTA.UI.Notification.Show("~r~KA-CHOW!~s~ Horn = sound, hold ~y~" + boostKey + "~s~ to boost, ~y~" + liveryKey + "~s~ = next livery.");
        PlayHorn();
    }

    void Dress(Vehicle v)
    {
        Function.Call(Hash.SET_VEHICLE_MOD_KIT, v, 0);
        Function.Call(Hash.SET_VEHICLE_COLOURS, v, primaryColor, secondaryColor);
        Function.Call(Hash.SET_VEHICLE_EXTRA_COLOURS, v, pearlColor, 156);
        Function.Call(Hash.SET_VEHICLE_NUMBER_PLATE_TEXT, v, plate);

        if (livery >= 0) SetLivery(v, livery);

        if (maxUpgrades)
        {
            // engine, brakes, transmission, suspension, armour
            int[] perf = { 11, 12, 13, 15, 16 };
            foreach (int type in perf)
            {
                int count = Function.Call<int>(Hash.GET_NUM_VEHICLE_MODS, v, type);
                if (count > 0) Function.Call(Hash.SET_VEHICLE_MOD, v, type, count - 1, false);
            }
            Function.Call(Hash.TOGGLE_VEHICLE_MOD, v, 18, true); // turbo
        }

        if (neon)
        {
            v.Mods.SetNeonLightsOn(VehicleNeonLight.Left, true);
            v.Mods.SetNeonLightsOn(VehicleNeonLight.Right, true);
            v.Mods.SetNeonLightsOn(VehicleNeonLight.Front, true);
            v.Mods.SetNeonLightsOn(VehicleNeonLight.Back, true);
            v.Mods.NeonLightsColor = System.Drawing.Color.FromArgb(neonR, neonG, neonB);
        }

        v.EnginePowerMultiplier = powerMultiplier;
    }

    // Hotring liveries are vehicle mods (type 48); some add-on cars use classic liveries instead.
    int LiveryCount(Vehicle v)
    {
        int mods = Function.Call<int>(Hash.GET_NUM_VEHICLE_MODS, v, 48);
        return mods > 0 ? mods : Function.Call<int>(Hash.GET_VEHICLE_LIVERY_COUNT, v);
    }

    void SetLivery(Vehicle v, int index)
    {
        if (Function.Call<int>(Hash.GET_NUM_VEHICLE_MODS, v, 48) > 0)
            Function.Call(Hash.SET_VEHICLE_MOD, v, 48, index, false);
        else
            Function.Call(Hash.SET_VEHICLE_LIVERY, v, index);
    }

    void NextLivery()
    {
        int count = LiveryCount(car);
        if (count <= 0) { GTA.UI.Notification.Show("This car has no liveries."); return; }
        livery = (livery + 1) % count;
        SetLivery(car, livery);
        GTA.UI.Notification.Show("Livery ~y~" + livery + "~s~ of " + (count - 1) + ". Put Livery = " + livery + " in Kachow.ini to keep it.");
    }
}
