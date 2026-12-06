// Ninja Arts - anime-style ninja powers you equip like weapons from the F7 menu.
//
//   Ninja tools:      Kunai, Shuriken, Katana (held in your hand)
//   Elemental scrolls: Fire, Water, Lightning, Wind, Earth (a scroll in your hand, 5 jutsu each)
//   Kekkei Genkai rings: Sharingan, Rinnegan, Wood, Ice, Lava (a ring/bracelet on your hand, 5 each)
//
// Each one sits in the handgun section of the weapon wheel (see weapon_wheel.h) and can also be
// equipped from the menu. While one is out: Attack = cast the current jutsu, Reload = next
// jutsu, mouse wheel (weapon next/prev) = next ninja weapon. Picking a real weapon puts it away.
// Everything is built from the game's own explosions, fires, bullets, props and physics.
#include "../common/module.h"
#include "../common/weapon_wheel.h"
#include <functional>

namespace
{
const float PI = 3.14159265f;

// Game controls (not keyboard keys, so they follow the player's bindings and work on a pad).
const int CTRL_WHEEL_NEXT = 14, CTRL_WHEEL_PREV = 15, CTRL_SELECT_NEXT = 16, CTRL_SELECT_PREV = 17;
const int CTRL_ATTACK = 24, CTRL_RELOAD = 45, CTRL_MELEE_LIGHT = 140, CTRL_MELEE_HEAVY = 141;
const int CTRL_MELEE_ALT = 142, CTRL_MELEE_BLOCK = 143, CTRL_ATTACK2 = 257, CTRL_MELEE_ATTACK1 = 263;
const int CTRL_MELEE_ATTACK2 = 264, CTRL_PREV_WEAPON = 261, CTRL_NEXT_WEAPON = 262;

// Explosion types (eExplosionTag).
const int EXP_GRENADE = 0, EXP_MOLOTOV = 3, EXP_DIR_FLAME = 12, EXP_WATER = 13, EXP_BULLET = 18;
const int EXP_EXTINGUISHER = 24, EXP_FLAME_BURST = 30, EXP_RAILGUN = 36, EXP_SNOWBALL = 39;

const int BONE_PH_R_HAND = 28422, BONE_SKEL_R_HAND = 57005;

inline Vec3 operator+(Vec3 a, Vec3 b) { return Vec3{ a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return Vec3{ a.x - b.x, a.y - b.y, a.z - b.z }; }
inline Vec3 operator*(Vec3 a, float k) { return Vec3{ a.x * k, a.y * k, a.z * k }; }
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
inline float frand(float a, float b) { return a + (b - a) * (float)std::rand() / (float)RAND_MAX; }

DWORD now() { return GetTickCount(); }

std::vector<std::string> splitList(const std::string& raw)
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

class NinjaArts : public Module
{
    // ------------------------------------------------------------------ data

    enum Held { SCROLL, KUNAI, SHURIKEN, KATANA, RING, HELD_COUNT };

    struct Jutsu
    {
        std::string name;
        int cost, cooldownMs;
        std::function<void()> cast;
        DWORD readyAt;
    };

    struct Weapon
    {
        std::string name, group;
        Held held;
        std::vector<Jutsu> jutsu;
        int current = 0;
        int wheelIndex = -1;
    };

    struct Pose { float x, y, z, rx, ry, rz; };

    std::vector<Weapon> weapons;
    int equipped = -1;
    int handProp = 0, handOwner = 0, handHeld = -1;

    // settings
    float chakraMax = 100, chakraRegen = 8, damageScale = 1.0f;
    bool infiniteChakra = false, protectMe = true, noWanted = true, wheelSwitch = true, showHud = true;
    std::string heldModels[HELD_COUNT];
    Pose poses[HELD_COUNT];
    std::string rockModels, logModels, treeModels, iceModels;

    // state
    float chakra = 100;
    DWORD lastTick = 0, readyAt = 0, equipGraceUntil = 0;
    bool loggedNoWorld = false, proofsOn = false;
    int proofPed = 0;

    // Cast context, filled right before a jutsu runs.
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

    std::vector<Timed> timers;
    std::vector<TempEntity> temps;
    std::vector<TempFire> fires;
    std::vector<HoldFx> holds;
    std::vector<Projectile> shots;
    std::vector<int> clones;

    DWORD dashUntil = 0, slowUntil = 0, armorUntil = 0, susanooUntil = 0, fireproofUntil = 0;
    Vec3 dashVel{};
    std::function<void()> dashEnd;
    bool slowOn = false, armorOn = false, susanooOn = false;
    DWORD nextSusanooPush = 0, nextArmorFx = 0;

    void after(int ms, std::function<void()> fn) { timers.push_back({ now() + (DWORD)ms, std::move(fn) }); }

    // ------------------------------------------------------------------ helpers

    static int me() { return PLAYER_PED_ID(); }
    static Vec3 pos(int e) { return toVec(GET_ENTITY_COORDS(e, TRUE)); }

    Vec3 camDir()
    {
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
        int p = me();
        Vec3 cam = toVec(GET_GAMEPLAY_CAM_COORD());
        Vec3 cd = camDir();
        Vec3 hitPos; int hitEnt;
        probe(cam, cam + cd * range, p, hitPos, hitEnt);
        target = hitPos;
        aimEntity = hitEnt;
        Vec3 fwd = toVec(GET_ENTITY_FORWARD_VECTOR(p));
        origin = pos(p) + fwd * 0.7f + Vec3{ 0, 0, 0.4f };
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

    void boom(Vec3 p, int type, float scale = 1.0f, bool invisible = false, float shake = 0.3f)
    {
        ADD_OWNED_EXPLOSION(me(), p.x, p.y, p.z, type, scale * damageScale, TRUE, invisible, shake);
    }

    // A chain of effects from a to b, one every `step` metres, `ms` apart.
    void along(Vec3 a, Vec3 b, float step, int ms, std::function<void(Vec3)> fn, int startMs = 0)
    {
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
        fires.push_back({ id, now() + (DWORD)ms });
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

    // Spawns a temporary prop from a comma-separated list of model names (first one that loads).
    int prop(const std::string& models, Vec3 p, Vec3 rot, int ms, bool frozen = true)
    {
        for (const std::string& name : splitList(models))
        {
            Hash h = joaat(name.c_str());
            if (!requestModel(h, 600)) continue;
            int e = CREATE_OBJECT(h, p.x, p.y, p.z, FALSE, TRUE, !frozen);
            if (!exists(e)) continue;
            SET_ENTITY_ROTATION(e, rot.x, rot.y, rot.z, 2, TRUE);
            if (frozen) FREEZE_ENTITY_POSITION(e, TRUE);
            temps.push_back({ e, now() + (DWORD)ms });
            return e;
        }
        return 0;
    }

    // Spawns a prop below the ground and slides it up into place.
    int riseProp(const std::string& models, Vec3 groundPos, float yawDeg, float pitch, int ms, float depth = 2.5f)
    {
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

    // Peds and/or vehicles within `r` of `c`, never the player, their car or their clones.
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
                if (!exists(e) || isMine(e) || dist(pos(e), c) > r) continue;
                out.push_back(e);
            }
        };
        if (peds) scan(shv::worldGetAllPeds);
        if (vehicles) scan(shv::worldGetAllVehicles);
        if (!shv::worldGetAllPeds && !loggedNoWorld)
        {
            loggedNoWorld = true;
            logLine("NinjaArts: this ScriptHookV has no worldGetAllPeds; area jutsu only affect the aimed target.");
        }
        if (!shv::worldGetAllPeds && exists(aimEntity) && !isMine(aimEntity) && dist(pos(aimEntity), c) <= r)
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
            float d = dist(pos(e), target);
            if (d < bestD) { bestD = d; best = e; }
        }
        return best;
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
        for (int e : nearby(c, r, true, vehicles))
        {
            Vec3 d = flat(pos(e) - c);
            float k = 1.0f - 0.5f * dist(pos(e), c) / r;
            fling(e, d * (power * k) + Vec3{ 0, 0, up });
        }
    }

    // Pushes things inside a cone in front of the player.
    void pushCone(float r, float halfAngleDeg, float power, float up, bool vehicles)
    {
        float minDot = std::cos(halfAngleDeg * PI / 180.0f);
        Vec3 f = flat(dir);
        for (int e : nearby(origin, r, true, vehicles))
        {
            Vec3 to = flat(pos(e) - origin);
            if (dot(to, f) < minDot) continue;
            fling(e, f * power + Vec3{ 0, 0, up });
        }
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
            if (h.ent == e) { h.until = now() + (DWORD)ms; h.mode = mode; h.center = center; return; }
        if (mode == FREEZE) FREEZE_ENTITY_POSITION(e, TRUE);
        holds.push_back({ e, now() + (DWORD)ms, mode, center, 0 });
    }

    void releaseHold(const HoldFx& h)
    {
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
        shots.push_back({ obj, from, norm(d), speed, range, spin, 0, trailEvery, 0, trail, onHit });
    }

    // Throws a visible prop (kunai, shuriken, rock...) at the crosshair.
    void throwProp(const std::string& models, float speed, float spin, Vec3 d, std::function<void(Vec3, int)> onHit)
    {
        int obj = prop(models, origin, Vec3{ 0, 0, 0 }, 15000);
        launch(obj, origin, d, speed, 120.0f, onHit, spin);
    }

    void dash(float speed, int ms, std::function<void()> onEnd)
    {
        Vec3 d = flat(dir);
        dashVel = d * speed + Vec3{ 0, 0, dir.z > 0.2f ? dir.z * speed * 0.5f : 1.0f };
        dashUntil = now() + (DWORD)ms;
        dashEnd = std::move(onEnd);
    }

    void meleeAround(Vec3 c, float r, int damage, float push)
    {
        for (int e : nearby(c, r, true, false))
        {
            hurt(e, damage);
            fling(e, flat(pos(e) - c) * push + Vec3{ 0, 0, 2.0f }, 2500);
        }
    }

    // ------------------------------------------------------------------ the arsenal

    Weapon& add(const char* name, const char* group, Held held)
    {
        weapons.push_back(Weapon{});
        weapons.back().name = name;
        weapons.back().group = group;
        weapons.back().held = held;
        return weapons.back();
    }

    void buildArsenal()
    {
        weapons.clear();
        auto J = [](Weapon& w, const char* n, int cost, int cd, std::function<void()> fn) { w.jutsu.push_back({ n, cost, cd, fn, 0 }); };

        // --- Ninja tools ---------------------------------------------------------------
        Weapon& kunai = add("Kunai", "tool", KUNAI);
        J(kunai, "Throw Kunai", 0, 350, [this] {
            Vec3 d = dir;
            throwProp(heldModels[KUNAI], 45, 0, d, [this, d](Vec3 p, int e) {
                bullet(p - d * 0.6f, p + d * 0.4f, "WEAPON_PISTOL", 45, true);
                hurt(e, 20);
            });
        });
        J(kunai, "Paper Bomb Kunai", 10, 1200, [this] {
            Vec3 d = dir;
            throwProp(heldModels[KUNAI], 40, 0, d, [this, d](Vec3 p, int) {
                int stuck = prop(heldModels[KUNAI], p - d * 0.15f, Vec3{ 0, 0, 0 }, 1600);
                sparks(p, 0.6f);
                after(1500, [this, p, stuck]() mutable { deleteEntity(stuck); boom(p, EXP_GRENADE, 1.0f, false, 0.6f); });
            });
        });
        J(kunai, "Flying Thunder God", 15, 1500, [this] {
            Vec3 d = dir;
            throwProp(heldModels[KUNAI], 60, 0, d, [this, d](Vec3 p, int) {
                Vec3 dest = p - flat(d) * 1.0f;
                dest.z = groundZ(dest + Vec3{ 0, 0, 1.0f });
                puff(pos(me()));
                after(150, [this, dest] {
                    SET_ENTITY_COORDS(me(), dest.x, dest.y, dest.z, FALSE, FALSE, FALSE, FALSE);
                    puff(dest);
                });
            });
        });

        Weapon& shur = add("Shuriken", "tool", SHURIKEN);
        auto shuriken = [this](Vec3 d) {
            throwProp(heldModels[SHURIKEN], 40, 1500, d, [this, d](Vec3 p, int e) {
                bullet(p - d * 0.6f, p + d * 0.4f, "WEAPON_PISTOL", 30, true);
                hurt(e, 15);
            });
        };
        J(shur, "Shuriken", 0, 250, [this, shuriken] { shuriken(dir); });
        J(shur, "Shuriken Volley", 5, 700, [this, shuriken] { for (float a : { -8.0f, 0.0f, 8.0f }) shuriken(yawBy(dir, a)); });
        J(shur, "Shadow Shuriken Storm", 20, 2000, [this, shuriken] {
            Vec3 d = dir;
            for (int i = 0; i < 12; ++i)
                after(i * 40, [shuriken, d, i] { shuriken(yawBy(d, -30.0f + 60.0f * i / 11.0f)); });
        });

        Weapon& kat = add("Katana", "tool", KATANA);
        J(kat, "Dash Slash", 5, 800, [this] {
            dash(22, 260, [this] { meleeAround(pos(me()) + toVec(GET_ENTITY_FORWARD_VECTOR(me())), 2.8f, 70, 6); });
        });
        J(kat, "Whirlwind Slash", 15, 1500, [this] { meleeAround(pos(me()), 4.5f, 55, 9); puff(pos(me()), 0.6f); });
        J(kat, "Lightning Edge", 25, 2000, [this] {
            dash(28, 260, [this] {
                Vec3 c = pos(me());
                sparks(c, 1.5f);
                FORCE_LIGHTNING_FLASH();
                for (int e : nearby(c, 4.5f, true, false))
                {
                    bullet(pos(e) + Vec3{ 0, 0, 1.0f }, pos(e), "WEAPON_STUNGUN", 1, true);
                    hurt(e, 60);
                }
            });
        });

        // --- Elemental scrolls ---------------------------------------------------------
        Weapon& fireS = add("Fire Scroll", "scroll", SCROLL);
        J(fireS, "Great Fireball", 15, 600, [this] {
            launch(0, origin + dir * 2.0f, dir, 35, 80, [this](Vec3 p, int) {
                boom(p, EXP_GRENADE, 0.8f, false, 0.5f);
                boom(p, EXP_MOLOTOV, 1.0f);
            }, 0, [this](Vec3 p) { boom(p, EXP_MOLOTOV, 0.2f, false, 0.0f); }, 4.0f);
        });
        J(fireS, "Phoenix Flowers", 20, 900, [this] {
            for (float a : { -20.0f, -10.0f, 0.0f, 10.0f, 20.0f })
                launch(0, origin + dir * 1.5f, yawBy(dir, a), 30, 60, [this](Vec3 p, int) { boom(p, EXP_MOLOTOV, 0.6f); },
                       0, [this](Vec3 p) { boom(p, EXP_FLAME_BURST, 0.1f, false, 0.0f); }, 6.0f);
        });
        J(fireS, "Dragon Flame", 30, 1500, [this] {
            Vec3 end = origin + dir * std::min(30.0f, dist(origin, target));
            along(origin + dir * 2.5f, end, 2.0f, 45, [this](Vec3 p) { boom(p, EXP_DIR_FLAME, 1.0f, false, 0.1f); });
            after(700, [this, end] { boom(end, EXP_MOLOTOV, 1.0f); });
        });
        J(fireS, "Ring of Fire", 25, 3000, [this] {
            Vec3 c = pos(me());
            fireproofUntil = now() + 10000;
            ring(onGround(c), 5.0f, 16, [this](Vec3 p) { fire(p, 8000); }, 20);
            pushFrom(c, 5.5f, 10);
        });
        J(fireS, "Great Inferno", 60, 5000, [this] {
            Vec3 f = flat(dir), side{ -f.y, f.x, 0 };
            for (int row = 1; row <= 8; ++row)
            {
                Vec3 mid = onGround(origin + f * (4.0f * row));
                for (int k = -1; k <= 1; ++k)
                {
                    Vec3 p = mid + side * (k * 1.3f * row);
                    after(row * 90, [this, p] { boom(p, EXP_FLAME_BURST, 1.0f, false, 0.2f); boom(p, EXP_MOLOTOV, 0.5f, false, 0.0f); });
                }
            }
            shake(0.6f);
        });

        Weapon& water = add("Water Scroll", "scroll", SCROLL);
        J(water, "Water Bullet", 10, 400, [this] {
            Vec3 d = dir;
            launch(0, origin + dir * 1.5f, dir, 40, 60, [this, d](Vec3 p, int) {
                boom(p, EXP_WATER, 1.0f, false, 0.1f);
                STOP_FIRE_IN_RANGE(p.x, p.y, p.z, 4.0f);
                for (int e : nearby(p, 3.0f)) fling(e, flat(d) * 12 + Vec3{ 0, 0, 3 });
            });
        });
        J(water, "Water Dragon", 30, 1500, [this] {
            Vec3 d = flat(dir), end = origin + dir * std::min(35.0f, dist(origin, target));
            along(origin + dir * 2.0f, end, 2.5f, 60, [this, d](Vec3 p) {
                boom(p, EXP_WATER, 1.0f, false, 0.1f);
                for (int e : nearby(p, 3.5f)) fling(e, d * 14 + Vec3{ 0, 0, 6 });
            });
        });
        J(water, "Water Wall", 20, 2500, [this] {
            Vec3 c = onGround(pos(me()));
            for (int wave = 0; wave < 2; ++wave)
                after(wave * 500, [this, c] { ring(c, 3.0f, 12, [this](Vec3 p) { boom(p, EXP_WATER, 1.0f, false, 0.0f); }); });
            STOP_FIRE_IN_RANGE(c.x, c.y, c.z, 10.0f);
            pushFrom(c, 8.0f, 15);
        });
        J(water, "Water Prison", 20, 2000, [this] {
            int t = pickTarget();
            if (!t) { notify("Water Prison: aim at someone."); return; }
            hold(t, 6000, FREEZE, pos(t));
            for (int i = 0; i < 6; ++i)
                after(i * 1000, [this, t] { if (exists(t)) boom(pos(t) - Vec3{ 0, 0, 0.8f }, EXP_WATER, 0.5f, false, 0.0f); });
        });
        J(water, "Great Waterfall", 55, 5000, [this] {
            Vec3 f = flat(dir), side{ -f.y, f.x, 0 };
            Vec3 c = onGround(target);
            for (int i = 0; i < 24; ++i)
            {
                Vec3 p = c + side * frand(-7, 7) + f * frand(-4, 8);
                after(i * 80, [this, p, f] {
                    boom(p, EXP_WATER, 1.0f, false, 0.05f);
                    for (int e : nearby(p, 3.0f)) fling(e, f * 12 + Vec3{ 0, 0, 5 });
                });
            }
            STOP_FIRE_IN_RANGE(c.x, c.y, c.z, 20.0f);
        });

        Weapon& light = add("Lightning Scroll", "scroll", SCROLL);
        J(light, "Lightning Blade", 20, 1200, [this] {
            dash(30, 280, [this] {
                Vec3 c = pos(me()) + toVec(GET_ENTITY_FORWARD_VECTOR(me())) * 1.5f;
                sparks(c, 2.0f);
                boom(c, EXP_RAILGUN, 0.4f, false, 0.4f);
                for (int e : nearby(c, 3.0f)) hurt(e, 90);
            });
        });
        J(light, "Thunderbolt", 25, 1500, [this] {
            Vec3 t = target;
            FORCE_LIGHTNING_FLASH();
            bullet(t + Vec3{ 0, 0, 40 }, t, "WEAPON_RAILGUN", 150, false);
            sparks(t, 2.0f);
        });
        J(light, "False Darkness", 15, 600, [this] {
            bullet(origin, target, "WEAPON_STUNGUN", 1, false);
            bullet(origin, target, "WEAPON_RAYPISTOL", 40, false);
            sparks(target, 1.2f);
        });
        J(light, "Lightning Armor", 35, 20000, [this] {
            armorUntil = now() + 15000;
            sparks(pos(me()), 2.0f);
            notify("~b~Lightning Armor~s~: faster, higher jumps, harder punches for 15 s.");
        });
        J(light, "Kirin", 65, 6000, [this] {
            Vec3 c = target;
            for (int i = 0; i < 7; ++i)
            {
                Vec3 p = i == 6 ? c : c + Vec3{ frand(-6, 6), frand(-6, 6), 0 };
                after(i * 220, [this, p] {
                    FORCE_LIGHTNING_FLASH();
                    bullet(p + Vec3{ 0, 0, 50 }, p, "WEAPON_RAILGUN", 200, false);
                    sparks(p, 2.5f);
                });
            }
            after(1600, [this, c] { boom(c, EXP_RAILGUN, 2.0f, false, 1.0f); });
        });

        Weapon& wind = add("Wind Scroll", "scroll", SCROLL);
        J(wind, "Gale Palm", 10, 500, [this] {
            pushCone(15, 35, 20, 4, true);
            boom(origin + dir * 2.0f, EXP_EXTINGUISHER, 0.5f, false, 0.0f);
        });
        J(wind, "Vacuum Blades", 20, 800, [this] {
            for (float a : { -4.0f, 0.0f, 4.0f })
            {
                Vec3 d = yawBy(dir, a);
                Vec3 hp; int he;
                probe(origin, origin + d * 40.0f, me(), hp, he);
                bullet(origin, hp, "WEAPON_SNIPERRIFLE", 60, true);
                hurt(he, 30);
                along(origin + d * 2.0f, hp, 4.0f, 25, [this](Vec3 p) { puff(p, 0.25f); });
            }
        });
        J(wind, "Wind Shuriken", 40, 3500, [this] {
            int obj = prop(heldModels[SHURIKEN], origin, Vec3{ 0, 0, 0 }, 15000);
            launch(obj, origin, dir, 25, 100, [this](Vec3 p, int) {
                puff(p, 2.0f);
                boom(p, EXP_BULLET, 1.0f, true, 0.8f);
                for (int e : nearby(p, 7.0f)) hurt(e, 70);
                pushFrom(p, 10.0f, 22, 10);
            }, 2500);
        });
        J(wind, "Great Breakthrough", 35, 3000, [this] {
            pushCone(30, 40, 35, 6, true);
            along(origin + dir * 2.0f, origin + flat(dir) * 20.0f, 4.0f, 40, [this](Vec3 p) { boom(p, EXP_EXTINGUISHER, 0.6f, false, 0.0f); });
            shake(0.4f);
        });
        J(wind, "Cyclone", 50, 8000, [this] {
            Vec3 c = onGround(target);
            for (int e : nearby(c, 12.0f)) hold(e, 7000, TORNADO, c);
            for (int i = 0; i < 20; ++i)
                after(i * 350, [this, c, i] {
                    float a = i * 1.1f;
                    puff(c + Vec3{ std::cos(a) * 4, std::sin(a) * 4, 1.0f + (i % 5) }, 0.8f);
                });
        });

        Weapon& earth = add("Earth Scroll", "scroll", SCROLL);
        J(earth, "Earth Wall", 20, 3000, [this] {
            Vec3 f = flat(dir), side{ -f.y, f.x, 0 };
            Vec3 c = origin + f * 4.0f;
            float yaw = std::atan2(-f.x, f.y) * 180.0f / PI;
            for (int k = -2; k <= 2; ++k) riseProp(rockModels, onGround(c + side * (k * 2.2f)), yaw + k * 25.0f, 0, 20000);
        });
        J(earth, "Rock Spikes", 25, 1500, [this] {
            Vec3 f = flat(dir);
            Vec3 end = origin + f * std::min(25.0f, dist(origin, target));
            along(origin + f * 2.5f, end, 2.5f, 70, [this](Vec3 p) {
                Vec3 g = onGround(p);
                riseProp(rockModels, g, frand(0, 360), frand(-20, 20), 6000, 1.5f);
                for (int e : nearby(g, 2.5f)) { hurt(e, 25); fling(e, Vec3{ 0, 0, 12 }); }
            });
        });
        J(earth, "Earth Dragon Bullet", 30, 2000, [this] {
            int obj = prop(rockModels, origin, Vec3{ 0, 0, 0 }, 15000);
            launch(obj, origin, dir, 30, 90, [this](Vec3 p, int) { boom(p, EXP_GRENADE, 1.0f, false, 0.7f); }, 300);
        });
        J(earth, "Headhunter", 20, 2500, [this] {
            int t = pickTarget(4.0f, false);
            if (!t || IS_PED_IN_ANY_VEHICLE(t, FALSE)) { notify("Headhunter: aim at someone on foot."); return; }
            Vec3 p = pos(t);
            puff(p, 0.8f);
            SET_ENTITY_COORDS_NO_OFFSET(t, p.x, p.y, p.z - 0.9f, FALSE, FALSE, FALSE);
            hold(t, 8000, FREEZE, p);
            after(8000, [t, p] { if (exists(t)) SET_ENTITY_COORDS_NO_OFFSET(t, p.x, p.y, p.z + 0.2f, FALSE, FALSE, FALSE); });
        });
        J(earth, "Earthquake", 50, 6000, [this] {
            Vec3 c = pos(me());
            shake(1.5f);
            ring(onGround(c), 8.0f, 8, [this](Vec3 p) { riseProp(rockModels, p, frand(0, 360), frand(-30, 30), 10000); }, 60);
            for (int i = 0; i < 4; ++i)
                after(i * 700, [this, c] {
                    for (int e : nearby(c, 30.0f))
                        fling(e, Vec3{ frand(-2, 2), frand(-2, 2), IS_ENTITY_A_VEHICLE(e) ? 4.0f : 2.0f }, 2500);
                });
        });

        // --- Kekkei Genkai rings -------------------------------------------------------
        Weapon& shar = add("Sharingan Ring", "ring", RING);
        J(shar, "Sharingan Focus", 25, 10000, [this] {
            slowUntil = now() + 8000;
            notify("~r~Sharingan~s~: the world slows down for 8 s.");
        });
        J(shar, "Genjutsu", 20, 2000, [this] {
            int t = pickTarget(4.0f, false);
            if (!t || IS_PED_IN_ANY_VEHICLE(t, FALSE)) { notify("Genjutsu: aim at someone on foot."); return; }
            SET_PED_TO_RAGDOLL(t, 10000, 10000, 0, FALSE, FALSE, FALSE);
            puff(pos(t), 0.5f);
        });
        J(shar, "Amaterasu", 35, 3000, [this] {
            int t = pickTarget();
            if (t) START_ENTITY_FIRE(t);
            fire(t ? pos(t) : target, 10000);
        });
        J(shar, "Kamui", 40, 4000, [this] {
            int t = pickTarget();
            if (!t) { notify("Kamui: aim at a person or vehicle."); return; }
            if (IS_ENTITY_A_MISSION_ENTITY(t) || (IS_ENTITY_A_PED(t) && IS_PED_A_PLAYER(t)))
            {
                notify("Kamui: that one is part of the story and can't be sent away.");
                return;
            }
            vanishFx(pos(t));
            hold(t, 1200, FREEZE, pos(t));
            for (int i = 1; i <= 5; ++i)
                after(i * 200, [t, i]() { if (exists(t)) SET_ENTITY_ALPHA(t, 255 - i * 50, FALSE); });
            after(1100, [t]() mutable { deleteEntity(t); });
        });
        J(shar, "Susanoo", 60, 25000, [this] {
            susanooUntil = now() + 15000;
            FORCE_LIGHTNING_FLASH();
            notify("~p~Susanoo~s~: untouchable for 15 s. Anyone close gets knocked back.");
        });

        Weapon& rinne = add("Rinnegan Ring", "ring", RING);
        J(rinne, "Almighty Push", 35, 3000, [this] {
            Vec3 c = pos(me());
            pushFrom(c, 25.0f, 30, 6);
            ring(c, 3.0f, 10, [this](Vec3 p) { boom(p, EXP_EXTINGUISHER, 0.6f, false, 0.0f); });
            shake(0.8f);
        });
        J(rinne, "Universal Pull", 20, 1500, [this] {
            int t = pickTarget();
            if (!t) { notify("Universal Pull: aim at a person or vehicle."); return; }
            Vec3 to = pos(me()) - pos(t);
            float d = len(to);
            fling(t, norm(to) * std::min(30.0f, d * 1.6f) + Vec3{ 0, 0, 3 }, 3000);
        });
        J(rinne, "Planetary Devastation", 70, 10000, [this] {
            Vec3 g = onGround(target), c = g + Vec3{ 0, 0, 14 };
            for (int e : nearby(g, 25.0f)) hold(e, 7000, GATHER, c);
            for (int i = 0; i < 6; ++i)
            {
                int r = prop(rockModels, g + Vec3{ frand(-10, 10), frand(-10, 10), 0.5f }, Vec3{ 0, 0, frand(0, 360) }, 12000, false);
                if (r) hold(r, 7000, GATHER, c);
            }
            shake(0.5f);
            after(7000, [this, c] { boom(c, EXP_GRENADE, 1.5f, false, 1.0f); });
        });
        J(rinne, "Preta Absorb", 0, 15000, [this] {
            int p = me();
            SET_ENTITY_HEALTH(p, GET_ENTITY_MAX_HEALTH(p), 0, 0);
            chakra = chakraMax;
            for (int e : nearby(pos(p), 8.0f, true, false)) hurt(e, 30);
            vanishFx(pos(p));
            notify("~p~Preta Path~s~: health and chakra restored.");
        });
        J(rinne, "Soul Removal", 45, 4000, [this] {
            int t = pickTarget(4.0f, false);
            if (!t || !IS_ENTITY_A_PED(t) || IS_PED_A_PLAYER(t)) { notify("Soul Removal: aim at someone."); return; }
            hold(t, 1500, FREEZE, pos(t));
            vanishFx(pos(t));
            after(1500, [t] { if (exists(t)) SET_ENTITY_HEALTH(t, 0, 0, 0); });
        });

        Weapon& wood = add("Wood Ring", "ring", RING);
        J(wood, "Wood Wall", 20, 3000, [this] {
            Vec3 f = flat(dir), c = pos(me());
            for (int k = -3; k <= 3; ++k)
            {
                Vec3 d = yawBy(f, k * 18.0f);
                Vec3 p = onGround(c + d * 3.0f);
                riseProp(logModels, p, std::atan2(-d.x, d.y) * 180.0f / PI, 90, 20000, 3.0f);
            }
        });
        J(wood, "Deep Forest", 40, 6000, [this] {
            Vec3 c = onGround(target);
            for (int i = 0; i < 10; ++i)
            {
                float a = frand(0, 2 * PI), r = frand(2, 10);
                riseProp(treeModels, onGround(c + Vec3{ std::cos(a) * r, std::sin(a) * r, 0 }), frand(0, 360), 0, 25000, 6.0f);
            }
            for (int e : nearby(c, 10.0f)) fling(e, Vec3{ frand(-4, 4), frand(-4, 4), 9 });
        });
        J(wood, "Wood Bind", 20, 2000, [this] {
            int t = pickTarget();
            if (!t) { notify("Wood Bind: aim at a person or vehicle."); return; }
            Vec3 p = onGround(pos(t));
            hold(t, 8000, FREEZE, p);
            ring(p, 0.9f, 4, [this, p](Vec3 q) {
                Vec3 d = q - p;
                riseProp(logModels, q, std::atan2(-d.x, d.y) * 180.0f / PI, 70, 8000, 2.0f);
            });
        });
        J(wood, "Wood Dragon", 35, 3000, [this] {
            Vec3 f = flat(dir);
            float yaw = std::atan2(-f.x, f.y) * 180.0f / PI;
            along(origin + f * 2.0f, origin + f * std::min(30.0f, dist(origin, target)), 3.0f, 70, [this, yaw, f](Vec3 p) {
                Vec3 g = onGround(p);
                riseProp(logModels, g, yaw, 45, 8000, 2.5f);
                for (int e : nearby(g, 3.0f)) { hurt(e, 25); fling(e, f * 8 + Vec3{ 0, 0, 10 }); }
            });
        });
        J(wood, "Wood Clone", 40, 30000, [this] {
            for (size_t i = 0; i < clones.size();)
                if (!exists(clones[i]) || IS_ENTITY_DEAD(clones[i], FALSE)) clones.erase(clones.begin() + (long)i); else ++i;
            if (clones.size() >= 3) { notify("Wood Clone: you already have 3 clones."); return; }
            int p = me();
            int c = CLONE_PED(p, FALSE, TRUE, TRUE);
            if (!exists(c)) return;
            Vec3 at = pos(p) + yawBy(flat(dir), 90.0f + 180.0f * (float)clones.size()) * 1.5f;
            SET_ENTITY_COORDS_NO_OFFSET(c, at.x, at.y, at.z, FALSE, FALSE, FALSE);
            GIVE_WEAPON_TO_PED(c, joaat("WEAPON_PISTOL"), 250, FALSE, TRUE);
            SET_PED_AS_GROUP_MEMBER(c, GET_PED_GROUP_INDEX(p));
            SET_PED_COMBAT_ABILITY(c, 2);
            SET_PED_KEEP_TASK(c, TRUE);
            puff(at);
            clones.push_back(c);
            temps.push_back({ c, now() + 45000 });
            notify("~g~Wood Clone~s~: it fights by your side for 45 s.");
        });

        Weapon& ice = add("Ice Ring", "ring", RING);
        J(ice, "Ice Needles", 15, 700, [this] {
            for (int i = 0; i < 6; ++i)
            {
                Vec3 d = norm(yawBy(dir, frand(-6, 6)) + Vec3{ 0, 0, frand(-0.05f, 0.05f) });
                Vec3 hp; int he;
                probe(origin, origin + d * 50.0f, me(), hp, he);
                Vec3 o = origin;
                after(i * 50, [this, o, hp, he] {
                    bullet(o, hp, "WEAPON_SNIPERRIFLE", 25, true);
                    boom(hp, EXP_SNOWBALL, 0.3f, false, 0.0f);
                    hurt(he, 10);
                });
            }
        });
        J(ice, "Flash Freeze", 20, 2000, [this] {
            int t = pickTarget();
            if (!t) { notify("Flash Freeze: aim at a person or vehicle."); return; }
            Vec3 p = pos(t);
            hold(t, 8000, FREEZE, p);
            prop(iceModels, onGround(p), Vec3{ 0, 0, frand(0, 360) }, 8000);
            boom(p, EXP_SNOWBALL, 0.5f, false, 0.0f);
        });
        J(ice, "Ice Prison Field", 45, 6000, [this] {
            Vec3 c = onGround(target);
            for (int e : nearby(c, 12.0f)) hold(e, 6000, FREEZE, pos(e));
            ring(c, 6.0f, 12, [this](Vec3 p) { boom(p, EXP_SNOWBALL, 0.5f, false, 0.0f); }, 30);
        });
        J(ice, "Hailstorm", 40, 5000, [this] {
            Vec3 c = target;
            for (int i = 0; i < 25; ++i)
            {
                Vec3 p = onGround(c + Vec3{ frand(-8, 8), frand(-8, 8), 0 });
                after(i * 120, [this, p] {
                    bullet(p + Vec3{ 0, 0, 30 }, p, "WEAPON_SNIPERRIFLE", 20, true);
                    boom(p, EXP_SNOWBALL, 0.4f, false, 0.0f);
                });
            }
        });
        J(ice, "Ice Dragon", 35, 2500, [this] {
            Vec3 end = origin + dir * std::min(30.0f, dist(origin, target));
            along(origin + dir * 2.0f, end, 2.0f, 50, [this](Vec3 p) {
                boom(p, EXP_SNOWBALL, 0.6f, false, 0.0f);
                for (int e : nearby(p, 3.0f)) { hurt(e, 20); hold(e, 5000, FREEZE, pos(e)); }
            });
        });

        Weapon& lava = add("Lava Ring", "ring", RING);
        J(lava, "Lava Globs", 15, 700, [this] {
            for (float a : { -6.0f, 0.0f, 6.0f })
            {
                int obj = prop(rockModels, origin, Vec3{ 0, 0, 0 }, 15000);
                launch(obj, origin, yawBy(dir, a), 28, 70, [this](Vec3 p, int) { boom(p, EXP_MOLOTOV, 0.8f); }, 400);
            }
        });
        J(lava, "Molten Ground", 30, 4000, [this] {
            Vec3 c = onGround(target);
            for (int i = 0; i < 12; ++i) fire(onGround(c + Vec3{ frand(-6, 6), frand(-6, 6), 0 }), 10000, true);
        });
        J(lava, "Lava Stream", 35, 2500, [this] {
            Vec3 f = flat(dir);
            along(origin + f * 2.5f, origin + f * std::min(25.0f, dist(origin, target)), 3.0f, 60, [this](Vec3 p) {
                Vec3 g = onGround(p);
                boom(g, EXP_FLAME_BURST, 0.6f, false, 0.1f);
                fire(g, 8000);
            });
        });
        J(lava, "Eruption Wave", 45, 4000, [this] {
            Vec3 c = onGround(pos(me()));
            fireproofUntil = now() + 3000;
            for (int w = 1; w <= 3; ++w)
                after(w * 300, [this, c, w] {
                    ring(c, 5.0f * w, 6 + 4 * w, [this](Vec3 p) { boom(p, EXP_MOLOTOV, 0.6f, false, 0.2f); });
                });
        });
        J(lava, "Volcano", 70, 8000, [this] {
            Vec3 c = onGround(target);
            shake(1.0f);
            for (int i = 0; i < 6; ++i)
            {
                int r = prop(rockModels, c + Vec3{ 0, 0, 1.0f }, Vec3{ 0, 0, frand(0, 360) }, 10000, false);
                if (r) SET_ENTITY_VELOCITY(r, frand(-8, 8), frand(-8, 8), frand(18, 28));
            }
            for (int i = 0; i < 10; ++i)
            {
                Vec3 p = onGround(c + Vec3{ frand(-7, 7), frand(-7, 7), 0 });
                after(300 + i * 250, [this, p, i] { boom(p, i % 3 ? EXP_MOLOTOV : EXP_GRENADE, 0.8f, false, 0.4f); });
            }
            boom(c, EXP_FLAME_BURST, 1.5f, false, 0.6f);
        });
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
        Held held = weapons[equipped].held;
        if (exists(handProp) && handOwner == p && handHeld == held) return;
        dropHandProp();
        Vec3 at = pos(p) + Vec3{ 0, 0, 2.0f };
        for (const std::string& name : splitList(heldModels[held]))
        {
            Hash h = joaat(name.c_str());
            if (!requestModel(h, 800)) continue;
            handProp = CREATE_OBJECT(h, at.x, at.y, at.z, FALSE, TRUE, FALSE);
            SET_MODEL_AS_NO_LONGER_NEEDED(h);
            if (exists(handProp)) break;
        }
        handOwner = p;
        handHeld = held;
        if (!exists(handProp)) return;
        const Pose& o = poses[held];
        int bone = GET_PED_BONE_INDEX(p, held == RING ? BONE_SKEL_R_HAND : BONE_PH_R_HAND);
        SET_ENTITY_COLLISION(handProp, FALSE, FALSE);
        ATTACH_ENTITY_TO_ENTITY(handProp, p, bone, o.x, o.y, o.z, o.rx, o.ry, o.rz, FALSE, FALSE, FALSE, FALSE, 2, TRUE, 0);
    }

    // ------------------------------------------------------------------ equip

    void preload()
    {
        for (const char* a : { "core", "scr_rcbarry1", "scr_rcbarry2" }) REQUEST_NAMED_PTFX_ASSET(a);
        for (const char* w : { "WEAPON_STUNGUN", "WEAPON_RAILGUN", "WEAPON_RAYPISTOL", "WEAPON_SNIPERRIFLE", "WEAPON_PISTOL" })
            REQUEST_WEAPON_ASSET(joaat(w), 31, 0);
        std::string all = rockModels + "," + logModels + "," + treeModels + "," + iceModels + "," + heldModels[KUNAI] + "," + heldModels[SHURIKEN];
        for (const std::string& m : splitList(all))
        {
            Hash h = joaat(m.c_str());
            if (IS_MODEL_IN_CDIMAGE(h)) REQUEST_MODEL(h);
        }
    }

    void equip(int index)
    {
        if (index < 0 || index >= (int)weapons.size()) return;
        int p = me();
        if (IS_PED_IN_ANY_VEHICLE(p, FALSE)) { notify("Ninja Arts: get out of the vehicle first."); return; }
        bool first = equipped < 0;
        equipped = index;
        Hash proxy = wheelProxy(weapons[(size_t)index].wheelIndex);
        if (GET_SELECTED_PED_WEAPON(p) != (proxy ? proxy : joaat("WEAPON_UNARMED"))) equipGraceUntil = now() + 1000;  // the switch can take a moment
        wheelSelect(weapons[(size_t)index].wheelIndex);
        preload();
        attachHandProp(p);
        Weapon& w = weapons[index];
        if (first)
            notify("~o~" + w.name + "~s~ ready. ~y~Attack~s~ casts, ~y~Reload~s~ = next jutsu, ~y~wheel~s~ = next weapon.");
        else
            notify("~o~" + w.name + "~s~: " + w.jutsu[(size_t)w.current].name);
    }

    void unequip(const char* why = nullptr)
    {
        if (equipped < 0) return;
        wheelPutAway(weapons[(size_t)equipped].wheelIndex);
        equipped = -1;
        dropHandProp();
        if (why) notify(why);
    }

    // Removes every lingering jutsu effect (props, fires, frozen people, clones, buffs).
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
        slowUntil = armorUntil = susanooUntil = fireproofUntil = dashUntil = 0;
        updateBuffs();
    }

    // ------------------------------------------------------------------ per-frame updates

    void updateTimers()
    {
        DWORD t = now();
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
                float yaw = std::atan2(-s.dir.x, s.dir.y) * 180.0f / PI;
                s.rot += s.spin * dt;
                if (s.spin != 0) SET_ENTITY_ROTATION(s.obj, 90.0f, 0, yaw + s.rot, 2, TRUE);
                else SET_ENTITY_ROTATION(s.obj, pitch - 90.0f, 0, yaw, 2, TRUE);
            }
            ++i;
        }
    }

    void updateBuffs()
    {
        DWORD t = now();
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

        bool sus = t < susanooUntil;
        if (sus != susanooOn) { SET_ENTITY_INVINCIBLE(p, sus, FALSE); susanooOn = sus; }
        if (sus && t >= nextSusanooPush)
        {
            pushFrom(pos(p), 5.0f, 14, 3);
            nextSusanooPush = t + 300;
        }

        bool proofs = (equipped >= 0 && protectMe) || t < fireproofUntil || sus;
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
        Jutsu& j = w.jutsu[(size_t)w.current];
        DWORD t = now();
        if ((int)(t - readyAt) < 0) return;
        if ((int)(t - j.readyAt) < 0)
        {
            PLAY_SOUND_FRONTEND(-1, "ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            readyAt = t + 300;
            return;
        }
        if (!infiniteChakra && chakra < (float)j.cost)
        {
            PLAY_SOUND_FRONTEND(-1, "ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            notify("Not enough chakra for ~o~" + j.name + "~s~.");
            readyAt = t + 500;
            return;
        }
        if (!infiniteChakra) chakra -= (float)j.cost;
        j.readyAt = t + (DWORD)j.cooldownMs;
        readyAt = t + 250;  // short pause between any two casts
        aim(150.0f);
        j.cast();
    }

    void nextJutsu()
    {
        Weapon& w = weapons[(size_t)equipped];
        w.current = (w.current + 1) % (int)w.jutsu.size();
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
        Jutsu& j = w.jutsu[(size_t)w.current];
        // crosshair
        DRAW_RECT(0.5f, 0.5f, 0.0025f, 0.0045f, 255, 255, 255, 220, FALSE);

        const float x = 0.985f, y = 0.80f;
        hudText(w.name, x, y, 0.42f, 2, 255, 160, 40);
        hudText(j.name + "  (" + std::to_string(w.current + 1) + "/" + std::to_string(w.jutsu.size()) + ")", x, y + 0.03f, 0.5f, 2);
        int wait = (int)(j.readyAt - now());
        std::string info = j.cost ? std::to_string(j.cost) + " chakra" : std::string("free");
        if (wait > 0) info += "  ~r~ready in " + std::to_string((wait + 999) / 1000) + " s";
        hudText(info, x, y + 0.065f, 0.35f, 2, 200, 200, 200);

        float frac = infiniteChakra ? 1.0f : std::max(0.0f, std::min(1.0f, chakra / chakraMax));
        const float bw = 0.12f, bh = 0.009f, bx = x - bw / 2, by = y + 0.1f;
        DRAW_RECT(bx, by, bw, bh, 0, 0, 0, 170, FALSE);
        DRAW_RECT(x - bw + bw * frac / 2, by, bw * frac, bh, 60, 140, 255, 230, FALSE);
    }

    static bool gameWheelOpen() { return IS_CONTROL_PRESSED(0, 37) || IS_DISABLED_CONTROL_PRESSED(0, 37); }

    void disableControls()
    {
        for (int c : { CTRL_ATTACK, CTRL_ATTACK2, CTRL_RELOAD, CTRL_MELEE_LIGHT, CTRL_MELEE_HEAVY, CTRL_MELEE_ALT,
                       CTRL_MELEE_BLOCK, CTRL_MELEE_ATTACK1, CTRL_MELEE_ATTACK2 })
            DISABLE_CONTROL_ACTION(0, c, TRUE);
        if (wheelSwitch && !gameWheelOpen())  // the open weapon wheel needs its scrolling
            for (int c : { CTRL_WHEEL_NEXT, CTRL_WHEEL_PREV, CTRL_SELECT_NEXT, CTRL_SELECT_PREV, CTRL_PREV_WEAPON, CTRL_NEXT_WEAPON })
                DISABLE_CONTROL_ACTION(0, c, TRUE);
    }

    void tickEquipped(float dt)
    {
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
        if (!infiniteChakra) chakra = std::min(chakraMax, chakra + chakraRegen * dt);
        if (noWanted && !GET_MISSION_FLAG() && GET_PLAYER_WANTED_LEVEL(PLAYER_ID()) > 0) CLEAR_PLAYER_WANTED_LEVEL(PLAYER_ID());

        disableControls();
        if (showHud) drawHud();
        if (g_menusOpen > 0 || IS_PAUSE_MENU_ACTIVE() || gameWheelOpen()) return;

        if (IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_ATTACK)) cast();
        if (IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_RELOAD)) nextJutsu();
        if (wheelSwitch)
        {
            if (IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_WHEEL_NEXT) || IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_NEXT_WEAPON)) nextWeapon(1);
            else if (IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_WHEEL_PREV) || IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_PREV_WEAPON)) nextWeapon(-1);
        }
    }

public:
    const char* id() const override { return "NinjaArts"; }
    const char* title() const override { return "Ninja Arts: Shinobi Arsenal"; }
    const char* description() const override { return "Equip ninja tools, elemental scrolls and Kekkei Genkai rings like weapons."; }

    void load() override
    {
        const char* S = "NinjaArts";
        bindFloat(S, "ChakraMax", &chakraMax, 100.0f);
        bindFloat(S, "ChakraRegenPerSecond", &chakraRegen, 8.0f);
        bindBool(S, "InfiniteChakra", &infiniteChakra, false);
        bindFloat(S, "DamageMultiplier", &damageScale, 1.0f);
        bindBool(S, "ProtectMeFromMyJutsu", &protectMe, true);
        bindBool(S, "PoliceIgnoreNinjaChaos", &noWanted, true);
        bindBool(S, "MouseWheelSwitchesWeapons", &wheelSwitch, true);
        bindBool(S, "ShowHud", &showHud, true);

        static const char* names[HELD_COUNT] = { "Scroll", "Kunai", "Shuriken", "Katana", "Ring" };
        static const char* defaults[HELD_COUNT] = {
            "prop_cs_rolled_paper,tr_prop_tr_note_rolled_01a,p_blueprints_01_s",
            "prop_w_me_knife_01,w_me_knife_01",
            "hei_heist_acc_artgolddisc_01",
            "prop_cs_katana_01",
            "h4_prop_h4_bracelet_01a,sf_prop_sf_bracelet_01a,p_tmom_earrings_s",
        };
        static const Pose defPose[HELD_COUNT] = {
            { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },      // scroll
            { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },      // kunai
            { 0.03f, 0.0f, 0.0f, 90.0f, 0.0f, 0.0f },    // shuriken, held flat
            { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },      // katana
            { 0.06f, 0.0f, -0.02f, 0.0f, 90.0f, 0.0f },  // ring/bracelet at the wrist
        };
        for (int i = 0; i < HELD_COUNT; ++i)
        {
            std::string n = names[i];
            bindString(S, (n + "Models").c_str(), &heldModels[i], defaults[i]);
            bindFloat(S, (n + "X").c_str(), &poses[i].x, defPose[i].x);
            bindFloat(S, (n + "Y").c_str(), &poses[i].y, defPose[i].y);
            bindFloat(S, (n + "Z").c_str(), &poses[i].z, defPose[i].z);
            bindFloat(S, (n + "RotX").c_str(), &poses[i].rx, defPose[i].rx);
            bindFloat(S, (n + "RotY").c_str(), &poses[i].ry, defPose[i].ry);
            bindFloat(S, (n + "RotZ").c_str(), &poses[i].rz, defPose[i].rz);
        }
        bindString(S, "RockModels", &rockModels, "h4_prop_rock_med_01,prop_rock_4_c,prop_test_boulder_01");
        bindString(S, "LogModels", &logModels, "prop_log_01,prop_log_02");
        bindString(S, "TreeModels", &treeModels, "ch_prop_tree_01a,ch_prop_tree_02a,ch_prop_tree_03a");
        bindString(S, "IceModels", &iceModels, "m23_2_prop_m32_ice_block_01a,m23_2_prop_m32_ice_block_02a,prop_ice_cube_02");

        chakra = chakraMax;
        buildArsenal();
        for (Weapon& w : weapons)
        {
            std::string list;
            for (const Jutsu& j : w.jutsu) list += (list.empty() ? "" : ", ") + j.name;
            w.wheelIndex = wheelRegister(w.name, list);
        }
    }

    void buildMenu(Menu& m) override
    {
        m.action("Put it away", [this] { unequip("Ninja weapon put away."); }, "Back to your normal weapons.");

        auto group = [&](const char* title, const char* help, const char* g) {
            Menu& sub = m.submenu(title, help);
            for (int i = 0; i < (int)weapons.size(); ++i)
            {
                if (weapons[(size_t)i].group != g) continue;
                std::string list;
                for (const Jutsu& j : weapons[(size_t)i].jutsu) list += (list.empty() ? "" : ", ") + j.name;
                sub.action("Equip " + weapons[(size_t)i].name, [this, i] { equip(i); }, list);
            }
        };
        group("Ninja tools", "Kunai, shuriken and a katana, held in your hand.", "tool");
        group("Elemental scrolls", "Fire, Water, Lightning, Wind and Earth. Five jutsu each.", "scroll");
        group("Kekkei Genkai rings", "Sharingan, Rinnegan, Wood, Ice and Lava. Five jutsu each.", "ring");

        m.action("How to use", [] {
            notify("Pick one in the ~y~weapon wheel~s~ (handguns). ~y~Attack~s~ = cast, ~y~Reload~s~ = next jutsu.");
        }, "They're in the weapon wheel's handgun section. Attack casts, Reload cycles jutsu, mouse wheel swaps.");

        Menu& c = m.submenu("Chakra and safety");
        c.toggle("Infinite chakra", &infiniteChakra);
        c.number("Max chakra", &chakraMax, 20.0f, 500.0f, 10.0f, [this] { chakra = std::min(chakra, chakraMax); });
        c.number("Chakra regen / second", &chakraRegen, 0.0f, 100.0f, 1.0f);
        c.number("Damage multiplier", &damageScale, 0.1f, 5.0f, 0.1f);
        c.toggle("Protect me from my jutsu", &protectMe, {}, "Fire, explosion and steam proof while a ninja weapon is out.");
        c.toggle("Police ignore ninja chaos", &noWanted, {}, "Clears your wanted level while a ninja weapon is out (not during missions).");
        c.toggle("Mouse wheel switches weapons", &wheelSwitch);
        c.toggle("Show HUD", &showHud);
        c.action("Clean up all jutsu effects", [this] { cleanup(); notify("Ninja Arts: effects cleared."); },
                 "Removes walls, trees, fires, clones and frees anyone frozen.");

        Menu& props = m.submenu("Hand props", "Which models are held, and where they sit in the hand.");
        static const char* names[HELD_COUNT] = { "Scroll", "Kunai", "Shuriken", "Katana", "Ring" };
        auto r = [this] { dropHandProp(); };
        for (int i = 0; i < HELD_COUNT; ++i)
        {
            Menu& s = props.submenu(names[i]);
            s.text("Model names", &heldModels[i], 120, r, "Comma-separated prop names; the first that loads is used.");
            s.number("X", &poses[i].x, -0.5f, 0.5f, 0.01f, r);
            s.number("Y", &poses[i].y, -0.5f, 0.5f, 0.01f, r);
            s.number("Z", &poses[i].z, -0.5f, 0.5f, 0.01f, r);
            s.number("Rotation X", &poses[i].rx, -180.0f, 180.0f, 5.0f, r);
            s.number("Rotation Y", &poses[i].ry, -180.0f, 180.0f, 5.0f, r);
            s.number("Rotation Z", &poses[i].rz, -180.0f, 180.0f, 5.0f, r);
        }
        props.text("Rock models", &rockModels, 120, {}, "Used by Earth, Rinnegan and Lava jutsu.");
        props.text("Log models", &logModels, 120, {}, "Used by Wood jutsu.");
        props.text("Tree models", &treeModels, 120, {}, "Used by Deep Forest.");
        props.text("Ice models", &iceModels, 120, {}, "Used by Flash Freeze.");
    }

    void tick() override
    {
        DWORD t = now();
        float dt = lastTick ? (float)(t - lastTick) / 1000.0f : 0.0f;
        if (dt > 0.1f) dt = 0.1f;
        lastTick = t;

        updateTimers();
        updateShots(dt);
        updateHolds();
        updateBuffs();

        // Picked from the weapon wheel (or the mouse wheel landed on one)?
        int held = wheelHeld();
        if (held >= 0)
            for (int i = 0; i < (int)weapons.size(); ++i)
                if (weapons[(size_t)i].wheelIndex == held && i != equipped && !IS_PED_IN_ANY_VEHICLE(me(), FALSE)) { equip(i); break; }

        if (equipped >= 0) tickEquipped(dt);
    }
};

REGISTER_MODULE(NinjaArts)
