// Shared engine for "weapon-like" powers (Ninja Arts, Cursed Techniques...).
//
// A PowerModule owns a list of power weapons, each with a few moves. A weapon is picked from the
// weapon wheel (behind Fists, see weapon_wheel.h) or the module's menu. While one is out:
// Attack = use the current move, Reload = next move, mouse wheel = next weapon of the same module.
// The player holds Fists (or the borrowed handgun) and an optional prop is attached to the hand.
//
// A subclass fills `held` (hand prop slots) and `weapons` (in buildArsenal()), binds the settings
// it wants, then calls registerWheel(). The helpers below (aim raycast, owned explosions, timers,
// temporary props and fires, projectiles, holds, buffs, summons and domains) build the moves.
#pragma once
#include "module.h"
#include "weapon_wheel.h"
#include <functional>

// Vector maths for Vec3 (util.h).
inline Vec3 operator+(Vec3 a, Vec3 b) { return Vec3{ a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return Vec3{ a.x - b.x, a.y - b.y, a.z - b.z }; }
inline Vec3 operator*(Vec3 a, float k) { return Vec3{ a.x * k, a.y * k, a.z * k }; }

namespace pw
{
const float PI = 3.14159265f;

// Game controls (not keyboard keys, so they follow the player's bindings and work on a pad).
const int CTRL_WHEEL_NEXT = 14, CTRL_WHEEL_PREV = 15, CTRL_SELECT_NEXT = 16, CTRL_SELECT_PREV = 17;
const int CTRL_ATTACK = 24, CTRL_RELOAD = 45, CTRL_MELEE_LIGHT = 140, CTRL_MELEE_HEAVY = 141;
const int CTRL_MELEE_ALT = 142, CTRL_MELEE_BLOCK = 143, CTRL_ATTACK2 = 257, CTRL_MELEE_ATTACK1 = 263;
const int CTRL_MELEE_ATTACK2 = 264, CTRL_PREV_WEAPON = 261, CTRL_NEXT_WEAPON = 262;

// Explosion types (eExplosionTag).
const int EXP_GRENADE = 0, EXP_STICKY = 2, EXP_MOLOTOV = 3, EXP_DIR_FLAME = 12, EXP_WATER = 13, EXP_BULLET = 18;
const int EXP_EXTINGUISHER = 24, EXP_FLAME_BURST = 30, EXP_RAILGUN = 36, EXP_SNOWBALL = 39;

const int BONE_PH_R_HAND = 28422, BONE_SKEL_R_HAND = 57005;

inline float len(Vec3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
inline float dist(Vec3 a, Vec3 b) { return len(a - b); }
inline Vec3 norm(Vec3 a) { float l = len(a); return l > 1e-4f ? a * (1.0f / l) : Vec3{ 0, 1, 0 }; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 flat(Vec3 a) { return norm(Vec3{ a.x, a.y, 0 }); }
// Rotate a direction around the vertical axis.
inline Vec3 yawBy(Vec3 d, float deg)
{
    float r = deg * PI / 180.0f, c = std::cos(r), s = std::sin(r);
    return Vec3{ d.x * c - d.y * s, d.x * s + d.y * c, d.z };
}
inline float yawOf(Vec3 d) { return std::atan2(-d.x, d.y) * 180.0f / PI; }
inline float frand(float a, float b) { return a + (b - a) * (float)std::rand() / (float)RAND_MAX; }

inline DWORD now() { return GetTickCount(); }

inline std::vector<std::string> splitList(const std::string& raw)
{
    std::vector<std::string> out;
    std::string s = raw + ",";
    size_t start = 0, comma;
    while ((comma = s.find(',', start)) != std::string::npos)
    {
        std::string item = trim(s.substr(start, comma - start));
        if (!item.empty()) out.push_back(item);
        start = comma + 1;
    }
    return out;
}
}

class PowerModule : public Module
{
protected:
    // ------------------------------------------------------------------ data

    struct Move
    {
        std::string name;
        int cost, cooldownMs;
        std::function<void()> cast;
        DWORD readyAt;
    };

    struct Weapon
    {
        std::string name, group;
        int held = -1;  // index into `held`, -1 = nothing in the hand
        std::vector<Move> moves;
        int current = 0;
        int wheelIndex = -1;
    };

    struct Pose { float x, y, z, rx, ry, rz; };

    // A kind of hand prop: its .ini key prefix ("Kunai" -> KunaiModels, KunaiX...), model list and pose.
    struct HeldSlot
    {
        std::string key, models;
        Pose pose;
        bool wrist;  // attach to the wrist bone (rings, bracelets) instead of the palm
    };

    std::vector<Weapon> weapons;
    std::vector<HeldSlot> held;
    int equipped = -1;
    int handProp = 0, handOwner = 0, handHeld = -1;

    // Wording and colours, set by the subclass.
    std::string energyName = "chakra", moveWord = "jutsu", tag = "Powers";
    int accentR = 255, accentG = 160, accentB = 40;
    int barR = 60, barG = 140, barB = 255;

    // Settings (the subclass binds them under its own key names).
    float energyMax = 100, energyRegen = 8, damageScale = 1.0f;
    bool infiniteEnergy = false, protectMe = true, noWanted = true, wheelSwitch = true, showHud = true;

    // State
    float energy = 100;
    DWORD lastTick = 0, readyAt = 0, equipGraceUntil = 0;
    bool loggedNoWorld = false, proofsOn = false;
    int proofPed = 0;

    // Cast context, filled right before a move runs.
    Vec3 origin{}, target{}, dir{};
    int aimEntity = 0;

    // ------------------------------------------------------------------ timed effects

    struct Timed { DWORD at; std::function<void()> fn; };
    struct TempEntity { int ent; DWORD until; };
    struct TempFire { int id; DWORD until; };
    enum HoldMode { FREEZE, TORNADO, GATHER };
    struct HoldFx { int ent; DWORD until; HoldMode mode; Vec3 center; DWORD nextRagdoll; };
    struct Projectile
    {
        int obj; Vec3 pos, dir; float speed, left, spin, rot;
        float trailEvery, sinceTrail;
        std::function<void(Vec3)> trail;
        std::function<void(Vec3, int)> hit;
    };
    // An area that does something to everyone inside it every `everyMs` (a domain expansion,
    // a cursed barrier...). One at a time.
    struct Domain
    {
        bool on = false;
        std::string name, timecycle;
        Vec3 c{};
        float r = 0;
        DWORD until = 0, next = 0;
        int everyMs = 1000;
        int red = 255, green = 255, blue = 255;
        std::function<void(int)> each;
        std::function<void(Vec3)> pulse;
    };

    std::vector<Timed> timers;
    std::vector<TempEntity> temps;
    std::vector<TempFire> fires;
    std::vector<HoldFx> holds;
    std::vector<Projectile> shots;
    std::vector<int> clones;  // allies: clones, summons, shikigami
    Domain dom;

    DWORD dashUntil = 0, slowUntil = 0, armorUntil = 0, shieldUntil = 0, fireproofUntil = 0, regenUntil = 0;
    Vec3 dashVel{};
    std::function<void()> dashEnd;
    bool slowOn = false, armorOn = false, shieldOn = false;
    DWORD nextShieldPush = 0, nextArmorFx = 0, nextRegen = 0;

    void after(int ms, std::function<void()> fn) { timers.push_back({ pw::now() + (DWORD)ms, std::move(fn) }); }

    // ------------------------------------------------------------------ helpers

    static int me() { return PLAYER_PED_ID(); }
    static Vec3 pos(int e) { return toVec(GET_ENTITY_COORDS(e, TRUE)); }
    static Vec3 fwd(int e) { return toVec(GET_ENTITY_FORWARD_VECTOR(e)); }

    Vec3 camDir()
    {
        using namespace pw;
        Vector3 r = GET_GAMEPLAY_CAM_ROT(2);
        float p = r.x * PI / 180.0f, y = r.z * PI / 180.0f;
        return norm(Vec3{ -std::sin(y) * std::cos(p), std::cos(y) * std::cos(p), std::sin(p) });
    }

    // Line-of-sight probe; returns true on a hit.
    bool probe(Vec3 a, Vec3 b, int ignore, Vec3& hitPos, int& hitEnt)
    {
        int h = START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(a.x, a.y, a.z, b.x, b.y, b.z, 511, ignore, 7);
        BOOL hit = FALSE;
        Vector3 end{}, normal{};
        int ent = 0;
        GET_SHAPE_TEST_RESULT(h, &hit, &end, &normal, &ent);
        hitEnt = hit ? ent : 0;
        hitPos = hit ? toVec(end) : b;
        return hit != FALSE;
    }

    // Fills origin/target/dir/aimEntity from the camera crosshair.
    void aim(float range)
    {
        using namespace pw;
        int p = me();
        Vec3 cam = toVec(GET_GAMEPLAY_CAM_COORD());
        Vec3 cd = camDir();
        Vec3 hitPos; int hitEnt;
        probe(cam, cam + cd * range, p, hitPos, hitEnt);
        target = hitPos;
        aimEntity = hitEnt;
        origin = pos(p) + fwd(p) * 0.7f + Vec3{ 0, 0, 0.4f };
        dir = norm(target - origin);
        if (dist(origin, target) < 1.0f) dir = cd;
    }

    float groundZ(Vec3 p)
    {
        float z = p.z;
        if (GET_GROUND_Z_FOR_3D_COORD(p.x, p.y, p.z + 10.0f, &z, FALSE, FALSE)) return z;
        return p.z - 1.0f;
    }

    Vec3 onGround(Vec3 p) { return Vec3{ p.x, p.y, groundZ(p) }; }

    // The aim point, at most `maxRange` away.
    Vec3 reach(float maxRange) { using namespace pw; return origin + dir * std::min(maxRange, dist(origin, target)); }

    void boom(Vec3 p, int type, float scale = 1.0f, bool invisible = false, float shakeAmount = 0.3f)
    {
        ADD_OWNED_EXPLOSION(me(), p.x, p.y, p.z, type, scale * damageScale, TRUE, invisible, shakeAmount);
    }

    // A chain of effects from a to b, one every `step` metres, `ms` apart.
    void along(Vec3 a, Vec3 b, float step, int ms, std::function<void(Vec3)> fn, int startMs = 0)
    {
        using namespace pw;
        int n = (int)(dist(a, b) / step);
        if (n < 1) n = 1;
        for (int i = 1; i <= n; ++i)
        {
            Vec3 p = a + (b - a) * ((float)i / n);
            after(startMs + i * ms, [fn, p] { fn(p); });
        }
    }

    void ring(Vec3 c, float r, int count, std::function<void(Vec3)> fn, int ms = 0)
    {
        using namespace pw;
        for (int i = 0; i < count; ++i)
        {
            float a = 2 * PI * i / count;
            Vec3 p = c + Vec3{ std::cos(a) * r, std::sin(a) * r, 0 };
            if (ms) after(i * ms, [fn, p] { fn(p); }); else fn(p);
        }
    }

    void bullet(Vec3 a, Vec3 b, const char* weapon, int damage, bool invisible)
    {
        SHOOT_SINGLE_BULLET_BETWEEN_COORDS(a.x, a.y, a.z, b.x, b.y, b.z, (int)(damage * damageScale), TRUE,
                                           joaat(weapon), me(), TRUE, invisible, -1.0f);
    }

    void fire(Vec3 p, int ms, bool gas = false)
    {
        int id = START_SCRIPT_FIRE(p.x, p.y, p.z, 10, gas);
        fires.push_back({ id, pw::now() + (DWORD)ms });
    }

    void fx(const char* asset, const char* name, Vec3 p, float scale = 1.0f)
    {
        if (!HAS_NAMED_PTFX_ASSET_LOADED(asset)) { REQUEST_NAMED_PTFX_ASSET(asset); return; }
        USE_PARTICLE_FX_ASSET(asset);
        START_PARTICLE_FX_NON_LOOPED_AT_COORD(name, p.x, p.y, p.z, 0, 0, 0, scale, FALSE, FALSE, FALSE);
    }
    void puff(Vec3 p, float s = 1.0f) { fx("scr_rcbarry2", "scr_clown_appears", p, s); }
    void sparks(Vec3 p, float s = 1.0f) { fx("core", "ent_brk_sparking_wires", p, s); }
    void vanishFx(Vec3 p) { fx("scr_rcbarry1", "scr_alien_disintegrate", p, 1.0f); }
    void shake(float k) { SHAKE_GAMEPLAY_CAM("LARGE_EXPLOSION_SHAKE", k); }
    void screenFx(const char* name, int ms) { ANIMPOSTFX_PLAY(name, ms, FALSE); }

    // Spawns a temporary prop from a comma-separated list of model names (first one that loads).
    int prop(const std::string& models, Vec3 p, Vec3 rot, int ms, bool frozen = true)
    {
        for (const std::string& name : pw::splitList(models))
        {
            Hash h = joaat(name.c_str());
            if (!requestModel(h, 600)) continue;
            int e = CREATE_OBJECT(h, p.x, p.y, p.z, FALSE, TRUE, !frozen);
            if (!exists(e)) continue;
            SET_ENTITY_ROTATION(e, rot.x, rot.y, rot.z, 2, TRUE);
            if (frozen) FREEZE_ENTITY_POSITION(e, TRUE);
            temps.push_back({ e, pw::now() + (DWORD)ms });
            return e;
        }
        return 0;
    }

    // Spawns a prop below the ground and slides it up into place.
    int riseProp(const std::string& models, Vec3 groundPos, float yawDeg, float pitch, int ms, float depth = 2.5f)
    {
        using namespace pw;
        Vec3 start = groundPos - Vec3{ 0, 0, depth };
        int e = prop(models, start, Vec3{ pitch, 0, yawDeg }, ms);
        if (!e) return 0;
        for (int i = 1; i <= 8; ++i)
        {
            Vec3 p = start + Vec3{ 0, 0, depth * i / 8.0f };
            after(i * 30, [e, p] { if (exists(e)) SET_ENTITY_COORDS_NO_OFFSET(e, p.x, p.y, p.z, FALSE, FALSE, FALSE); });
        }
        return e;
    }

    bool isMine(int e)
    {
        int p = me();
        if (e == p) return true;
        if (IS_ENTITY_A_VEHICLE(e) && IS_PED_IN_VEHICLE(p, e, FALSE)) return true;
        for (int c : clones) if (c == e) return true;
        return false;
    }

    // Peds and/or vehicles within `r` of `c`, never the player, their car or their allies.
    std::vector<int> nearby(Vec3 c, float r, bool peds = true, bool vehicles = true)
    {
        std::vector<int> out;
        static int buf[512];
        auto scan = [&](int (*fn)(int*, int))
        {
            if (!fn) return;
            int n = fn(buf, 512);
            for (int i = 0; i < n; ++i)
            {
                int e = buf[i];
                if (!exists(e) || isMine(e) || pw::dist(pos(e), c) > r) continue;
                out.push_back(e);
            }
        };
        if (peds) scan(shv::worldGetAllPeds);
        if (vehicles) scan(shv::worldGetAllVehicles);
        if (!shv::worldGetAllPeds && !loggedNoWorld)
        {
            loggedNoWorld = true;
            logLine(tag + ": this ScriptHookV has no worldGetAllPeds; area moves only affect the aimed target.");
        }
        if (!shv::worldGetAllPeds && exists(aimEntity) && !isMine(aimEntity) && pw::dist(pos(aimEntity), c) <= r)
            out.push_back(aimEntity);
        return out;
    }

    // The ped or vehicle being aimed at, or the closest one to the aim point.
    int pickTarget(float radius = 4.0f, bool vehicles = true)
    {
        if (exists(aimEntity) && !isMine(aimEntity) &&
            (IS_ENTITY_A_PED(aimEntity) || (vehicles && IS_ENTITY_A_VEHICLE(aimEntity))))
            return aimEntity;
        int best = 0;
        float bestD = radius;
        for (int e : nearby(target, radius, true, vehicles))
        {
            float d = pw::dist(pos(e), target);
            if (d < bestD) { bestD = d; best = e; }
        }
        return best;
    }

    // A ped on foot that the story doesn't need (or 0, with a hint shown).
    int pickPed(const std::string& moveName, float radius = 4.0f)
    {
        int t = pickTarget(radius, false);
        if (!t || !IS_ENTITY_A_PED(t) || IS_PED_A_PLAYER(t) || IS_PED_IN_ANY_VEHICLE(t, FALSE))
        {
            notify(moveName + ": aim at someone on foot.");
            return 0;
        }
        return t;
    }

    void fling(int e, Vec3 vel, int ragdollMs = 3000)
    {
        if (!exists(e)) return;
        if (IS_ENTITY_A_PED(e))
        {
            if (IS_PED_A_PLAYER(e) || IS_PED_IN_ANY_VEHICLE(e, FALSE)) return;
            SET_PED_TO_RAGDOLL(e, ragdollMs, ragdollMs, 0, FALSE, FALSE, FALSE);
        }
        SET_ENTITY_VELOCITY(e, vel.x, vel.y, vel.z);
    }

    void pushFrom(Vec3 c, float r, float power, float up = 3.0f, bool vehicles = true)
    {
        using namespace pw;
        for (int e : nearby(c, r, true, vehicles))
        {
            Vec3 d = flat(pos(e) - c);
            float k = 1.0f - 0.5f * dist(pos(e), c) / r;
            fling(e, d * (power * k) + Vec3{ 0, 0, up });
        }
    }

    // Things inside a cone in front of the player.
    std::vector<int> inCone(float r, float halfAngleDeg, bool vehicles)
    {
        using namespace pw;
        std::vector<int> out;
        float minDot = std::cos(halfAngleDeg * PI / 180.0f);
        Vec3 f = flat(dir);
        for (int e : nearby(origin, r, true, vehicles))
            if (dot(flat(pos(e) - origin), f) >= minDot) out.push_back(e);
        return out;
    }

    void pushCone(float r, float halfAngleDeg, float power, float up, bool vehicles)
    {
        using namespace pw;
        Vec3 f = flat(dir);
        for (int e : inCone(r, halfAngleDeg, vehicles)) fling(e, f * power + Vec3{ 0, 0, up });
    }

    void hurt(int ped, int amount)
    {
        if (!exists(ped) || !IS_ENTITY_A_PED(ped) || IS_PED_A_PLAYER(ped)) return;
        APPLY_DAMAGE_TO_PED(ped, (int)(amount * damageScale), FALSE, 0, joaat("WEAPON_UNARMED"));
    }

    void hold(int e, int ms, HoldMode mode, Vec3 center)
    {
        if (!exists(e)) return;
        for (HoldFx& h : holds)
            if (h.ent == e) { h.until = pw::now() + (DWORD)ms; h.mode = mode; h.center = center; return; }
        if (mode == FREEZE) FREEZE_ENTITY_POSITION(e, TRUE);
        holds.push_back({ e, pw::now() + (DWORD)ms, mode, center, 0 });
    }

    void releaseHold(const HoldFx& h)
    {
        using namespace pw;
        if (!exists(h.ent)) return;
        if (h.mode == FREEZE) FREEZE_ENTITY_POSITION(h.ent, FALSE);
        else if (h.mode == GATHER) fling(h.ent, Vec3{ frand(-3, 3), frand(-3, 3), -12.0f }, 4000);
        else fling(h.ent, Vec3{ frand(-8, 8), frand(-8, 8), 6.0f }, 4000);
    }

    void launch(int obj, Vec3 from, Vec3 d, float speed, float range, std::function<void(Vec3, int)> onHit,
                float spin = 0, std::function<void(Vec3)> trail = {}, float trailEvery = 0)
    {
        if (exists(obj))
        {
            SET_ENTITY_COLLISION(obj, FALSE, FALSE);
            FREEZE_ENTITY_POSITION(obj, TRUE);
        }
        shots.push_back({ obj, from, pw::norm(d), speed, range, spin, 0, trailEvery, 0, trail, onHit });
    }

    // Throws a visible prop at the crosshair.
    void throwProp(const std::string& models, float speed, float spin, Vec3 d, std::function<void(Vec3, int)> onHit)
    {
        int obj = prop(models, origin, Vec3{ 0, 0, 0 }, 15000);
        launch(obj, origin, d, speed, 120.0f, onHit, spin);
    }

    // A straight beam: bullets (visible or not) from the player to the aim point, with an effect along it.
    void beam(float range, const char* weapon, int damage, std::function<void(Vec3)> along_ = {}, float step = 3.0f)
    {
        using namespace pw;
        Vec3 hp; int he;
        probe(origin, origin + dir * range, me(), hp, he);
        bullet(origin, hp, weapon, damage, false);
        if (along_) along(origin + dir * 1.5f, hp, step, 20, along_);
    }

    void dash(float speed, int ms, std::function<void()> onEnd)
    {
        using namespace pw;
        Vec3 d = flat(dir);
        dashVel = d * speed + Vec3{ 0, 0, dir.z > 0.2f ? dir.z * speed * 0.5f : 1.0f };
        dashUntil = now() + (DWORD)ms;
        dashEnd = std::move(onEnd);
    }

    void meleeAround(Vec3 c, float r, int damage, float push)
    {
        using namespace pw;
        for (int e : nearby(c, r, true, false))
        {
            hurt(e, damage);
            fling(e, flat(pos(e) - c) * push + Vec3{ 0, 0, 2.0f }, 2500);
        }
    }

    // In front of the player, for punches and slashes.
    Vec3 frontOfMe(float d = 1.5f) { return pos(me()) + fwd(me()) * d; }

    // Moves the player (and keeps them on the ground).
    void teleportMe(Vec3 p)
    {
        using namespace pw;
        p.z = groundZ(p + Vec3{ 0, 0, 1.0f });
        SET_ENTITY_COORDS(me(), p.x, p.y, p.z, FALSE, FALSE, FALSE, FALSE);
    }

    void heal(int amount)
    {
        int p = me();
        int hp = std::min(GET_ENTITY_MAX_HEALTH(p), GET_ENTITY_HEALTH(p) + amount);
        SET_ENTITY_HEALTH(p, hp, 0, 0);
    }

    // Spawns an ally that fights for the player for `ms`. Models: comma-separated, first that loads.
    int summon(const std::string& models, Vec3 at, int ms, int health, const char* weapon = nullptr, int foe = 0)
    {
        for (size_t i = 0; i < clones.size();)
            if (!exists(clones[i]) || IS_ENTITY_DEAD(clones[i], FALSE)) clones.erase(clones.begin() + (long)i); else ++i;
        if (clones.size() >= 6) { notify("You already have 6 allies out."); return 0; }
        for (const std::string& name : pw::splitList(models))
        {
            Hash h = joaat(name.c_str());
            if (!IS_MODEL_IN_CDIMAGE(h) || !requestModel(h, 1500)) continue;
            at.z = groundZ(at + Vec3{ 0, 0, 1.0f });
            int ped = CREATE_PED(26, h, at.x, at.y, at.z, GET_ENTITY_HEADING(me()), FALSE, TRUE);
            SET_MODEL_AS_NO_LONGER_NEEDED(h);
            if (!exists(ped)) continue;
            if (health > 0) { SET_ENTITY_MAX_HEALTH(ped, health); SET_ENTITY_HEALTH(ped, health, 0, 0); }
            if (weapon) GIVE_WEAPON_TO_PED(ped, joaat(weapon), 250, FALSE, TRUE);
            SET_PED_AS_GROUP_MEMBER(ped, GET_PED_GROUP_INDEX(me()));
            SET_PED_RELATIONSHIP_GROUP_HASH(ped, joaat("PLAYER"));
            SET_PED_COMBAT_ABILITY(ped, 2);
            SET_PED_KEEP_TASK(ped, TRUE);
            if (exists(foe) && IS_ENTITY_A_PED(foe) && !IS_PED_A_PLAYER(foe)) TASK_COMBAT_PED(ped, foe, 0, 16);
            else TASK_COMBAT_HATED_TARGETS_AROUND_PED(ped, 60.0f, 0);
            puff(at);
            clones.push_back(ped);
            temps.push_back({ ped, pw::now() + (DWORD)ms });
            return ped;
        }
        return 0;
    }

    // Starts a domain: a circle of radius r around c that calls `each` on everyone inside and
    // `pulse` on the centre every `everyMs`, for `ms`. `timecycle` tints the screen meanwhile.
    void domain(const std::string& name, Vec3 c, float r, int ms, int everyMs, const char* timecycle,
                int red, int green, int blue, std::function<void(int)> each, std::function<void(Vec3)> pulse = {})
    {
        endDomain();
        dom.on = true;
        dom.name = name;
        dom.timecycle = timecycle ? timecycle : "";
        dom.c = onGround(c);
        dom.r = r;
        dom.until = pw::now() + (DWORD)ms;
        dom.next = 0;
        dom.everyMs = everyMs;
        dom.red = red; dom.green = green; dom.blue = blue;
        dom.each = std::move(each);
        dom.pulse = std::move(pulse);
        if (!dom.timecycle.empty()) { SET_TIMECYCLE_MODIFIER(dom.timecycle.c_str()); SET_TIMECYCLE_MODIFIER_STRENGTH(0.8f); }
        screenFx("DMT_flight", 1000);
        shake(0.5f);
        notify("~p~" + name);
    }

    void endDomain()
    {
        if (!dom.on) return;
        dom.on = false;
        if (!dom.timecycle.empty()) CLEAR_TIMECYCLE_MODIFIER();
        dom.each = nullptr;
        dom.pulse = nullptr;
    }

    // ------------------------------------------------------------------ hand prop

    void dropHandProp()
    {
        deleteEntity(handProp);
        handOwner = 0;
        handHeld = -1;
    }

    void attachHandProp(int p)
    {
        if (equipped < 0) return;
        int h = weapons[(size_t)equipped].held;
        if (h < 0 || h >= (int)held.size()) { if (handProp) dropHandProp(); return; }
        if (exists(handProp) && handOwner == p && handHeld == h) return;
        dropHandProp();
        Vec3 at = pos(p) + Vec3{ 0, 0, 2.0f };
        for (const std::string& name : pw::splitList(held[(size_t)h].models))
        {
            Hash m = joaat(name.c_str());
            if (!requestModel(m, 800)) continue;
            handProp = CREATE_OBJECT(m, at.x, at.y, at.z, FALSE, TRUE, FALSE);
            SET_MODEL_AS_NO_LONGER_NEEDED(m);
            if (exists(handProp)) break;
        }
        handOwner = p;
        handHeld = h;
        if (!exists(handProp)) return;
        const Pose& o = held[(size_t)h].pose;
        int bone = GET_PED_BONE_INDEX(p, held[(size_t)h].wrist ? pw::BONE_SKEL_R_HAND : pw::BONE_PH_R_HAND);
        SET_ENTITY_COLLISION(handProp, FALSE, FALSE);
        ATTACH_ENTITY_TO_ENTITY(handProp, p, bone, o.x, o.y, o.z, o.rx, o.ry, o.rz, FALSE, FALSE, FALSE, FALSE, 2, TRUE, 0);
    }

    // Binds <key>Models, <key>X ... <key>RotZ for every hand prop slot.
    void bindHeld(const char* section)
    {
        for (HeldSlot& s : held)
        {
            std::string n = s.key;
            std::string defModels = s.models;
            Pose d = s.pose;
            bindString(section, (n + "Models").c_str(), &s.models, defModels.c_str());
            bindFloat(section, (n + "X").c_str(), &s.pose.x, d.x);
            bindFloat(section, (n + "Y").c_str(), &s.pose.y, d.y);
            bindFloat(section, (n + "Z").c_str(), &s.pose.z, d.z);
            bindFloat(section, (n + "RotX").c_str(), &s.pose.rx, d.rx);
            bindFloat(section, (n + "RotY").c_str(), &s.pose.ry, d.ry);
            bindFloat(section, (n + "RotZ").c_str(), &s.pose.rz, d.rz);
        }
    }

    void heldMenu(Menu& props)
    {
        auto r = [this] { dropHandProp(); };
        for (HeldSlot& h : held)
        {
            Menu& s = props.submenu(h.key);
            s.text("Model names", &h.models, 120, r, "Comma-separated prop names; the first that loads is used.");
            s.number("X", &h.pose.x, -0.5f, 0.5f, 0.01f, r);
            s.number("Y", &h.pose.y, -0.5f, 0.5f, 0.01f, r);
            s.number("Z", &h.pose.z, -0.5f, 0.5f, 0.01f, r);
            s.number("Rotation X", &h.pose.rx, -180.0f, 180.0f, 5.0f, r);
            s.number("Rotation Y", &h.pose.ry, -180.0f, 180.0f, 5.0f, r);
            s.number("Rotation Z", &h.pose.rz, -180.0f, 180.0f, 5.0f, r);
        }
    }

    // ------------------------------------------------------------------ setup

    virtual void buildArsenal() = 0;
    // Extra models to start loading when a weapon is equipped.
    virtual std::string preloadModels() { return ""; }

    std::string moveList(const Weapon& w)
    {
        std::string list;
        for (const Move& j : w.moves) list += (list.empty() ? "" : ", ") + j.name;
        return list;
    }

    // Call at the end of load(), after buildArsenal(). groupLabel() gives each weapon's group
    // name in the weapon wheel list (left/right there jumps between groups).
    // `rank` orders modules in that list; `borrow` = false keeps them out of borrow mode.
    void registerWheel(std::function<std::string(const Weapon&)> groupLabel, int rank = 0, bool borrow = true)
    {
        for (Weapon& w : weapons) w.wheelIndex = wheelRegister(w.name, moveList(w), groupLabel(w), rank, borrow);
    }

    // ------------------------------------------------------------------ equip

    void preload()
    {
        for (const char* a : { "core", "scr_rcbarry1", "scr_rcbarry2" }) REQUEST_NAMED_PTFX_ASSET(a);
        for (const char* w : { "WEAPON_STUNGUN", "WEAPON_RAILGUN", "WEAPON_RAYPISTOL", "WEAPON_SNIPERRIFLE", "WEAPON_PISTOL" })
            REQUEST_WEAPON_ASSET(joaat(w), 31, 0);
        std::string all = preloadModels();
        for (const HeldSlot& h : held) all += "," + h.models;
        for (const std::string& m : pw::splitList(all))
        {
            Hash h = joaat(m.c_str());
            if (IS_MODEL_IN_CDIMAGE(h)) REQUEST_MODEL(h);
        }
    }

    void equip(int index)
    {
        if (index < 0 || index >= (int)weapons.size()) return;
        int p = me();
        if (IS_PED_IN_ANY_VEHICLE(p, FALSE)) { notify(tag + ": get out of the vehicle first."); return; }
        bool first = equipped < 0;
        equipped = index;
        Hash proxy = wheelProxy(weapons[(size_t)index].wheelIndex);
        if (GET_SELECTED_PED_WEAPON(p) != (proxy ? proxy : joaat("WEAPON_UNARMED"))) equipGraceUntil = pw::now() + 1000;  // the switch can take a moment
        wheelSelect(weapons[(size_t)index].wheelIndex);
        preload();
        attachHandProp(p);
        Weapon& w = weapons[(size_t)index];
        if (first)
            notify("~o~" + w.name + "~s~ ready. ~y~Attack~s~ = use, ~y~Reload~s~ = next " + moveWord + ".");
        else
            notify("~o~" + w.name + "~s~: " + w.moves[(size_t)w.current].name);
    }

    void unequip(const char* why = nullptr)
    {
        if (equipped < 0) return;
        wheelPutAway(weapons[(size_t)equipped].wheelIndex);
        equipped = -1;
        dropHandProp();
        if (why) notify(why);
    }

    // Removes every lingering effect (props, fires, frozen people, allies, buffs, domains).
    void cleanup()
    {
        timers.clear();
        for (Projectile& s : shots) deleteEntity(s.obj);
        shots.clear();
        for (HoldFx& h : holds) if (exists(h.ent)) FREEZE_ENTITY_POSITION(h.ent, FALSE);
        holds.clear();
        for (TempEntity& t : temps) deleteEntity(t.ent);
        temps.clear();
        clones.clear();
        for (TempFire& f : fires) REMOVE_SCRIPT_FIRE(f.id);
        fires.clear();
        endDomain();
        slowUntil = armorUntil = shieldUntil = fireproofUntil = dashUntil = regenUntil = 0;
        updateBuffs();
    }

    // ------------------------------------------------------------------ per-frame updates

    void updateTimers()
    {
        DWORD t = pw::now();
        for (size_t i = 0; i < timers.size();)
        {
            if ((int)(t - timers[i].at) >= 0)
            {
                std::function<void()> fn = std::move(timers[i].fn);
                timers.erase(timers.begin() + (long)i);
                fn();
            }
            else ++i;
        }
        for (size_t i = 0; i < temps.size();)
            if ((int)(t - temps[i].until) >= 0 || !exists(temps[i].ent)) { deleteEntity(temps[i].ent); temps.erase(temps.begin() + (long)i); }
            else ++i;
        for (size_t i = 0; i < fires.size();)
            if ((int)(t - fires[i].until) >= 0) { REMOVE_SCRIPT_FIRE(fires[i].id); fires.erase(fires.begin() + (long)i); }
            else ++i;
    }

    void updateHolds()
    {
        using namespace pw;
        DWORD t = now();
        for (size_t i = 0; i < holds.size();)
        {
            HoldFx& h = holds[i];
            if (!exists(h.ent) || (int)(t - h.until) >= 0)
            {
                HoldFx done = h;
                holds.erase(holds.begin() + (long)i);
                releaseHold(done);
                continue;
            }
            if (h.mode != FREEZE)
            {
                if (IS_ENTITY_A_PED(h.ent) && t >= h.nextRagdoll && !IS_PED_IN_ANY_VEHICLE(h.ent, FALSE))
                {
                    SET_PED_TO_RAGDOLL(h.ent, 1500, 1500, 0, FALSE, FALSE, FALSE);
                    h.nextRagdoll = t + 1000;
                }
                Vec3 p = pos(h.ent), to = h.center - p;
                Vec3 v;
                if (h.mode == GATHER)
                {
                    float d = len(to);
                    v = norm(to) * std::min(12.0f, d * 1.5f);
                }
                else
                {
                    Vec3 radial = flat(to), tangent{ -radial.y, radial.x, 0 };
                    float height = p.z - h.center.z;
                    v = tangent * 9.0f + radial * 3.0f + Vec3{ 0, 0, height < 10.0f ? 4.0f : 0.5f };
                }
                SET_ENTITY_VELOCITY(h.ent, v.x, v.y, v.z);
            }
            ++i;
        }
    }

    void updateShots(float dt)
    {
        using namespace pw;
        for (size_t i = 0; i < shots.size();)
        {
            Projectile& s = shots[i];
            float step = s.speed * dt;
            Vec3 next = s.pos + s.dir * step;
            Vec3 hp; int he;
            bool hit = probe(s.pos, next, me(), hp, he);
            s.left -= step;
            if (hit || s.left <= 0)
            {
                Projectile done = s;
                shots.erase(shots.begin() + (long)i);
                deleteEntity(done.obj);
                if (done.hit) done.hit(hit ? hp : next, he);
                continue;
            }
            if (s.trail)
            {
                s.sinceTrail += step;
                if (s.sinceTrail >= s.trailEvery) { s.sinceTrail = 0; s.trail(next); }
            }
            s.pos = next;
            if (exists(s.obj))
            {
                SET_ENTITY_COORDS_NO_OFFSET(s.obj, next.x, next.y, next.z, FALSE, FALSE, FALSE);
                float pitch = std::asin(std::max(-1.0f, std::min(1.0f, s.dir.z))) * 180.0f / PI;
                float yaw = yawOf(s.dir);
                s.rot += s.spin * dt;
                if (s.spin != 0) SET_ENTITY_ROTATION(s.obj, 90.0f, 0, yaw + s.rot, 2, TRUE);
                else SET_ENTITY_ROTATION(s.obj, pitch - 90.0f, 0, yaw, 2, TRUE);
            }
            ++i;
        }
    }

    void updateDomain()
    {
        if (!dom.on) return;
        DWORD t = pw::now();
        if ((int)(t - dom.until) >= 0) { std::string n = dom.name; endDomain(); notify(n + " ~s~collapses."); return; }
        DRAW_MARKER(1, dom.c.x, dom.c.y, dom.c.z - 1.0f, 0, 0, 0, 0, 0, 0, dom.r * 2, dom.r * 2, 4.0f,
                    dom.red, dom.green, dom.blue, 60, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
        if ((int)(t - dom.next) < 0) return;
        dom.next = t + (DWORD)dom.everyMs;
        // Copies: a callback may start a new domain or clean everything up.
        std::function<void(int)> each = dom.each;
        std::function<void(Vec3)> pulse = dom.pulse;
        Vec3 c = dom.c;
        float r = dom.r;
        if (pulse) pulse(c);
        if (each) for (int e : nearby(c, r)) each(e);
    }

    void updateBuffs()
    {
        DWORD t = pw::now();
        int p = me();
        int pl = PLAYER_ID();

        bool slow = t < slowUntil;
        if (slow != slowOn) { SET_TIME_SCALE(slow ? 0.4f : 1.0f); slowOn = slow; }

        bool armor = t < armorUntil;
        if (armor != armorOn)
        {
            SET_RUN_SPRINT_MULTIPLIER_FOR_PLAYER(pl, armor ? 1.49f : 1.0f);
            SET_PLAYER_MELEE_WEAPON_DAMAGE_MODIFIER(pl, armor ? 5.0f : 1.0f, TRUE);
            armorOn = armor;
        }
        if (armor)
        {
            SET_SUPER_JUMP_THIS_FRAME(pl);
            if (t >= nextArmorFx) { sparks(pos(p), 1.0f); nextArmorFx = t + 400; }
        }

        bool shield = t < shieldUntil;
        if (shield != shieldOn) { SET_ENTITY_INVINCIBLE(p, shield, FALSE); shieldOn = shield; }
        if (shield && t >= nextShieldPush)
        {
            pushFrom(pos(p), 5.0f, 14, 3);
            nextShieldPush = t + 300;
        }

        if (t < regenUntil && t >= nextRegen) { heal(8); nextRegen = t + 250; }

        bool proofs = (equipped >= 0 && protectMe) || t < fireproofUntil || shield;
        if (proofs != proofsOn || (proofs && proofPed != p))
        {
            if (proofPed != p && exists(proofPed)) SET_ENTITY_PROOFS(proofPed, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE);
            SET_ENTITY_PROOFS(p, FALSE, proofs, proofs, FALSE, FALSE, proofs, FALSE, FALSE);
            proofsOn = proofs;
            proofPed = p;
        }

        if (t < dashUntil)
            SET_ENTITY_VELOCITY(p, dashVel.x, dashVel.y, dashVel.z);
        else if (dashEnd)
        {
            std::function<void()> fn = std::move(dashEnd);
            dashEnd = nullptr;
            fn();
        }
    }

    // ------------------------------------------------------------------ casting

    void cast()
    {
        Weapon& w = weapons[(size_t)equipped];
        Move& j = w.moves[(size_t)w.current];
        DWORD t = pw::now();
        if ((int)(t - readyAt) < 0) return;
        if ((int)(t - j.readyAt) < 0)
        {
            PLAY_SOUND_FRONTEND(-1, "ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            readyAt = t + 300;
            return;
        }
        if (!infiniteEnergy && energy < (float)j.cost)
        {
            PLAY_SOUND_FRONTEND(-1, "ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            notify("Not enough " + energyName + " for ~o~" + j.name + "~s~.");
            readyAt = t + 500;
            return;
        }
        if (!infiniteEnergy) energy -= (float)j.cost;
        j.readyAt = t + (DWORD)j.cooldownMs;
        readyAt = t + 250;  // short pause between any two moves
        aim(150.0f);
        j.cast();
    }

    void nextMove()
    {
        Weapon& w = weapons[(size_t)equipped];
        w.current = (w.current + 1) % (int)w.moves.size();
        PLAY_SOUND_FRONTEND(-1, "NAV_LEFT_RIGHT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
    }

    void nextWeapon(int step)
    {
        int n = (int)weapons.size();
        equip(((equipped + step) % n + n) % n);
    }

    static void hudText(const std::string& s, float x, float y, float scale, int justify, int r = 255, int g = 255, int b = 255)
    {
        SET_TEXT_FONT(4);
        SET_TEXT_SCALE(0.0f, scale);
        SET_TEXT_COLOUR(r, g, b, 255);
        SET_TEXT_JUSTIFICATION(justify);
        SET_TEXT_WRAP(0.0f, 0.985f);
        SET_TEXT_OUTLINE();
        BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
        ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(s.substr(0, 99).c_str());
        END_TEXT_COMMAND_DISPLAY_TEXT(x, y, 0);
    }

    void drawHud()
    {
        Weapon& w = weapons[(size_t)equipped];
        Move& j = w.moves[(size_t)w.current];
        // crosshair
        DRAW_RECT(0.5f, 0.5f, 0.0025f, 0.0045f, 255, 255, 255, 220, FALSE);

        const float x = 0.985f, y = 0.80f;
        hudText(w.name, x, y, 0.42f, 2, accentR, accentG, accentB);
        hudText(j.name + "  (" + std::to_string(w.current + 1) + "/" + std::to_string(w.moves.size()) + ")", x, y + 0.03f, 0.5f, 2);
        int wait = (int)(j.readyAt - pw::now());
        std::string info = j.cost ? std::to_string(j.cost) + " " + energyName : std::string("free");
        if (wait > 0) info += "  ~r~ready in " + std::to_string((wait + 999) / 1000) + " s";
        if (dom.on) info += "  ~p~" + dom.name;
        hudText(info, x, y + 0.065f, 0.35f, 2, 200, 200, 200);

        float frac = infiniteEnergy ? 1.0f : std::max(0.0f, std::min(1.0f, energy / energyMax));
        const float bw = 0.12f, bh = 0.009f, bx = x - bw / 2, by = y + 0.1f;
        DRAW_RECT(bx, by, bw, bh, 0, 0, 0, 170, FALSE);
        DRAW_RECT(x - bw + bw * frac / 2, by, bw * frac, bh, barR, barG, barB, 230, FALSE);
    }

    static bool gameWheelOpen() { return IS_CONTROL_PRESSED(0, 37) || IS_DISABLED_CONTROL_PRESSED(0, 37); }

    void disableControls()
    {
        using namespace pw;
        for (int c : { CTRL_ATTACK, CTRL_ATTACK2, CTRL_RELOAD, CTRL_MELEE_LIGHT, CTRL_MELEE_HEAVY, CTRL_MELEE_ALT,
                       CTRL_MELEE_BLOCK, CTRL_MELEE_ATTACK1, CTRL_MELEE_ATTACK2 })
            DISABLE_CONTROL_ACTION(0, c, TRUE);
        if (wheelSwitch && !gameWheelOpen())  // the open weapon wheel needs its scrolling
            for (int c : { CTRL_WHEEL_NEXT, CTRL_WHEEL_PREV, CTRL_SELECT_NEXT, CTRL_SELECT_PREV, CTRL_PREV_WEAPON, CTRL_NEXT_WEAPON })
                DISABLE_CONTROL_ACTION(0, c, TRUE);
    }

    void tickEquipped(float dt)
    {
        using namespace pw;
        int p = me();
        if (!exists(p) || IS_PED_DEAD_OR_DYING(p, TRUE)) { unequip(); return; }
        Hash proxy = wheelProxy(weapons[(size_t)equipped].wheelIndex);
        if (GET_SELECTED_PED_WEAPON(p) != (proxy ? proxy : joaat("WEAPON_UNARMED")) && (int)(now() - equipGraceUntil) >= 0)
        {
            unequip();
            return;
        }
        bool blocked = IS_CUTSCENE_PLAYING() || IS_PLAYER_SWITCH_IN_PROGRESS() || IS_PED_IN_ANY_VEHICLE(p, TRUE);
        if (blocked) { dropHandProp(); return; }

        attachHandProp(p);
        if (!infiniteEnergy) energy = std::min(energyMax, energy + energyRegen * dt);
        if (noWanted && !GET_MISSION_FLAG() && GET_PLAYER_WANTED_LEVEL(PLAYER_ID()) > 0) CLEAR_PLAYER_WANTED_LEVEL(PLAYER_ID());

        disableControls();
        if (showHud) drawHud();
        if (g_menusOpen > 0 || IS_PAUSE_MENU_ACTIVE() || gameWheelOpen()) return;

        if (IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_ATTACK)) cast();
        if (IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_RELOAD)) nextMove();
        if (wheelSwitch)
        {
            if (IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_WHEEL_NEXT) || IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_NEXT_WEAPON)) nextWeapon(1);
            else if (IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_WHEEL_PREV) || IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_PREV_WEAPON)) nextWeapon(-1);
        }
    }

    // Shared menu entries: energy, damage, safety, HUD, clean-up.
    void safetyMenu(Menu& c, const std::string& energyLabel, const std::string& protectHelp, const std::string& policeHelp)
    {
        c.toggle("Infinite " + energyLabel, &infiniteEnergy);
        c.number("Max " + energyLabel, &energyMax, 20.0f, 500.0f, 10.0f, [this] { energy = std::min(energy, energyMax); });
        c.number(energyLabel + " regen / second", &energyRegen, 0.0f, 100.0f, 1.0f);
        c.number("Damage multiplier", &damageScale, 0.1f, 5.0f, 0.1f);
        c.toggle("Protect me from my " + moveWord, &protectMe, {}, protectHelp);
        c.toggle("Police ignore the chaos", &noWanted, {}, policeHelp);
        c.toggle("Mouse wheel switches weapons", &wheelSwitch);
        c.toggle("Show HUD", &showHud);
        c.action("Clean up all effects", [this] { cleanup(); notify(tag + ": effects cleared."); },
                 "Removes walls, props, fires, allies and domains, and frees anyone frozen.");
    }

public:
    void tick() override
    {
        DWORD t = pw::now();
        float dt = lastTick ? (float)(t - lastTick) / 1000.0f : 0.0f;
        if (dt > 0.1f) dt = 0.1f;
        lastTick = t;

        updateTimers();
        updateShots(dt);
        updateHolds();
        updateDomain();
        updateBuffs();

        // Picked from the weapon wheel?
        int heldIdx = wheelHeld();
        if (heldIdx >= 0)
            for (int i = 0; i < (int)weapons.size(); ++i)
                if (weapons[(size_t)i].wheelIndex == heldIdx && i != equipped && !IS_PED_IN_ANY_VEHICLE(me(), FALSE)) { equip(i); break; }

        if (equipped >= 0) tickEquipped(dt);
    }
};
