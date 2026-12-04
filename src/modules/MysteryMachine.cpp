// Mystery Machine - a groovy teal-and-green 70s van, optionally with a gang of hippies and a dog
// riding along. Uses the game's Youga Classic van by default; put an add-on van's model name
// first in Models for the real thing.
#include "../common/vehicle_module.h"

class MysteryMachine : public VehicleModule
{
    bool bringGang = true, bringDog = true;
    std::string gangRaw, dogModel;
    std::vector<int> gang;

    std::vector<std::string> gangModels() const
    {
        std::vector<std::string> out;
        std::string s = gangRaw + ",";
        size_t start = 0, comma;
        while ((comma = s.find(',', start)) != std::string::npos)
        {
            std::string item = trim(s.substr(start, comma - start));
            if (!item.empty()) out.push_back(item);
            start = comma + 1;
        }
        return out;
    }

    void sendGangHome()
    {
        for (int& p : gang) deleteEntity(p);
        gang.clear();
    }

    // Puts a ped in a free passenger seat and makes them part of the player's group,
    // so they follow you out of the van and climb back in with you.
    void addPassenger(int v, const std::string& modelName, int seat, int pedType)
    {
        Hash model = joaat(modelName.c_str());
        if (!requestModel(model, 1500)) return;
        int ped = CREATE_PED_INSIDE_VEHICLE(v, pedType, model, seat, FALSE, TRUE);
        SET_MODEL_AS_NO_LONGER_NEEDED(model);
        if (!exists(ped)) return;
        SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, TRUE);
        SET_PED_AS_GROUP_MEMBER(ped, GET_PED_GROUP_INDEX(PLAYER_PED_ID()));
        gang.push_back(ped);
    }

    void fillSeats(int v)
    {
        sendGangHome();
        const int HUMAN = 26, ANIMAL = 28;
        std::vector<std::pair<std::string, int>> riders;
        // The dog boards first (riding shotgun), so it always gets a seat; the gang fills the rest.
        if (bringDog && !dogModel.empty()) riders.push_back({ dogModel, ANIMAL });
        if (bringGang)
            for (const std::string& m : gangModels()) riders.push_back({ m, HUMAN });

        int seats = GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(v);
        int seat = 0;
        for (const auto& rider : riders)
        {
            while (seat < seats && !IS_VEHICLE_SEAT_FREE(v, seat, FALSE)) ++seat;
            if (seat >= seats) break;
            addPassenger(v, rider.first, seat++, rider.second);
        }
    }

public:
    const char* id() const override { return "MysteryMachine"; }
    const char* title() const override { return "Mystery Machine"; }
    const char* description() const override { return "A groovy teal-and-green 70s van, with the gang and a dog along for the ride."; }

protected:
    VehicleDefaults defaults() const override
    {
        VehicleDefaults d;
        d.models = "youga2,surfer,youga";
        d.plate = "MYSTERY";
        d.customPaint = true;
        d.mainR = 70;  d.mainG = 180; d.mainB = 190;  // teal
        d.trimR = 110; d.trimG = 175; d.trimB = 60;   // green
        d.enginePower = 0.0f;
        d.neon = false;
        d.neonR = 255; d.neonG = 140; d.neonB = 0;    // orange, if you turn it on
        return d;
    }

    const char* spawnMessage() const override { return "~b~The Mystery Machine~s~ is here. Let's split up, gang!"; }

    void loadExtras() override
    {
        bindBool(id(), "BringTheGang", &bringGang, true);
        bindString(id(), "GangModels", &gangRaw, "a_m_y_hippy_01,a_f_y_hippie_01,a_m_y_beach_01");
        bindBool(id(), "BringTheDog", &bringDog, true);
        bindString(id(), "DogModel", &dogModel, "a_c_retriever");
    }

    void buildExtras(Menu& m) override
    {
        Menu& g = m.submenu("The gang", "Passengers that ride along and follow you around.");
        g.toggle("Bring the gang", &bringGang, {}, "Fills the seats with hippies when it spawns.");
        g.toggle("Bring the dog", &bringDog, {}, "A dog rides shotgun. Dogs in car seats can look a bit odd.");
        g.action("Pile everyone in now", [this] { if (hasVehicle()) fillSeats(car); }, "Refill the seats of the van that's out.");
        g.action("Send the gang home", [this] { sendGangHome(); });
        g.text("Gang ped models", &gangRaw, 60, {}, "Comma-separated ped model names.");
        g.text("Dog ped model", &dogModel, 30, {}, "a_c_retriever, a_c_husky, a_c_shepherd...");
    }

    void onSpawned(int v) override { fillSeats(v); }
    void onDespawn() override { sendGangHome(); }
};

REGISTER_MODULE(MysteryMachine)
