// Ninja Arts - anime-style ninja powers you equip like weapons from the F7 menu.
//
//   Ninja tools:      Kunai, Shuriken, Katana (held in your hand)
//   Elemental scrolls: Fire, Water, Lightning, Wind, Earth (a scroll in your hand, 5 jutsu each)
//   Kekkei Genkai rings: Sharingan, Rinnegan, Wood, Ice, Lava (a ring/bracelet on your hand, 5 each)
//
// Each one sits in the weapon wheel behind Fists (see weapon_wheel.h) and can also be equipped
// from the menu. While one is out: Attack = cast the current jutsu, Reload = next jutsu, mouse
// wheel (weapon next/prev) = next ninja weapon. Picking a real weapon puts it away. The engine
// (aiming, effects, equipping, HUD) is shared with other power modules: see powers.h.
#include "../common/powers.h"

using namespace pw;

class NinjaArts : public PowerModule
{
    enum Held { SCROLL, KUNAI, SHURIKEN, KATANA, RING, HELD_COUNT };

    std::string rockModels, logModels, treeModels, iceModels;

    std::string preloadModels() override
    {
        return rockModels + "," + logModels + "," + treeModels + "," + iceModels;
    }

    // ------------------------------------------------------------------ the arsenal

    Weapon& add(const char* name, const char* group, Held h)
    {
        weapons.push_back(Weapon{});
        weapons.back().name = name;
        weapons.back().group = group;
        weapons.back().held = h;
        return weapons.back();
    }

    void buildArsenal() override
    {
        weapons.clear();
        auto J = [](Weapon& w, const char* n, int cost, int cd, std::function<void()> fn) { w.moves.push_back({ n, cost, cd, fn, 0 }); };

        // --- Ninja tools ---------------------------------------------------------------
        Weapon& kunai = add("Kunai", "tool", KUNAI);
        J(kunai, "Throw Kunai", 0, 350, [this] {
            Vec3 d = dir;
            throwProp(held[KUNAI].models, 45, 0, d, [this, d](Vec3 p, int e) {
                bullet(p - d * 0.6f, p + d * 0.4f, "WEAPON_PISTOL", 45, true);
                hurt(e, 20);
            });
        });
        J(kunai, "Paper Bomb Kunai", 10, 1200, [this] {
            Vec3 d = dir;
            throwProp(held[KUNAI].models, 40, 0, d, [this, d](Vec3 p, int) {
                int stuck = prop(held[KUNAI].models, p - d * 0.15f, Vec3{ 0, 0, 0 }, 1600);
                sparks(p, 0.6f);
                after(1500, [this, p, stuck]() mutable { deleteEntity(stuck); boom(p, EXP_GRENADE, 1.0f, false, 0.6f); });
            });
        });
        J(kunai, "Flying Thunder God", 15, 1500, [this] {
            Vec3 d = dir;
            throwProp(held[KUNAI].models, 60, 0, d, [this, d](Vec3 p, int) {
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
            throwProp(held[SHURIKEN].models, 40, 1500, d, [this, d](Vec3 p, int e) {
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
            int obj = prop(held[SHURIKEN].models, origin, Vec3{ 0, 0, 0 }, 15000);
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
            shieldUntil = now() + 15000;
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
            energy = energyMax;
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

public:
    const char* id() const override { return "NinjaArts"; }
    const char* title() const override { return "Ninja Arts: Shinobi Arsenal"; }
    const char* description() const override { return "Equip ninja tools, elemental scrolls and Kekkei Genkai rings like weapons."; }

    void load() override
    {
        tag = "Ninja Arts";
        energyName = "chakra";
        moveWord = "jutsu";
        const char* S = "NinjaArts";
        bindFloat(S, "ChakraMax", &energyMax, 100.0f);
        bindFloat(S, "ChakraRegenPerSecond", &energyRegen, 8.0f);
        bindBool(S, "InfiniteChakra", &infiniteEnergy, false);
        bindFloat(S, "DamageMultiplier", &damageScale, 1.0f);
        bindBool(S, "ProtectMeFromMyJutsu", &protectMe, true);
        bindBool(S, "PoliceIgnoreNinjaChaos", &noWanted, true);
        bindBool(S, "MouseWheelSwitchesWeapons", &wheelSwitch, true);
        bindBool(S, "ShowHud", &showHud, true);

        held = {
            { "Scroll", "prop_cs_rolled_paper,tr_prop_tr_note_rolled_01a,p_blueprints_01_s", { 0, 0, 0, 0, 0, 0 }, false },
            { "Kunai", "prop_w_me_knife_01,w_me_knife_01", { 0, 0, 0, 0, 0, 0 }, false },
            { "Shuriken", "hei_heist_acc_artgolddisc_01", { 0.03f, 0, 0, 90.0f, 0, 0 }, false },  // held flat
            { "Katana", "prop_cs_katana_01", { 0, 0, 0, 0, 0, 0 }, false },
            { "Ring", "h4_prop_h4_bracelet_01a,sf_prop_sf_bracelet_01a,p_tmom_earrings_s", { 0.06f, 0, -0.02f, 0, 90.0f, 0 }, true },
        };
        bindHeld(S);
        bindString(S, "RockModels", &rockModels, "h4_prop_rock_med_01,prop_rock_4_c,prop_test_boulder_01");
        bindString(S, "LogModels", &logModels, "prop_log_01,prop_log_02");
        bindString(S, "TreeModels", &treeModels, "ch_prop_tree_01a,ch_prop_tree_02a,ch_prop_tree_03a");
        bindString(S, "IceModels", &iceModels, "m23_2_prop_m32_ice_block_01a,m23_2_prop_m32_ice_block_02a,prop_ice_cube_02");

        energy = energyMax;
        buildArsenal();
        registerWheel([](const Weapon&) { return std::string("Ninja Arts"); });
    }

    void buildMenu(Menu& m) override
    {
        m.action("Put it away", [this] { unequip("Ninja weapon put away."); }, "Back to your normal weapons.");

        auto group = [&](const char* title, const char* help, const char* g) {
            Menu& sub = m.submenu(title, help);
            for (int i = 0; i < (int)weapons.size(); ++i)
            {
                if (weapons[(size_t)i].group != g) continue;
                sub.action("Equip " + weapons[(size_t)i].name, [this, i] { equip(i); }, moveList(weapons[(size_t)i]));
            }
        };
        group("Ninja tools", "Kunai, shuriken and a katana, held in your hand.", "tool");
        group("Elemental scrolls", "Fire, Water, Lightning, Wind and Earth. Five jutsu each.", "scroll");
        group("Kekkei Genkai rings", "Sharingan, Rinnegan, Wood, Ice and Lava. Five jutsu each.", "ring");

        m.action("How to use", [] {
            notify("Open the ~y~weapon wheel~s~, highlight ~y~Fists~s~ and scroll. ~y~Attack~s~ = cast, ~y~Reload~s~ = next jutsu.");
        }, "Behind Fists in the weapon wheel. Attack casts, Reload cycles jutsu, mouse wheel swaps.");

        Menu& c = m.submenu("Chakra and safety");
        safetyMenu(c, "chakra", "Fire, explosion and steam proof while a ninja weapon is out.",
                   "Clears your wanted level while a ninja weapon is out (not during missions).");

        Menu& props = m.submenu("Hand props", "Which models are held, and where they sit in the hand.");
        heldMenu(props);
        props.text("Rock models", &rockModels, 120, {}, "Used by Earth, Rinnegan and Lava jutsu.");
        props.text("Log models", &logModels, 120, {}, "Used by Wood jutsu.");
        props.text("Tree models", &treeModels, 120, {}, "Used by Deep Forest.");
        props.text("Ice models", &iceModels, 120, {}, "Used by Flash Freeze.");
    }
};

REGISTER_MODULE(NinjaArts)
