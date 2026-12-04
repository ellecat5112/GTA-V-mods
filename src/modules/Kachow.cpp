// Kachow Race Car - a red #95-style stock car with a sound-effect horn and a speed boost.
// Uses the game's Hotring Sabre by default; put an add-on car's model name first in Models.
#include "../common/vehicle_module.h"

class Kachow : public VehicleModule
{
    float boostForce = 0.6f;
    bool wasBoosting = false;

public:
    const char* id() const override { return "Kachow"; }
    const char* title() const override { return "Kachow Race Car"; }
    const char* description() const override { return "A red #95 stock car with a sound horn and a speed boost."; }

protected:
    VehicleDefaults defaults() const override
    {
        VehicleDefaults d;
        d.models = "hotring,sabregt2,banshee2";
        d.plate = "KACHOW";
        d.primary = 28;   // Torino Red
        d.secondary = 89; // Race Yellow
        d.pearl = 89;
        d.enginePower = 25.0f;
        d.neon = true;
        d.neonR = 255; d.neonG = 200; d.neonB = 0;
        return d;
    }

    const char* spawnMessage() const override { return "~r~KA-CHOW!~s~ Horn = sounds, hold ~y~X~s~ (duck) to boost."; }

    void loadExtras() override { bindFloat(id(), "BoostStrength", &boostForce, 0.6f); }

    void buildExtras(Menu& m) override
    {
        m.number("Boost strength", &boostForce, 0.0f, 3.0f, 0.1f, {}, "Hold X (the game's duck button) while driving it.");
    }

    void onNotDriving() override { wasBoosting = false; }

    void onDrive(int v) override
    {
        // "I am speed." Hold the duck button for a shove forward (ducking itself is disabled).
        DISABLE_CONTROL_ACTION(0, INPUT_VEH_DUCK, TRUE);
        bool boosting = IS_DISABLED_CONTROL_PRESSED(0, INPUT_VEH_DUCK);
        if (boosting && !wasBoosting) playHorn();
        wasBoosting = boosting;
        if (boosting && IS_VEHICLE_ON_ALL_WHEELS(v))
            APPLY_FORCE_TO_ENTITY(v, 3, 0.0f, boostForce, 0.0f, 0.0f, 0.0f, 0.0f, 0, TRUE, TRUE, TRUE, FALSE, TRUE);
    }
};

REGISTER_MODULE(Kachow)
