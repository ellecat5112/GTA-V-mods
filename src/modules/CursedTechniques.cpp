// Jujutsu: Cursed Techniques - 24 standalone power "weapons", each playing like a sorcerer or
// curse from Jujutsu Kaisen, eight from each continuity:
//
//   Jujutsu Kaisen 0:   Yuta, Rika, Maki, Toge, Panda, Geto, Gojo, Miguel
//   Jujutsu Kaisen:     Yuji, Megumi, Nobara, Sukuna, Todo, Mahito, Jogo, Nanami
//   Jujutsu Kaisen Modulo: Yuka, Tsurugi, Maru, Dabura, Cross, Usami, the Inumaki heir, Yuji (2086)
//
// Five moves each. They live in the weapon wheel behind Fists (left/right there jumps between
// the three continuities) and in the F7 menu. Attack = use the move, Reload = next move, mouse
// wheel = next character. Everything is built from the game's own explosions, bullets, fire,
// physics, peds and screen effects: no third-party models or sounds. Summons use in-game peds,
// configurable in the .ini. The engine is shared with Ninja Arts (powers.h).
#include "../common/powers.h"

using namespace pw;

class CursedTechniques : public PowerModule
{
    enum Held { BLADE, STAFF, HAMMER, TALISMAN, HELD_COUNT };
    static const int BARE = -1;

    std::string dogModels, rikaModels, mahoragaModels, curseModels, rockModels, nailModels;
    bool domainTint = true;

    std::string preloadModels() override
    {
        return rockModels + "," + nailModels + "," + dogModels + "," + rikaModels + "," + mahoragaModels + "," + curseModels;
    }

    // ------------------------------------------------------------------ building blocks

    Weapon& add(const char* name, const char* group, int h)
    {
        weapons.push_back(Weapon{});
        weapons.back().name = name;
        weapons.back().group = group;
        weapons.back().held = h;
        return weapons.back();
    }

    static void M(Weapon& w, const char* n, int cost, int cd, std::function<void()> fn) { w.moves.push_back({ n, cost, cd, fn, 0 }); }

    // The words of a cursed speech user, on screen.
    void say(const std::string& words) { notify("~p~\"" + words + "\""); }

    const char* tint(const char* name) { return domainTint ? name : nullptr; }

    // Invisible cuts fanning out towards the crosshair (Dismantle and friends).
    void cuts(int count, float spread, int damage, float range = 45.0f)
    {
        for (int i = 0; i < count; ++i)
        {
            float a = count > 1 ? -spread + 2 * spread * i / (count - 1) : 0.0f;
            Vec3 d = norm(yawBy(dir, a) + Vec3{ 0, 0, frand(-0.03f, 0.03f) });
            Vec3 hp; int he;
            probe(origin, origin + d * range, me(), hp, he);
            Vec3 o = origin;
            after(i * 40, [this, o, hp, he, damage] {
                bullet(o, hp, "WEAPON_SNIPERRIFLE", damage, true);
                hurt(he, damage / 2);
                sparks(hp, 0.5f);
            });
        }
    }

    // A bolt from the sky onto p.
    void bolt(Vec3 p, int damage)
    {
        FORCE_LIGHTNING_FLASH();
        bullet(p + Vec3{ 0, 0, 40 }, p, "WEAPON_RAILGUN", damage, false);
        bullet(p + Vec3{ 0, 0, 2 }, p, "WEAPON_STUNGUN", 1, true);
        sparks(p, 2.0f);
    }

    // A point-blank hit: everyone just in front of the player.
    void punch(int damage, float push, float radius = 2.2f, float up = 3.0f)
    {
        Vec3 c = frontOfMe(1.4f);
        Vec3 f = flat(fwd(me()));
        for (int e : nearby(c, radius, true, true))
        {
            hurt(e, damage);
            fling(e, f * push + Vec3{ 0, 0, up }, 3000);
        }
    }

    // Black Flash: a hit with a 0.000001 s timing window... here it always lands.
    void blackFlash(int damage, float push)
    {
        Vec3 c = frontOfMe(1.4f);
        sparks(c, 2.5f);
        boom(c, EXP_RAILGUN, 0.3f, true, 0.6f);
        screenFx("ExplosionJosh3", 600);
        punch(damage, push, 2.8f, 5.0f);
    }

    // Pulls someone to the player.
    void pull(int t, float maxSpeed = 30.0f)
    {
        Vec3 to = pos(me()) - pos(t);
        fling(t, norm(to) * std::min(maxSpeed, len(to) * 1.6f) + Vec3{ 0, 0, 3 }, 3000);
    }

    // Swaps places with someone (Boogie Woogie).
    void swapWith(int t)
    {
        Vec3 a = pos(me()), b = pos(t);
        puff(a, 0.6f);
        puff(b, 0.6f);
        SET_ENTITY_COORDS_NO_OFFSET(t, a.x, a.y, a.z, FALSE, FALSE, FALSE);
        teleportMe(b);
        PLAY_SOUND_FRONTEND(-1, "CHECKPOINT_PERFECT", "HUD_MINI_GAME_SOUNDSET", TRUE);
    }

    // Leaps up and comes down on the aim point with a shockwave.
    void leapSlam(int damage, float radius)
    {
        Vec3 land = onGround(reach(30.0f));
        Vec3 d = flat(land - pos(me()));
        float h = dist(land, pos(me()));
        dashVel = d * std::min(25.0f, h * 1.2f) + Vec3{ 0, 0, 14.0f };
        dashUntil = now() + 250;
        dashEnd = nullptr;
        fireproofUntil = now() + 3000;
        after(1100, [this, damage, radius] {
            Vec3 c = onGround(pos(me()));
            boom(c, EXP_BULLET, 1.0f, true, 0.8f);
            puff(c, 1.2f);
            meleeAround(c, radius, damage, 12);
        });
    }

    // ------------------------------------------------------------------ the roster

    void buildArsenal() override
    {
        weapons.clear();
        const char* ZERO = "Jujutsu Kaisen 0";
        const char* MAIN = "Jujutsu Kaisen";
        const char* MOD = "Jujutsu Kaisen Modulo";

        // Shared moves (several characters use the same technique).
        auto dontMove = [this] {
            say("Don't move.");
            for (int e : inCone(25, 40, true)) hold(e, 6000, FREEZE, pos(e));
        };
        auto divineDogs = [this](int count, int hp) {
            int foe = pickTarget(6.0f, false);
            for (int i = 0; i < count; ++i)
                summon(dogModels, pos(me()) + yawBy(flat(dir), i ? 60.0f : -60.0f) * 2.0f, 40000, hp, nullptr, foe);
        };
        auto dismantle = [this] { cuts(5, 10.0f, 60); };
        auto cleave = [this](int damage) {
            int t = pickTarget(5.0f, true);
            if (!t) { notify("Cleave: aim at a person or vehicle."); return; }
            Vec3 p = pos(t);
            for (int i = 0; i < 3; ++i)
                after(i * 90, [this, t, p, damage] {
                    sparks(p + Vec3{ frand(-0.5f, 0.5f), frand(-0.5f, 0.5f), frand(0, 1.5f) }, 1.0f);
                    bullet(p + Vec3{ 0, 0, 1.5f }, p, "WEAPON_SNIPERRIFLE", damage / 3, true);
                    hurt(t, damage / 3);
                });
        };
        auto piercingBlood = [this](int damage) {
            beam(80.0f, "WEAPON_RAYPISTOL", damage, [this](Vec3 p) { fx("core", "blood_stab", p, 1.5f); }, 4.0f);
            Vec3 hp = reach(80.0f);
            bullet(origin, hp, "WEAPON_SNIPERRIFLE", damage, true);
        };

        // ===================================================== Jujutsu Kaisen 0

        Weapon& yuta = add("Yuta Okkotsu", ZERO, BLADE);
        M(yuta, "Katana Slash", 5, 700, [this] {
            dash(24, 250, [this] { meleeAround(frontOfMe(1.0f), 2.8f, 75, 7); sparks(frontOfMe(1.0f), 1.0f); });
        });
        M(yuta, "Copied Cursed Speech: Don't Move", 20, 3000, dontMove);
        M(yuta, "Rika: Manifest", 50, 45000, [this] {
            int r = summon(rikaModels, pos(me()) - flat(dir) * 2.0f, 40000, 2500, nullptr, pickTarget(6.0f, false));
            if (r) { shake(0.6f); notify("~p~Rika~s~ fights at your side for 40 s."); }
        });
        M(yuta, "Reverse Cursed Technique", 30, 12000, [this] {
            heal(200);
            regenUntil = now() + 8000;
            vanishFx(pos(me()));
            notify("~g~Reverse Cursed Technique~s~: healed, and healing for 8 s.");
        });
        M(yuta, "Pure Love Cannon", 70, 9000, [this] {
            screenFx("DMT_flight", 800);
            Vec3 end = reach(70.0f);
            along(origin + dir * 2.0f, end, 3.5f, 35, [this](Vec3 p) {
                boom(p, EXP_RAILGUN, 0.7f, false, 0.2f);
                for (int e : nearby(p, 3.5f)) hurt(e, 80);
            });
            after(900, [this, end] { boom(end, EXP_GRENADE, 1.5f, false, 1.0f); });
        });

        Weapon& rika = add("Rika Orimoto", ZERO, BARE);
        M(rika, "Grasp", 10, 1200, [this] {
            int t = pickTarget(5.0f, true);
            if (!t) { notify("Grasp: aim at a person or vehicle."); return; }
            pull(t);
            after(500, [this, t] { if (exists(t)) { hurt(t, 40); fling(t, Vec3{ 0, 0, 14 }); } });
        });
        M(rika, "Rampage", 25, 3000, [this] {
            for (int i = 0; i < 3; ++i)
                after(i * 350, [this] { Vec3 c = pos(me()); meleeAround(c, 5.0f, 45, 11); shake(0.4f); puff(c, 0.7f); });
        });
        M(rika, "Cursed Scream", 20, 2500, [this] {
            Vec3 c = pos(me());
            screenFx("ExplosionJosh3", 500);
            shake(1.0f);
            pushFrom(c, 14.0f, 18, 4);
            for (int e : nearby(c, 14.0f, true, false)) hurt(e, 15);
        });
        M(rika, "Crushing Embrace", 25, 4000, [this] {
            int t = pickPed("Crushing Embrace", 6.0f);
            if (!t) return;
            hold(t, 2500, GATHER, pos(me()) + flat(dir) * 1.5f + Vec3{ 0, 0, 1.5f });
            for (int i = 1; i <= 4; ++i) after(i * 500, [this, t] { hurt(t, 30); sparks(pos(t), 0.6f); });
        });
        M(rika, "Queen of Curses", 50, 30000, [this] {
            shieldUntil = now() + 10000;
            armorUntil = now() + 10000;
            shake(0.8f);
            notify("~p~Queen of Curses~s~: untouchable and stronger for 10 s.");
        });

        Weapon& maki = add("Maki Zen'in", ZERO, STAFF);
        M(maki, "Playful Cloud Combo", 0, 900, [this] {
            dash(20, 220, [this] {
                for (int i = 0; i < 3; ++i) after(i * 160, [this] { punch(40, 6); sparks(frontOfMe(1.2f), 0.8f); });
            });
        });
        M(maki, "Polearm Sweep", 0, 1500, [this] { meleeAround(pos(me()), 4.5f, 55, 10); puff(pos(me()), 0.5f); });
        M(maki, "Cursed Tool Throw", 0, 1200, [this] {
            Vec3 d = dir;
            throwProp(held[STAFF].models, 50, 0, d, [this, d](Vec3 p, int e) {
                bullet(p - d * 0.6f, p + d * 0.4f, "WEAPON_SNIPERRIFLE", 90, true);
                hurt(e, 60);
                for (int x : nearby(p, 2.0f)) fling(x, flat(d) * 10 + Vec3{ 0, 0, 3 });
            });
        });
        M(maki, "Heavenly Restriction", 0, 25000, [this] {
            armorUntil = now() + 20000;
            notify("~y~Heavenly Restriction~s~: no cursed energy, all body. Faster, higher, harder for 20 s.");
        });
        M(maki, "Split Soul Katana", 0, 5000, [this] {
            dash(30, 260, [this] {
                Vec3 c = frontOfMe(1.2f);
                sparks(c, 2.0f);
                for (int e : nearby(c, 3.0f, true, true))
                {
                    if (IS_ENTITY_A_PED(e)) hurt(e, 400);
                    else boom(pos(e), EXP_BULLET, 0.6f, true, 0.3f);
                }
            });
        });

        Weapon& toge = add("Toge Inumaki", ZERO, BARE);
        M(toge, "Don't Move", 15, 2500, dontMove);
        M(toge, "Blast Away", 20, 2000, [this] { say("Blast away."); pushCone(30, 40, 30, 6, true); shake(0.4f); });
        M(toge, "Sleep", 20, 3000, [this] {
            say("Sleep.");
            for (int e : inCone(25, 45, false))
                if (IS_ENTITY_A_PED(e) && !IS_PED_IN_ANY_VEHICLE(e, FALSE)) SET_PED_TO_RAGDOLL(e, 12000, 12000, 0, FALSE, FALSE, FALSE);
        });
        M(toge, "Crush", 30, 3500, [this] {
            say("Crush.");
            for (int e : inCone(20, 35, true))
            {
                hurt(e, 70);
                fling(e, Vec3{ 0, 0, -15 }, 4000);
                if (IS_ENTITY_A_VEHICLE(e)) boom(pos(e), EXP_BULLET, 0.5f, true, 0.2f);
            }
        });
        M(toge, "Twist", 35, 5000, [this] {
            say("Twist.");
            Vec3 c = onGround(reach(25.0f));
            for (int e : inCone(25, 35, false)) { hold(e, 3500, TORNADO, c); hurt(e, 30); }
        });

        Weapon& panda = add("Panda", ZERO, BARE);
        M(panda, "Panda Punch", 0, 600, [this] { dash(16, 200, [this] { punch(55, 9); }); });
        M(panda, "Drumming Beat", 20, 2500, [this] {
            int t = pickTarget(4.0f, false);
            if (!t) { notify("Drumming Beat: aim at someone."); return; }
            dash(22, 200, [this, t] {
                if (!exists(t)) return;
                boom(pos(t), EXP_BULLET, 0.5f, true, 0.4f);
                hurt(t, 150);
                fling(t, flat(dir) * 16 + Vec3{ 0, 0, 4 });
            });
        });
        M(panda, "Gorilla Core", 30, 20000, [this] {
            armorUntil = now() + 15000;
            notify("~y~Gorilla Core~s~: harder hits and higher jumps for 15 s.");
        });
        M(panda, "Bear Hug", 15, 3000, [this] {
            int t = pickPed("Bear Hug", 4.0f);
            if (!t) return;
            hold(t, 2000, FREEZE, pos(t));
            for (int i = 1; i <= 4; ++i) after(i * 400, [this, t] { hurt(t, 25); });
            after(2100, [this, t] { if (exists(t)) fling(t, flat(dir) * 12 + Vec3{ 0, 0, 6 }); });
        });
        M(panda, "Ground Slam", 25, 4000, [this] {
            Vec3 c = onGround(pos(me()));
            boom(c, EXP_BULLET, 1.0f, true, 0.9f);
            meleeAround(c, 6.0f, 50, 9);
            ring(c, 3.0f, 8, [this](Vec3 p) { puff(p, 0.5f); });
        });

        Weapon& geto = add("Suguru Geto", ZERO, TALISMAN);
        M(geto, "Cursed Spirit Manipulation", 35, 25000, [this] {
            int foe = pickTarget(6.0f, false);
            for (int i = 0; i < 3; ++i)
                summon(curseModels, pos(me()) + yawBy(flat(dir), -60.0f + 60.0f * i) * 2.5f, 35000, 400, nullptr, foe);
            notify("~p~Cursed spirits~s~ released for 35 s.");
        });
        M(geto, "Rainbow Dragon", 30, 3000, [this] {
            Vec3 end = reach(40.0f);
            along(origin + dir * 2.0f, end, 2.5f, 50, [this](Vec3 p) {
                puff(p, 0.6f);
                boom(p, EXP_BULLET, 0.4f, true, 0.1f);
                for (int e : nearby(p, 3.0f)) { hurt(e, 25); fling(e, flat(dir) * 12 + Vec3{ 0, 0, 6 }); }
            });
        });
        M(geto, "Swarm Curse", 15, 900, [this] {
            for (int i = 0; i < 10; ++i)
            {
                Vec3 d = norm(yawBy(dir, frand(-12, 12)) + Vec3{ 0, 0, frand(-0.05f, 0.08f) });
                Vec3 o = origin;
                after(i * 45, [this, o, d] { bullet(o, o + d * 40.0f, "WEAPON_RAYPISTOL", 15, true); puff(o + d * 3.0f, 0.2f); });
            }
        });
        M(geto, "Absorb Curse", 0, 20000, [this] {
            energy = energyMax;
            heal(100);
            vanishFx(pos(me()));
            notify("~p~Absorbed a curse~s~: cursed energy full.");
        });
        M(geto, "Maximum: Uzumaki", 80, 12000, [this] {
            Vec3 g = onGround(reach(40.0f)), c = g + Vec3{ 0, 0, 6 };
            for (int e : nearby(g, 20.0f)) hold(e, 3000, GATHER, c);
            for (int i = 0; i < 12; ++i) after(i * 220, [this, c, i] { puff(c + Vec3{ std::cos(i * 0.9f) * 3, std::sin(i * 0.9f) * 3, 0 }, 0.8f); });
            after(3000, [this, c] {
                boom(c, EXP_GRENADE, 2.0f, false, 1.2f);
                for (int e : nearby(c, 10.0f)) hurt(e, 150);
            });
        });

        Weapon& gojo = add("Satoru Gojo", ZERO, BARE);
        M(gojo, "Infinity", 40, 25000, [this] {
            shieldUntil = now() + 15000;
            notify("~b~Infinity~s~: nothing reaches you for 15 s.");
        });
        M(gojo, "Lapse: Blue", 30, 3500, [this] {
            Vec3 g = onGround(reach(40.0f)), c = g + Vec3{ 0, 0, 2.5f };
            for (int e : nearby(g, 15.0f)) hold(e, 2500, GATHER, c);
            for (int i = 0; i < 8; ++i) after(i * 300, [this, c] { sparks(c, 1.5f); });
            after(2500, [this, c] { boom(c, EXP_RAILGUN, 0.8f, false, 0.6f); });
        });
        M(gojo, "Reversal: Red", 35, 3500, [this] {
            launch(0, origin + dir * 1.5f, dir, 55, 90, [this](Vec3 p, int) {
                boom(p, EXP_RAILGUN, 1.0f, false, 0.8f);
                pushFrom(p, 15.0f, 40, 8);
                for (int e : nearby(p, 6.0f)) hurt(e, 90);
            }, 0, [this](Vec3 p) { sparks(p, 0.8f); }, 5.0f);
        });
        M(gojo, "Hollow Technique: Purple", 90, 15000, [this] {
            screenFx("DMT_flight", 1000);
            slowUntil = now() + 1200;
            Vec3 start = origin + dir * 2.0f, end = origin + dir * 90.0f;
            after(900, [this, start, end] {
                along(start, end, 4.0f, 25, [this](Vec3 p) {
                    boom(p, EXP_RAILGUN, 1.2f, false, 0.3f);
                    boom(p, EXP_BULLET, 1.0f, true, 0.0f);
                    for (int e : nearby(p, 5.0f)) hurt(e, 400);
                });
            });
        });
        M(gojo, "Domain Expansion: Unlimited Void", 100, 60000, [this] {
            domain("Domain Expansion: Unlimited Void", pos(me()), 25.0f, 12000, 900, tint("DrugsMichaelAliensFight"), 80, 160, 255,
                   [this](int e) {
                       hold(e, 1200, FREEZE, pos(e));
                       if (IS_ENTITY_A_PED(e) && !IS_PED_IN_ANY_VEHICLE(e, FALSE)) SET_PED_TO_RAGDOLL(e, 1200, 1200, 0, FALSE, FALSE, FALSE);
                   });
        });

        Weapon& miguel = add("Miguel Oduol", ZERO, STAFF);
        M(miguel, "Black Rope Lash", 10, 1200, [this] {
            int t = pickTarget(5.0f, true);
            if (!t) { notify("Rope Lash: aim at a person or vehicle."); return; }
            hurt(t, 25);
            pull(t, 22.0f);
        });
        M(miguel, "Black Rope Bind", 20, 3000, [this] {
            int t = pickTarget(5.0f, true);
            if (!t) { notify("Rope Bind: aim at a person or vehicle."); return; }
            hold(t, 7000, FREEZE, pos(t));
            sparks(pos(t), 1.0f);
        });
        M(miguel, "Technique Unravel", 25, 5000, [this] {
            Vec3 c = pos(me());
            STOP_FIRE_IN_RANGE(c.x, c.y, c.z, 20.0f);
            for (int e : inCone(18, 45, false)) { hurt(e, 20); fling(e, flat(dir) * 15 + Vec3{ 0, 0, 3 }); }
            notify("~y~Black Rope~s~: fires out, techniques unravelled.");
        });
        M(miguel, "Ritual Dance", 25, 4000, [this] {
            for (int i = 0; i < 4; ++i)
                after(i * 300, [this] { Vec3 c = pos(me()); meleeAround(c, 4.0f, 35, 8); puff(c, 0.4f); });
        });
        M(miguel, "Rope Whirlwind", 40, 7000, [this] {
            Vec3 c = onGround(reach(30.0f));
            for (int e : nearby(c, 10.0f)) hold(e, 5000, TORNADO, c);
        });

        // ===================================================== Jujutsu Kaisen

        Weapon& yuji = add("Yuji Itadori", MAIN, BARE);
        M(yuji, "Divergent Fist", 5, 700, [this] {
            dash(18, 200, [this] {
                punch(35, 5);
                after(250, [this] { punch(45, 10); sparks(frontOfMe(1.3f), 1.0f); });  // the delayed second impact
            });
        });
        M(yuji, "Black Flash", 25, 3000, [this] { dash(20, 200, [this] { blackFlash(180, 20); }); });
        M(yuji, "Manji Kick", 10, 1500, [this] { punch(50, 4, 2.4f, 14.0f); });
        M(yuji, "Piercing Blood", 30, 2500, [piercingBlood] { piercingBlood(120); });
        M(yuji, "Superhuman Sprint", 20, 20000, [this] {
            armorUntil = now() + 15000;
            notify("~y~Superhuman body~s~: run faster, jump higher, hit harder for 15 s.");
        });

        Weapon& megumi = add("Megumi Fushiguro", MAIN, BARE);
        M(megumi, "Divine Dogs", 30, 20000, [divineDogs] { divineDogs(2, 600); });
        M(megumi, "Nue", 20, 2000, [this] { bolt(target, 110); });
        M(megumi, "Max Elephant", 35, 4000, [this] {
            Vec3 f = flat(dir), c = onGround(reach(30.0f));
            for (int i = 0; i < 16; ++i)
            {
                Vec3 p = c + Vec3{ frand(-5, 5), frand(-5, 5), frand(4, 8) };
                after(i * 70, [this, p, f] {
                    boom(p, EXP_WATER, 1.0f, false, 0.1f);
                    for (int e : nearby(p, 4.0f)) fling(e, f * 10 + Vec3{ 0, 0, -6 });
                });
            }
            STOP_FIRE_IN_RANGE(c.x, c.y, c.z, 15.0f);
        });
        M(megumi, "Toad", 10, 1500, [this] {
            int t = pickTarget(5.0f, false);
            if (!t) { notify("Toad: aim at someone."); return; }
            pull(t, 25.0f);
        });
        M(megumi, "Domain Expansion: Chimera Shadow Garden", 90, 60000, [this] {
            domain("Domain Expansion: Chimera Shadow Garden", pos(me()), 22.0f, 12000, 1000, tint("glasses_black"), 20, 20, 40,
                   [this](int e) {
                       hold(e, 1100, FREEZE, pos(e));
                       hurt(e, 15);
                   },
                   [this](Vec3 c) { puff(c + Vec3{ frand(-10, 10), frand(-10, 10), 0.5f }, 0.8f); });
        });

        Weapon& nobara = add("Nobara Kugisaki", MAIN, HAMMER);
        auto nail = [this](Vec3 d, int damage, bool explode) {
            throwProp(nailModels, 55, 0, d, [this, d, damage, explode](Vec3 p, int e) {
                bullet(p - d * 0.6f, p + d * 0.4f, "WEAPON_PISTOL", damage, true);
                hurt(e, damage / 2);
                if (explode) after(600, [this, p] { boom(p, EXP_BULLET, 0.4f, false, 0.2f); sparks(p, 1.0f); });
            });
        };
        M(nobara, "Hairpin", 15, 1200, [this, nail] { for (float a : { -4.0f, 0.0f, 4.0f }) nail(yawBy(dir, a), 25, true); });
        M(nobara, "Nail Barrage", 10, 900, [this, nail] {
            Vec3 d = dir;
            for (int i = 0; i < 6; ++i) after(i * 60, [nail, d] { nail(yawBy(d, frand(-6, 6)), 20, false); });
        });
        M(nobara, "Resonance", 25, 3000, [this] {
            int t = pickTarget(5.0f, true);
            if (!t) { notify("Resonance: aim at a person or vehicle."); return; }
            sparks(pos(t), 1.5f);
            hurt(t, 110);
            if (IS_ENTITY_A_VEHICLE(t)) boom(pos(t), EXP_BULLET, 0.8f, true, 0.3f);
            else fling(t, Vec3{ 0, 0, 4 });
        });
        M(nobara, "Hammer Smash", 0, 700, [this] { punch(60, 9); });
        M(nobara, "Straw Doll: Resonance Burst", 45, 8000, [this] {
            Vec3 c = target;
            for (int e : nearby(c, 15.0f))
            {
                sparks(pos(e), 1.0f);
                hurt(e, 60);
                fling(e, Vec3{ 0, 0, 5 });
            }
            shake(0.5f);
        });

        Weapon& sukuna = add("Ryomen Sukuna", MAIN, BARE);
        M(sukuna, "Dismantle", 15, 700, dismantle);
        M(sukuna, "Cleave", 25, 2000, [cleave] { cleave(300); });
        M(sukuna, "Fuga: Open", 50, 6000, [this] {
            launch(0, origin + dir * 2.0f, dir, 45, 90, [this](Vec3 p, int) {
                boom(p, EXP_GRENADE, 1.5f, false, 1.0f);
                ring(onGround(p), 5.0f, 12, [this](Vec3 q) { boom(q, EXP_FLAME_BURST, 0.8f, false, 0.0f); fire(q, 8000); }, 25);
            }, 0, [this](Vec3 p) { boom(p, EXP_MOLOTOV, 0.2f, false, 0.0f); }, 3.0f);
        });
        M(sukuna, "World-Cutting Slash", 85, 15000, [this] {
            Vec3 f = flat(dir), side{ -f.y, f.x, 0 };
            Vec3 c = onGround(reach(35.0f)) + Vec3{ 0, 0, 1.0f };
            screenFx("ExplosionJosh3", 500);
            along(c - side * 20.0f, c + side * 20.0f, 2.0f, 15, [this](Vec3 p) {
                bullet(p + Vec3{ 0, 0, 3 }, p, "WEAPON_RAILGUN", 250, true);
                sparks(p, 1.2f);
                for (int e : nearby(p, 2.5f)) hurt(e, 500);
            });
        });
        M(sukuna, "Domain Expansion: Malevolent Shrine", 100, 60000, [this] {
            domain("Domain Expansion: Malevolent Shrine", pos(me()), 30.0f, 10000, 500, tint("REDMIST"), 200, 20, 20,
                   [this](int e) {
                       hurt(e, 20);
                       if (IS_ENTITY_A_VEHICLE(e) && frand(0, 1) < 0.3f) boom(pos(e), EXP_BULLET, 0.4f, true, 0.0f);
                   },
                   [this](Vec3 c) {
                       for (int i = 0; i < 4; ++i)
                       {
                           Vec3 p = onGround(c + Vec3{ frand(-25, 25), frand(-25, 25), 0 });
                           bullet(p + Vec3{ 0, 0, 2 }, p, "WEAPON_SNIPERRIFLE", 30, true);
                           sparks(p, 0.6f);
                       }
                   });
        });

        Weapon& todo = add("Aoi Todo", MAIN, BARE);
        M(todo, "Boogie Woogie", 10, 800, [this] {
            int t = pickTarget(5.0f, true);
            if (!t) { notify("Boogie Woogie: aim at a person or vehicle."); return; }
            swapWith(t);
        });
        M(todo, "Shuffle", 15, 1500, [this] {
            std::vector<int> v = nearby(target, 15.0f, true, false);
            if (v.size() < 2) { notify("Shuffle: needs two people near the crosshair."); return; }
            int a = v[0], b = v[1];
            Vec3 pa = pos(a), pb = pos(b);
            SET_ENTITY_COORDS_NO_OFFSET(a, pb.x, pb.y, pb.z, FALSE, FALSE, FALSE);
            SET_ENTITY_COORDS_NO_OFFSET(b, pa.x, pa.y, pa.z, FALSE, FALSE, FALSE);
            puff(pa, 0.5f); puff(pb, 0.5f);
            PLAY_SOUND_FRONTEND(-1, "CHECKPOINT_PERFECT", "HUD_MINI_GAME_SOUNDSET", TRUE);
        });
        M(todo, "Clap Feint", 20, 2500, [this] {
            int t = pickTarget(5.0f, false);
            if (!t) { notify("Clap Feint: aim at someone."); return; }
            swapWith(t);
            after(200, [this, t] {
                if (!exists(t)) return;
                SET_ENTITY_HEADING(me(), yawOf(pos(t) - pos(me())));
                Vec3 f = flat(pos(t) - pos(me()));
                hurt(t, 80);
                fling(t, f * 14 + Vec3{ 0, 0, 5 });
                sparks(pos(t), 1.2f);
            });
        });
        M(todo, "Black Flash", 25, 3000, [this] { dash(20, 200, [this] { blackFlash(180, 22); }); });
        M(todo, "Besto Friendo Slam", 30, 5000, [this] { leapSlam(70, 6.0f); });

        Weapon& mahito = add("Mahito", MAIN, BARE);
        M(mahito, "Idle Transfiguration", 30, 3000, [this] {
            int t = pickPed("Idle Transfiguration", 4.0f);
            if (!t) return;
            if (IS_ENTITY_A_MISSION_ENTITY(t)) { notify("Idle Transfiguration: that soul is part of the story."); return; }
            hold(t, 1200, FREEZE, pos(t));
            vanishFx(pos(t));
            after(1200, [t] { if (exists(t)) SET_ENTITY_HEALTH(t, 0, 0, 0); });
        });
        M(mahito, "Transfigured Humans", 35, 25000, [this] {
            int foe = pickTarget(6.0f, false);
            for (int i = 0; i < 3; ++i)
                summon(curseModels, pos(me()) + yawBy(flat(dir), -50.0f + 50.0f * i) * 2.5f, 30000, 300, nullptr, foe);
        });
        M(mahito, "Body Repel", 15, 1200, [this] {
            for (int e : inCone(8, 40, true)) { hurt(e, 55); fling(e, flat(dir) * 15 + Vec3{ 0, 0, 3 }); }
            sparks(frontOfMe(1.5f), 1.0f);
        });
        M(mahito, "Polymorphic Soul Isomer", 45, 6000, [this] {
            int obj = prop(rockModels, origin, Vec3{ 0, 0, 0 }, 15000);
            launch(obj, origin, dir, 30, 80, [this](Vec3 p, int) {
                boom(p, EXP_GRENADE, 1.2f, false, 0.8f);
                for (int e : nearby(p, 8.0f)) hurt(e, 80);
            }, 300);
        });
        M(mahito, "Domain Expansion: Self-Embodiment of Perfection", 100, 60000, [this] {
            domain("Domain Expansion: Self-Embodiment of Perfection", pos(me()), 20.0f, 9000, 1500, tint("DrugsTrevorClownsFight"), 120, 200, 200,
                   [this](int e) {
                       if (!IS_ENTITY_A_PED(e) || IS_PED_IN_ANY_VEHICLE(e, FALSE)) return;
                       hurt(e, 70);
                       SET_PED_TO_RAGDOLL(e, 1400, 1400, 0, FALSE, FALSE, FALSE);
                       vanishFx(pos(e));
                   });
        });

        Weapon& jogo = add("Jogo", MAIN, BARE);
        M(jogo, "Ember Insects", 15, 900, [this] {
            for (float a : { -15.0f, -7.0f, 0.0f, 7.0f, 15.0f })
                launch(0, origin + dir * 1.5f, yawBy(dir, a), 25, 50, [this](Vec3 p, int) { boom(p, EXP_MOLOTOV, 0.5f, false, 0.1f); },
                       0, [this](Vec3 p) { boom(p, EXP_FLAME_BURST, 0.05f, false, 0.0f); }, 6.0f);
        });
        M(jogo, "Flame Stream", 25, 2000, [this] {
            along(origin + dir * 2.0f, reach(25.0f), 2.0f, 40, [this](Vec3 p) { boom(p, EXP_DIR_FLAME, 1.0f, false, 0.1f); });
        });
        M(jogo, "Volcano Eruption", 40, 5000, [this] {
            Vec3 c = onGround(reach(40.0f));
            shake(0.8f);
            boom(c, EXP_FLAME_BURST, 1.5f, false, 0.6f);
            for (int e : nearby(c, 6.0f)) fling(e, Vec3{ frand(-3, 3), frand(-3, 3), 18 });
            for (int i = 0; i < 6; ++i)
            {
                Vec3 p = onGround(c + Vec3{ frand(-5, 5), frand(-5, 5), 0 });
                after(200 + i * 200, [this, p] { boom(p, EXP_MOLOTOV, 0.8f, false, 0.3f); });
            }
        });
        M(jogo, "Maximum: Meteor", 80, 15000, [this] {
            Vec3 c = onGround(reach(60.0f)), sky = c + Vec3{ 0, 0, 60 };
            int obj = prop(rockModels, sky, Vec3{ 0, 0, 0 }, 15000);
            launch(obj, sky, Vec3{ 0, 0, -1 }, 30, 70, [this](Vec3 p, int) {
                boom(p, EXP_GRENADE, 2.5f, false, 1.5f);
                ring(p, 7.0f, 10, [this](Vec3 q) { boom(q, EXP_MOLOTOV, 1.0f, false, 0.2f); fire(q, 10000); }, 20);
                for (int e : nearby(p, 12.0f)) hurt(e, 150);
            }, 200, [this](Vec3 p) { boom(p, EXP_FLAME_BURST, 0.3f, false, 0.0f); }, 6.0f);
            notify("~o~Maximum: Meteor~s~ incoming.");
        });
        M(jogo, "Domain Expansion: Coffin of the Iron Mountain", 100, 60000, [this] {
            fireproofUntil = now() + 12000;
            domain("Domain Expansion: Coffin of the Iron Mountain", pos(me()), 22.0f, 10000, 1000, tint("glasses_orange"), 255, 90, 0,
                   [this](int e) { hurt(e, 25); START_ENTITY_FIRE(e); },
                   [this](Vec3 c) {
                       for (int i = 0; i < 3; ++i) boom(onGround(c + Vec3{ frand(-18, 18), frand(-18, 18), 0 }), EXP_FLAME_BURST, 0.6f, false, 0.1f);
                   });
        });

        Weapon& nanami = add("Kento Nanami", MAIN, BLADE);
        M(nanami, "Ratio Technique: 7:3", 15, 1500, [this] {
            int t = pickTarget(4.0f, true);
            if (!t) { notify("Ratio Technique: aim at a person or vehicle."); return; }
            Vec3 p = pos(t) + Vec3{ 0, 0, 0.3f };  // the weak point, a bit above the middle
            sparks(p, 1.2f);
            hurt(t, 140);
            if (IS_ENTITY_A_VEHICLE(t)) boom(p, EXP_BULLET, 0.6f, true, 0.2f);
        });
        M(nanami, "Blunt Blade Dash", 5, 800, [this] { dash(22, 240, [this] { meleeAround(frontOfMe(1.0f), 2.6f, 65, 8); }); });
        M(nanami, "Collapse", 40, 6000, [this] {
            Vec3 c = onGround(reach(30.0f));
            ring(c, 4.0f, 8, [this](Vec3 p) { boom(p, EXP_BULLET, 0.8f, true, 0.3f); riseProp(rockModels, p, frand(0, 360), frand(-30, 30), 8000, 1.5f); }, 40);
            for (int e : nearby(c, 7.0f)) { hurt(e, 60); fling(e, Vec3{ frand(-4, 4), frand(-4, 4), 6 }); }
        });
        M(nanami, "Overtime", 30, 30000, [this] {
            armorUntil = now() + 20000;
            notify("~y~Overtime~s~: the binding vow is lifted. Stronger for 20 s.");
        });
        M(nanami, "Overtime Barrage", 30, 4000, [this] {
            int t = pickTarget(4.0f, false);
            if (!t) { notify("Overtime Barrage: aim at someone."); return; }
            for (int i = 0; i < 5; ++i) after(i * 150, [this, t] { if (exists(t)) { hurt(t, 35); sparks(pos(t), 0.6f); } });
        });

        // ===================================================== Jujutsu Kaisen Modulo

        Weapon& yuka = add("Yuka Okkotsu", MOD, BARE);
        M(yuka, "Divine Dog: Totality", 35, 25000, [divineDogs] { divineDogs(1, 1500); });
        M(yuka, "Nue: Thunder Wings", 30, 3000, [this] {
            Vec3 c = target;
            for (int i = 0; i < 3; ++i)
            {
                Vec3 p = i ? c + Vec3{ frand(-4, 4), frand(-4, 4), 0 } : c;
                after(i * 250, [this, p] { bolt(p, 90); });
            }
        });
        M(yuka, "Great Serpent", 30, 3500, [this] {
            int t = pickTarget(5.0f, true);
            if (!t) { notify("Great Serpent: aim at a person or vehicle."); return; }
            Vec3 g = onGround(pos(t));
            riseProp(rockModels, g, frand(0, 360), 0, 4000, 2.0f);
            hurt(t, 60);
            fling(t, Vec3{ 0, 0, 22 }, 5000);
        });
        M(yuka, "Rabbit Escape", 20, 8000, [this] {
            Vec3 c = pos(me());
            for (int i = 0; i < 12; ++i) after(i * 60, [this, c] { puff(c + Vec3{ frand(-4, 4), frand(-4, 4), 0.3f }, 0.5f); });
            slowUntil = now() + 3000;
            dir = norm(Vec3{ -dir.x, -dir.y, 0.1f });
            dash(20, 300, nullptr);
        });
        M(yuka, "Mahoraga", 90, 90000, [this] {
            int m = summon(mahoragaModels, pos(me()) + flat(dir) * 3.0f, 60000, 5000, nullptr, pickTarget(6.0f, false));
            if (!m) return;
            SET_PED_CAN_RAGDOLL(m, FALSE);
            shake(1.0f);
            FORCE_LIGHTNING_FLASH();
            notify("~p~With this treasure I summon...~s~ Mahoraga fights for 60 s.");
        });

        Weapon& tsurugi = add("Tsurugi Okkotsu", MOD, BLADE);
        M(tsurugi, "Quick Draw", 0, 700, [this] {
            dash(30, 200, [this] { meleeAround(frontOfMe(1.0f), 3.0f, 90, 9); sparks(frontOfMe(1.0f), 1.2f); });
        });
        M(tsurugi, "Heavenly Speed", 0, 25000, [this] {
            armorUntil = now() + 20000;
            notify("~y~Heavenly Restriction~s~: zero cursed energy, all speed for 20 s.");
        });
        M(tsurugi, "New Shadow Style: Simple Domain", 0, 30000, [this] {
            domain("New Shadow Style: Simple Domain", pos(me()), 4.5f, 8000, 400, nullptr, 230, 230, 230,
                   [this](int e) {
                       hurt(e, 45);
                       fling(e, flat(pos(e) - dom.c) * 9 + Vec3{ 0, 0, 2 }, 2000);
                       sparks(pos(e), 0.6f);
                   });
        });
        M(tsurugi, "Blade Throw", 0, 1500, [this] {
            Vec3 d = dir;
            throwProp(held[BLADE].models, 55, 900, d, [this, d](Vec3 p, int e) {
                bullet(p - d * 0.6f, p + d * 0.4f, "WEAPON_SNIPERRIFLE", 110, true);
                hurt(e, 70);
            });
        });
        M(tsurugi, "Gifted Leap", 0, 4000, [this] { leapSlam(80, 5.0f); });

        Weapon& maru = add("Maru", MOD, BARE);
        M(maru, "Chaos", 30, 3000, [this] {
            Vec3 c = onGround(reach(30.0f));
            for (int e : nearby(c, 15.0f)) fling(e, Vec3{ frand(-14, 14), frand(-14, 14), frand(4, 12) }, 4000);
            ring(c, 5.0f, 8, [this](Vec3 p) { puff(p, 0.5f); });
        });
        M(maru, "Order", 30, 4000, [this] {
            Vec3 c = onGround(reach(30.0f));
            for (int e : nearby(c, 15.0f)) hold(e, 6000, FREEZE, pos(e));
            ring(c, 8.0f, 12, [this](Vec3 p) { sparks(p, 0.6f); });
        });
        M(maru, "Chaos and Order", 60, 9000, [this] {
            Vec3 g = onGround(reach(30.0f)), c = g + Vec3{ 0, 0, 4 };
            for (int e : nearby(g, 18.0f)) hold(e, 2500, GATHER, c);
            after(2600, [this, c] {
                boom(c, EXP_BULLET, 1.0f, true, 0.8f);
                for (int e : nearby(c, 10.0f)) { hurt(e, 60); fling(e, Vec3{ frand(-18, 18), frand(-18, 18), 10 }, 4000); }
            });
        });
        M(maru, "Borrowed Technique: Soul Touch", 35, 4000, [this] {
            int t = pickPed("Soul Touch", 4.0f);
            if (!t) return;
            if (IS_ENTITY_A_MISSION_ENTITY(t)) { notify("Soul Touch: that soul is part of the story."); return; }
            hold(t, 1000, FREEZE, pos(t));
            vanishFx(pos(t));
            after(1000, [t] { if (exists(t)) SET_ENTITY_HEALTH(t, 0, 0, 0); });
        });
        M(maru, "Soul Mending", 30, 15000, [this] {
            heal(200);
            regenUntil = now() + 10000;
            for (int c : clones) if (exists(c)) SET_ENTITY_HEALTH(c, GET_ENTITY_MAX_HEALTH(c), 0, 0);
            vanishFx(pos(me()));
            notify("~g~Soul Mending~s~: you and your allies are healed.");
        });

        Weapon& dabura = add("Dabura Karaba", MOD, BARE);
        M(dabura, "Light", 15, 900, [this] {
            beam(100.0f, "WEAPON_RAILGUN", 120, [this](Vec3 p) { sparks(p, 0.6f); }, 5.0f);
        });
        M(dabura, "Light Rain", 50, 6000, [this] {
            Vec3 c = target;
            for (int i = 0; i < 10; ++i)
            {
                Vec3 p = onGround(c + Vec3{ frand(-10, 10), frand(-10, 10), 0 });
                after(i * 120, [this, p] { bullet(p + Vec3{ 0, 0, 50 }, p, "WEAPON_RAILGUN", 120, false); sparks(p, 1.5f); });
            }
        });
        M(dabura, "Killing Intent", 35, 6000, [this] {
            Vec3 c = pos(me());
            screenFx("DeathFailOut", 800);
            shake(0.6f);
            for (int e : nearby(c, 30.0f, true, false))
            {
                if (!IS_ENTITY_A_PED(e) || IS_PED_IN_ANY_VEHICLE(e, FALSE)) continue;
                hurt(e, 25);
                SET_PED_TO_RAGDOLL(e, 6000, 6000, 0, FALSE, FALSE, FALSE);
            }
            notify("~r~Killing intent~s~ that has no word in any human language.");
        });
        M(dabura, "Cursed Technique Reversal", 40, 6000, [this] {
            Vec3 c = pos(me()) + Vec3{ 0, 0, 1.0f };
            for (int e : nearby(c, 22.0f)) hold(e, 1500, GATHER, c + flat(pos(e) - c) * 3.0f);
            after(1600, [this] { pushFrom(pos(me()), 12.0f, 35, 8); boom(pos(me()), EXP_RAILGUN, 0.5f, true, 0.8f); });
        });
        M(dabura, "Simurian Champion", 50, 30000, [this] {
            shieldUntil = now() + 12000;
            armorUntil = now() + 12000;
            notify("~r~Simurian Champion~s~: untouchable and stronger for 12 s.");
        });

        Weapon& cross = add("Cross", MOD, BARE);
        M(cross, "Pulse Shot", 5, 400, [this] {
            for (int i = 0; i < 3; ++i) after(i * 80, [this] { bullet(origin, reach(80.0f), "WEAPON_RAYPISTOL", 30, false); });
        });
        M(cross, "Phase Step", 15, 1500, [this] {
            Vec3 to = reach(25.0f) - flat(dir) * 1.0f;
            vanishFx(pos(me()));
            teleportMe(to);
            puff(to, 0.5f);
        });
        M(cross, "Scatter Volley", 25, 2500, [this] {
            for (int i = 0; i < 10; ++i)
            {
                Vec3 d = yawBy(dir, -25.0f + 50.0f * i / 9.0f);
                Vec3 o = origin;
                after(i * 40, [this, o, d] { bullet(o, o + d * 50.0f, "WEAPON_RAYPISTOL", 35, false); });
            }
        });
        M(cross, "Dispatch Barrier", 35, 20000, [this] {
            shieldUntil = now() + 8000;
            notify("~b~Barrier~s~ up for 8 s.");
        });
        M(cross, "Simurian Cannon", 60, 8000, [this] {
            Vec3 end = reach(90.0f);
            beam(90.0f, "WEAPON_RAILGUN", 200, [this](Vec3 p) { boom(p, EXP_BULLET, 0.4f, true, 0.0f); }, 6.0f);
            after(400, [this, end] { boom(end, EXP_GRENADE, 1.5f, false, 0.8f); });
        });

        Weapon& usami = add("Usami", MOD, TALISMAN);
        M(usami, "Binding Talisman", 15, 2500, [this] {
            int t = pickTarget(5.0f, true);
            if (!t) { notify("Binding Talisman: aim at a person or vehicle."); return; }
            hold(t, 8000, FREEZE, pos(t));
            prop(held[TALISMAN].models, pos(t) + Vec3{ 0, 0, 1.0f }, Vec3{ 0, 0, 0 }, 8000);
        });
        M(usami, "Cursed Energy Bolt", 10, 700, [this] {
            launch(0, origin + dir * 1.5f, dir, 45, 80, [this](Vec3 p, int e) {
                boom(p, EXP_BULLET, 0.4f, true, 0.2f);
                sparks(p, 0.8f);
                hurt(e, 45);
            }, 0, [this](Vec3 p) { sparks(p, 0.3f); }, 4.0f);
        });
        M(usami, "Barrier Wall", 25, 5000, [this] {
            Vec3 f = flat(dir), side{ -f.y, f.x, 0 };
            Vec3 c = pos(me()) + f * 4.0f;
            for (int k = -2; k <= 2; ++k) riseProp(rockModels, onGround(c + side * (k * 2.2f)), yawOf(f) + k * 25.0f, 0, 15000);
        });
        M(usami, "Veil", 40, 30000, [this] {
            domain("Veil", pos(me()), 25.0f, 15000, 1000, tint("glasses_black"), 20, 20, 20,
                   [this](int e) { if (IS_ENTITY_A_VEHICLE(e)) hold(e, 1100, FREEZE, pos(e)); });
            notify("~s~\"Emerge from the darkness, blacker than black.\" Vehicles can't leave the veil.");
        });
        M(usami, "Simple Domain", 30, 20000, [this] {
            shieldUntil = now() + 8000;
            notify("~b~Simple Domain~s~: protected for 8 s.");
        });

        Weapon& heir = add("Inumaki Heir", MOD, BARE);
        M(heir, "Kneel", 20, 3000, [this] {
            say("Kneel.");
            for (int e : nearby(pos(me()), 20.0f, true, false))
                if (IS_ENTITY_A_PED(e) && !IS_PED_IN_ANY_VEHICLE(e, FALSE)) SET_PED_TO_RAGDOLL(e, 7000, 7000, 0, FALSE, FALSE, FALSE);
        });
        M(heir, "Scatter", 25, 2500, [this] { say("Scatter."); pushFrom(pos(me()), 20.0f, 25, 5); shake(0.5f); });
        M(heir, "Fly", 25, 3000, [this] {
            say("Fly.");
            for (int e : inCone(25, 40, true)) fling(e, Vec3{ 0, 0, 20 }, 5000);
        });
        M(heir, "Burn", 35, 5000, [this] {
            say("Burn.");
            for (int e : inCone(20, 35, true)) { START_ENTITY_FIRE(e); hurt(e, 20); }
        });
        M(heir, "Be Still", 40, 8000, [this] {
            say("Be still.");
            for (int e : nearby(pos(me()), 25.0f)) hold(e, 6000, FREEZE, pos(e));
        });

        Weapon& oldYuji = add("Yuji Itadori (2086)", MOD, BARE);
        M(oldYuji, "Shrine: Dismantle", 15, 700, dismantle);
        M(oldYuji, "Shrine: Cleave", 25, 2000, [cleave] { cleave(250); });
        M(oldYuji, "Black Flash", 25, 2500, [this] { dash(20, 200, [this] { blackFlash(220, 24); }); });
        M(oldYuji, "Blood: Supernova", 35, 4000, [this] {
            Vec3 c = pos(me()) + Vec3{ 0, 0, 0.5f };
            ring(c, 1.0f, 16, [this, c](Vec3 p) {
                bullet(p, p + flat(p - c) * 25.0f, "WEAPON_RAYPISTOL", 50, true);
                fx("core", "blood_stab", p, 1.0f);
            }, 15);
        });
        M(oldYuji, "Domain Expansion", 100, 60000, [this] {
            domain("Domain Expansion", pos(me()), 22.0f, 10000, 800, tint("glasses_red"), 200, 60, 60,
                   [this](int e) {
                       hurt(e, 30);
                       if (IS_ENTITY_A_PED(e) && !IS_PED_IN_ANY_VEHICLE(e, FALSE)) SET_PED_TO_RAGDOLL(e, 900, 900, 0, FALSE, FALSE, FALSE);
                   });
        });
    }

public:
    const char* id() const override { return "CursedTechniques"; }
    const char* title() const override { return "Jujutsu: Cursed Techniques"; }
    const char* description() const override { return "24 sorcerers and curses from JJK 0, Jujutsu Kaisen and Modulo, 5 moves each."; }

    void load() override
    {
        tag = "Cursed Techniques";
        energyName = "cursed energy";
        moveWord = "technique";
        accentR = 190; accentG = 120; accentB = 255;
        barR = 150; barG = 70; barB = 255;
        const char* S = "CursedTechniques";
        bindFloat(S, "CursedEnergyMax", &energyMax, 100.0f);
        bindFloat(S, "CursedEnergyRegenPerSecond", &energyRegen, 8.0f);
        bindBool(S, "InfiniteCursedEnergy", &infiniteEnergy, false);
        bindFloat(S, "DamageMultiplier", &damageScale, 1.0f);
        bindBool(S, "ProtectMeFromMyTechniques", &protectMe, true);
        bindBool(S, "PoliceIgnoreSorcery", &noWanted, true);
        bindBool(S, "MouseWheelSwitchesCharacters", &wheelSwitch, true);
        bindBool(S, "ShowHud", &showHud, true);
        bindBool(S, "DomainScreenTint", &domainTint, true);

        held = {
            { "Blade", "prop_cs_katana_01", { 0, 0, 0, 0, 0, 0 }, false },
            { "Staff", "w_me_poolcue,prop_pool_cue,prop_tool_broom", { 0, 0, 0, 0, 0, 0 }, false },
            { "Hammer", "w_me_hammer,prop_tool_hammer", { 0, 0, 0, 0, 0, 0 }, false },
            { "Talisman", "prop_cs_rolled_paper,tr_prop_tr_note_rolled_01a,p_blueprints_01_s", { 0, 0, 0, 0, 0, 0 }, false },
        };
        bindHeld(S);
        bindString(S, "DogModels", &dogModels, "a_c_husky,a_c_shepherd,a_c_rottweiler");
        bindString(S, "RikaModels", &rikaModels, "u_m_y_juggernaut_01,u_m_y_zombie_01");
        bindString(S, "MahoragaModels", &mahoragaModels, "u_m_y_babyd,u_m_y_juggernaut_01");
        bindString(S, "CurseModels", &curseModels, "u_m_y_zombie_01,a_m_y_methhead_01");
        bindString(S, "RockModels", &rockModels, "prop_test_boulder_01,h4_prop_rock_med_01,prop_rock_4_c");
        bindString(S, "NailModels", &nailModels, "prop_tool_screwdvr01,prop_w_me_knife_01,w_me_knife_01");

        energy = energyMax;
        buildArsenal();
        registerWheel([](const Weapon& w) { return w.group; }, 1, false);  // after Ninja Arts; too many to borrow handguns
    }

    void buildMenu(Menu& m) override
    {
        m.action("Put it away", [this] { unequip("Cursed technique put away."); }, "Back to your normal weapons.");

        auto group = [&](const char* title, const char* help, const char* g) {
            Menu& sub = m.submenu(title, help);
            for (int i = 0; i < (int)weapons.size(); ++i)
            {
                if (weapons[(size_t)i].group != g) continue;
                sub.action(weapons[(size_t)i].name, [this, i] { equip(i); }, moveList(weapons[(size_t)i]));
            }
        };
        group("Jujutsu Kaisen 0", "Yuta, Rika, Maki, Toge, Panda, Geto, Gojo, Miguel.", "Jujutsu Kaisen 0");
        group("Jujutsu Kaisen", "Yuji, Megumi, Nobara, Sukuna, Todo, Mahito, Jogo, Nanami.", "Jujutsu Kaisen");
        group("Jujutsu Kaisen Modulo", "Yuka, Tsurugi, Maru, Dabura, Cross, Usami, the Inumaki heir, Yuji (2086).", "Jujutsu Kaisen Modulo");

        m.action("How to use", [] {
            notify("Open the ~y~weapon wheel~s~, highlight ~y~Fists~s~, scroll (left/right jumps series). ~y~Attack~s~ = use, ~y~Reload~s~ = next move.");
        }, "Behind Fists in the weapon wheel. Attack uses the move, Reload cycles moves, mouse wheel swaps character.");

        Menu& c = m.submenu("Cursed energy and safety");
        safetyMenu(c, "cursed energy", "Fire, explosion and steam proof while a technique is out.",
                   "Clears your wanted level while a technique is out (not during missions).");
        c.toggle("Domain screen tint", &domainTint, {}, "Tints the screen while a domain expansion is up.");

        Menu& props = m.submenu("Props and summons", "Hand props, and the in-game models used as stand-ins.");
        heldMenu(props);
        props.text("Divine Dog models", &dogModels, 120, {}, "Megumi's and Yuka's dogs.");
        props.text("Rika models", &rikaModels, 120, {}, "Yuta's Rika. Use your own add-on ped name here.");
        props.text("Mahoraga models", &mahoragaModels, 120, {}, "Yuka's Mahoraga. Use your own add-on ped name here.");
        props.text("Cursed spirit models", &curseModels, 120, {}, "Geto's spirits and Mahito's transfigured humans.");
        props.text("Rock models", &rockModels, 120, {}, "Meteors, walls, serpents, debris.");
        props.text("Nail models", &nailModels, 120, {}, "Nobara's nails.");
    }
};

REGISTER_MODULE(CursedTechniques)
