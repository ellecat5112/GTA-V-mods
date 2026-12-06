// Online-style jobs for story mode: go to a target, take it (steal a vehicle, grab a package or
// crack a vault while guards fight back), then bring it to a drop-off. The payout only comes when
// it's delivered, and with the cops after you, you have to lose them first.
// One job runs at a time (jobs::runner); Heists and Criminal Enterprises both use it.
#pragma once
#include "player.h"
#include <functional>

namespace jobs
{
enum class Kind
{
    StealVehicle,    // a vehicle waits at the target (with guards); get in and deliver it
    GrabPackage,     // a crate waits at the target (with guards); walk into it, then deliver it
    CrackVault,      // stand in the marker and hold E until the vault opens, then deliver the take
    DriveVehicle,    // sell missions: your loaded vehicle waits at the target; deliver it
};

struct Place { const char* name; Vec3 pos; };

struct Spec
{
    std::string name;
    Kind kind = Kind::StealVehicle;
    std::vector<std::string> models;          // vehicle models to pick from (StealVehicle/DriveVehicle)
    Place target{}, drop{};
    int guards = 0;
    std::string guardModel = "s_m_m_security_01", guardWeapon = "WEAPON_PISTOL";
    int wanted = 0;                           // wanted level once you take it
    int crackSeconds = 15;
    bool loseCops = true;                     // must have no wanted level to deliver
    int payout = 0;
    bool scaleByDamage = false;               // vehicles: the payout falls with damage
    std::function<void(int amount)> onSuccess;  // default: money::add(amount)
    std::function<void()> onFail;
};

// Extra drop-offs: the properties you own ("return to base").
inline std::vector<std::pair<std::string, Vec3>>& bases()
{
    static std::vector<std::pair<std::string, Vec3>> v;
    return v;
}

// Hideouts that always exist.
inline const std::vector<Place>& hideouts()
{
    static const std::vector<Place> v = {
        { "the garment factory hideout", { 716.0f, -962.0f, 30.4f } },
        { "the Sandy Shores hangar", { 1734.0f, 3296.0f, 41.2f } },
        { "the McKenzie airfield", { 2135.0f, 4780.0f, 40.9f } },
        { "the Elysian Island lock-up", { 482.0f, -3110.0f, 6.1f } },
    };
    return v;
}

// A drop-off well away from the target (owned properties count as bases).
inline Place pickDrop(Vec3 from, bool includeBases = true)
{
    static std::string name;  // Place keeps a const char*
    std::vector<std::pair<std::string, Vec3>> all;
    for (const Place& p : hideouts()) all.push_back({ p.name, p.pos });
    if (includeBases) for (auto& b : bases()) all.push_back(b);
    std::vector<size_t> distant;
    for (size_t i = 0; i < all.size(); ++i) if (dist2d(all[i].second, from) > 900.0f) distant.push_back(i);
    size_t pick = 0;
    if (!distant.empty()) pick = distant[(size_t)std::rand() % distant.size()];
    else for (size_t i = 1; i < all.size(); ++i) if (dist2d(all[i].second, from) > dist2d(all[pick].second, from)) pick = i;
    name = all[pick].first;
    return Place{ name.c_str(), all[pick].second };
}

inline void subtitle(const std::string& s)
{
    SET_TEXT_FONT(4);
    SET_TEXT_SCALE(0.0f, 0.5f);
    SET_TEXT_COLOUR(255, 255, 255, 255);
    SET_TEXT_JUSTIFICATION(0);
    SET_TEXT_WRAP(0.1f, 0.9f);
    SET_TEXT_OUTLINE();
    BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
    ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(s.substr(0, 99).c_str());
    END_TEXT_COMMAND_DISPLAY_TEXT(0.5f, 0.89f, 0);
}

class Runner
{
    enum class Phase { Idle, GoTo, Take, Deliver };
    Phase phase = Phase::Idle;
    Spec spec;
    std::string targetName, dropName;
    int targetBlip = 0, dropBlip = 0;
    int vehicle = 0, crate = 0;
    std::vector<int> guards, guardBlips;
    bool spawned = false, dropGrounded = false;
    float progress = 0;
    DWORD lastTick = 0;

    static float groundAt(Vec3 p)
    {
        float z = 0;
        if (GET_GROUND_Z_FOR_3D_COORD(p.x, p.y, p.z + 3.0f, &z, FALSE, FALSE) && std::fabs(z - p.z) < 8.0f) return z;
        if (GET_GROUND_Z_FOR_3D_COORD(p.x, p.y, p.z + 30.0f, &z, FALSE, FALSE) && z > 0.0f) return z;  // rough guess
        return p.z;
    }

    void route(int& blip, Vec3 p, int sprite, int colour, const std::string& name)
    {
        removeBlip(blip);
        blip = addBlip(p.x, p.y, p.z, 0, sprite, colour, name, false);
        SET_BLIP_ROUTE(blip, TRUE);
        SET_BLIP_ROUTE_COLOUR(blip, colour);
    }

    void spawnGuards(Vec3 c)
    {
        Hash model = joaat(spec.guardModel.c_str());
        if (spec.guards <= 0 || !requestModel(model, 3000)) return;
        Hash weapon = joaat(spec.guardWeapon.c_str());
        for (int i = 0; i < spec.guards; ++i)
        {
            float a = 6.2832f * i / spec.guards, r = 5.0f + (float)(std::rand() % 6);
            Vec3 p{ c.x + std::cos(a) * r, c.y + std::sin(a) * r, c.z };
            p.z = groundAt(p);
            int ped = CREATE_PED(4, model, p.x, p.y, p.z, a * 57.3f, FALSE, TRUE);
            if (!exists(ped)) continue;
            GIVE_WEAPON_TO_PED(ped, weapon, 500, FALSE, TRUE);
            SET_PED_RELATIONSHIP_GROUP_HASH(ped, joaat("HATES_PLAYER"));
            SET_PED_COMBAT_ABILITY(ped, 1);
            SET_PED_ACCURACY(ped, 25);
            SET_PED_DROPS_WEAPONS_WHEN_DEAD(ped, FALSE);
            TASK_COMBAT_HATED_TARGETS_AROUND_PED(ped, 70.0f, 0);
            SET_PED_KEEP_TASK(ped, TRUE);
            guards.push_back(ped);
            int b = ADD_BLIP_FOR_ENTITY(ped);
            SET_BLIP_COLOUR(b, 1);
            SET_BLIP_SCALE(b, 0.7f);
            guardBlips.push_back(b);
        }
        SET_MODEL_AS_NO_LONGER_NEEDED(model);
    }

    bool spawnVehicle(Vec3 at)
    {
        for (size_t tries = 0; tries < spec.models.size(); ++tries)
        {
            const std::string& name = spec.models[((size_t)std::rand() + tries) % spec.models.size()];
            Hash model = joaat(name.c_str());
            if (!requestModel(model, 4000)) continue;
            Vector3 node{};
            float heading = 0;
            Vec3 p = at;
            if (GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(at.x, at.y, at.z, &node, &heading, 1, 3.0f, 0.0f) &&
                dist2d(toVec(node), at) < 80.0f)
                p = toVec(node);
            vehicle = CREATE_VEHICLE(model, p.x, p.y, p.z, heading, FALSE, TRUE, FALSE);
            SET_MODEL_AS_NO_LONGER_NEEDED(model);
            if (!exists(vehicle)) { vehicle = 0; continue; }
            SET_VEHICLE_ON_GROUND_PROPERLY(vehicle, 5.0f);
            SET_VEHICLE_DOORS_LOCKED(vehicle, 1);
            return true;
        }
        return false;
    }

    void spawnTarget()
    {
        spawned = true;
        Vec3 t = spec.target.pos;
        t.z = groundAt(t);
        spec.target.pos = t;
        if (spec.kind == Kind::StealVehicle || spec.kind == Kind::DriveVehicle)
        {
            if (!spawnVehicle(t)) { fail("~r~The vehicle didn't show up."); return; }
            removeBlip(targetBlip);
            targetBlip = addBlip(0, 0, 0, vehicle, 225, spec.kind == Kind::DriveVehicle ? 3 : 5, "Target vehicle", false);
            t = toVec(GET_ENTITY_COORDS(vehicle, TRUE));
        }
        else if (spec.kind == Kind::GrabPackage)
        {
            for (const char* m : { "ex_prop_crate_closed_bc", "prop_box_wood02a", "prop_cash_case_02" })
            {
                Hash h = joaat(m);
                if (!requestModel(h, 2000)) continue;
                crate = CREATE_OBJECT(h, t.x, t.y, t.z, FALSE, TRUE, FALSE);
                SET_MODEL_AS_NO_LONGER_NEEDED(h);
                if (exists(crate)) break;
                crate = 0;
            }
        }
        spawnGuards(t);
    }

    void cleanup(bool keepVehicle)
    {
        removeBlip(targetBlip);
        removeBlip(dropBlip);
        for (int& b : guardBlips) removeBlip(b);
        guardBlips.clear();
        for (int& g : guards) if (exists(g)) SET_ENTITY_AS_NO_LONGER_NEEDED(&g);
        guards.clear();
        deleteEntity(crate);
        if (exists(vehicle))
        {
            if (keepVehicle) SET_ENTITY_AS_NO_LONGER_NEEDED(&vehicle);
            else deleteEntity(vehicle);
        }
        vehicle = 0;
        phase = Phase::Idle;
    }

    void fail(const std::string& why)
    {
        notify("~r~" + spec.name + " failed.~s~ " + why);
        std::function<void()> f = spec.onFail;
        cleanup(true);
        if (f) f();
    }

    void succeed()
    {
        int amount = spec.payout;
        if (spec.scaleByDamage && exists(vehicle))
        {
            float health = GET_VEHICLE_BODY_HEALTH(vehicle) / 1000.0f;
            amount = (int)(amount * std::max(0.3f, std::min(1.0f, health)));
        }
        std::function<void(int)> f = spec.onSuccess;
        std::string name = spec.name;
        cleanup(true);
        PLAY_SOUND_FRONTEND(-1, "Mission_Pass_Notify", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS", TRUE);
        if (f) f(amount);
        else
        {
            money::add(amount);
            notify("~g~" + name + " complete!~s~ " + money::owner() + " gets ~g~" + dollars(amount) + "~s~.");
        }
    }

    void take()
    {
        phase = Phase::Deliver;
        for (int& b : guardBlips) removeBlip(b);
        guardBlips.clear();
        removeBlip(targetBlip);
        if (spec.wanted > 0)
        {
            SET_PLAYER_WANTED_LEVEL(PLAYER_ID(), spec.wanted, FALSE);
            SET_PLAYER_WANTED_LEVEL_NOW(PLAYER_ID(), FALSE);
        }
        route(dropBlip, spec.drop.pos, 38, 5, "Drop-off");
    }

    void progressBar(float f)
    {
        DRAW_RECT(0.5f, 0.85f, 0.2f, 0.018f, 0, 0, 0, 180, FALSE);
        DRAW_RECT(0.4f + 0.1f * f, 0.85f, 0.2f * f, 0.012f, 114, 204, 114, 255, FALSE);
    }

public:
    bool busy() const { return phase != Phase::Idle; }
    const std::string& name() const { return spec.name; }

    bool start(const Spec& s)
    {
        if (busy()) { notify("Finish or cancel ~y~" + spec.name + "~s~ first (F7 > Online: Heists)."); return false; }
        if (GET_MISSION_FLAG()) { notify("Not during a story mission."); return false; }
        spec = s;
        targetName = s.target.name;
        dropName = s.drop.name;
        spawned = dropGrounded = false;
        progress = 0;
        phase = Phase::GoTo;
        route(targetBlip, spec.target.pos, 1, 5, spec.name);
        PLAY_SOUND_FRONTEND(-1, "Text_Arrive_Tone", "Phone_SoundSet_Default", TRUE);
        notify("~y~" + spec.name + "~s~: go to " + targetName + ". The payout comes at the drop-off.");
        return true;
    }

    void cancel()
    {
        if (!busy()) return;
        std::function<void()> f = spec.onFail;
        notify(spec.name + " called off.");
        cleanup(true);
        if (f) f();
    }

    void tick()
    {
        if (!busy()) return;
        int me = PLAYER_PED_ID();
        if (IS_PED_DEAD_OR_DYING(me, TRUE)) { fail("You went down."); return; }
        Vec3 p = toVec(GET_ENTITY_COORDS(me, TRUE));
        DWORD now = GetTickCount();
        float dt = lastTick ? std::min(0.2f, (now - lastTick) / 1000.0f) : 0;
        lastTick = now;

        for (size_t i = 0; i < guards.size() && i < guardBlips.size(); ++i)
            if (guardBlips[i] && (!exists(guards[i]) || IS_PED_DEAD_OR_DYING(guards[i], TRUE))) removeBlip(guardBlips[i]);

        bool needsVehicle = spec.kind == Kind::StealVehicle || spec.kind == Kind::DriveVehicle;
        if (spawned && needsVehicle && (!exists(vehicle) || IS_ENTITY_DEAD(vehicle, FALSE))) { fail("The vehicle was destroyed."); return; }

        switch (phase)
        {
        case Phase::GoTo:
            if (!spawned && dist2d(p, spec.target.pos) < 180.0f) { spawnTarget(); if (!busy()) return; }
            if (!spawned) { subtitle("Go to ~y~" + targetName + "~s~."); break; }
            phase = Phase::Take;
            break;

        case Phase::Take:
            if (needsVehicle)
            {
                subtitle(spec.kind == Kind::DriveVehicle ? "Get in the ~b~vehicle~s~." : "Steal the ~y~vehicle~s~.");
                if (IS_PED_IN_VEHICLE(me, vehicle, FALSE)) take();
            }
            else if (spec.kind == Kind::GrabPackage)
            {
                Vec3 c = exists(crate) ? toVec(GET_ENTITY_COORDS(crate, TRUE)) : spec.target.pos;
                subtitle("Grab the ~y~cargo~s~.");
                DRAW_MARKER(2, c.x, c.y, c.z + 1.4f, 0, 0, 0, 180.0f, 0, 0, 0.5f, 0.5f, 0.5f, 240, 200, 60, 200, TRUE, TRUE, 2, FALSE, nullptr, nullptr, FALSE);
                if (dist2d(p, c) < 2.0f && std::fabs(p.z - c.z) < 3.0f)
                {
                    deleteEntity(crate);
                    notify("Got the cargo.");
                    take();
                }
            }
            else  // CrackVault
            {
                Vec3 v = spec.target.pos;
                DRAW_MARKER(1, v.x, v.y, v.z - 1.0f, 0, 0, 0, 0, 0, 0, 1.2f, 1.2f, 0.6f, 240, 200, 60, 150, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
                bool there = dist2d(p, v) < 1.5f && std::fabs(p.z - v.z) < 3.0f && !IS_PED_IN_ANY_VEHICLE(me, FALSE);
                if (!there) { subtitle("Get to the ~y~vault~s~."); break; }
                subtitle("Hold ~INPUT_CONTEXT~ to crack the vault.");
                if (IS_CONTROL_PRESSED(0, 51) && g_menusOpen == 0) progress += dt / std::max(1, spec.crackSeconds);
                if (progress > 0.15f && spec.wanted > 0 && GET_PLAYER_WANTED_LEVEL(PLAYER_ID()) == 0)
                {
                    SET_PLAYER_WANTED_LEVEL(PLAYER_ID(), std::min(2, spec.wanted), FALSE);  // the alarm
                    SET_PLAYER_WANTED_LEVEL_NOW(PLAYER_ID(), FALSE);
                }
                progressBar(std::min(1.0f, progress));
                if (progress >= 1.0f) { notify("~g~The vault is open!~s~ Get the take to " + dropName + "."); take(); }
            }
            break;

        case Phase::Deliver:
        {
            if (needsVehicle && !IS_PED_IN_VEHICLE(me, vehicle, FALSE))
            {
                subtitle("Get back in the ~b~vehicle~s~.");
                break;
            }
            int wanted = GET_PLAYER_WANTED_LEVEL(PLAYER_ID());
            if (!dropGrounded && dist2d(p, spec.drop.pos) < 150.0f) { spec.drop.pos.z = groundAt(spec.drop.pos); dropGrounded = true; }
            Vec3 d = spec.drop.pos;
            if (dist2d(p, d) < 120.0f)
                DRAW_MARKER(1, d.x, d.y, d.z - 1.0f, 0, 0, 0, 0, 0, 0, 5.0f, 5.0f, 1.0f, 240, 200, 60, 120, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
            if (spec.loseCops && wanted > 0) { subtitle("~r~Lose the cops~s~, then go to ~y~" + dropName + "~s~."); break; }
            subtitle("Deliver it to ~y~" + dropName + "~s~.");
            if (dist2d(p, d) < 7.0f && std::fabs(p.z - d.z) < 10.0f && (!needsVehicle || GET_ENTITY_SPEED(vehicle) < 4.0f)) succeed();
            break;
        }
        default:
            break;
        }
    }
};

inline Runner& runner()
{
    static Runner r;
    return r;
}
}
