// Online: Heists - free-to-play heists and contract jobs, online style: hit the target, deal with
// the guards and the cops, and get paid when the take reaches the drop-off (a hideout, or one of
// your own properties: "return to base"). No setup costs.
#include "../common/module.h"
#include "../common/jobs.h"

class Heists : public Module
{
    struct Heist
    {
        const char* name;
        const char* blurb;
        jobs::Kind kind;
        std::vector<jobs::Place> targets;
        std::vector<std::string> models;
        int guards;
        const char* guardModel;
        const char* guardWeapon;
        int wanted, crackSeconds, payout;
        bool scaleByDamage;
    };

    float payoutMult = 1.0f;
    int crewCut = 0, completed = 0;
    int earned = 0;

    std::vector<Heist> heists = {
        { "The Fleeca Job", "Crack a Fleeca bank vault, lose the cops, bring the cash home.", jobs::Kind::CrackVault,
          { { "the Legion Square Fleeca", { 147.0f, -1045.0f, 29.4f } }, { "the Burton Fleeca", { -351.0f, -50.0f, 49.0f } },
            { "the Great Ocean Fleeca", { -2957.0f, 481.0f, 15.7f } }, { "the Route 68 Fleeca", { 1175.0f, 2706.0f, 38.1f } },
            { "the Hawick Fleeca", { 314.0f, -279.0f, 54.2f } }, { "the Del Perro Fleeca", { -1213.0f, -331.0f, 37.8f } } },
          {}, 2, "s_m_m_security_01", "WEAPON_PISTOL", 3, 20, 145000, false },
        { "The Jewel Store Score", "Clean out Vangelico's in Rockford Hills.", jobs::Kind::CrackVault,
          { { "Vangelico Jewelers", { -630.0f, -237.0f, 38.1f } } },
          {}, 0, "s_m_m_security_01", "WEAPON_PISTOL", 3, 15, 300000, false },
        { "The Paleto Score", "Hit the Blaine County Savings bank in Paleto Bay.", jobs::Kind::CrackVault,
          { { "the Paleto Bay bank", { -104.0f, 6477.0f, 31.6f } } },
          {}, 4, "s_m_m_security_01", "WEAPON_PUMPSHOTGUN", 4, 30, 500000, false },
        { "The Pacific Standard Job", "The big one: the Pacific Standard vault downtown.", jobs::Kind::CrackVault,
          { { "the Pacific Standard bank", { 243.0f, 225.0f, 106.3f } } },
          {}, 6, "s_m_m_security_01", "WEAPON_SMG", 4, 45, 1250000, false },
        { "Armored Truck Hit", "Take an armored truck with the cash still inside.", jobs::Kind::StealVehicle,
          { { "the armored truck in Pillbox Hill", { 30.0f, -700.0f, 31.6f } }, { "the armored truck in Mission Row", { 400.0f, -1000.0f, 29.4f } },
            { "the armored truck in Rockford Hills", { -700.0f, -240.0f, 36.6f } }, { "the armored truck in Mirror Park", { 1150.0f, -650.0f, 57.0f } } },
          { "stockade" }, 2, "s_m_m_armoured_01", "WEAPON_PISTOL", 2, 0, 220000, true },
        { "Supercar Contract", "A client wants a very specific supercar. Don't scratch it.", jobs::Kind::StealVehicle,
          { { "the car in Vinewood", { 300.0f, 180.0f, 104.0f } }, { "the car in Del Perro", { -1450.0f, -550.0f, 34.7f } },
            { "the car in Vespucci", { -1100.0f, -1200.0f, 2.2f } }, { "the car in Little Seoul", { -700.0f, -900.0f, 19.0f } } },
          { "zentorno", "t20", "osiris", "entityxf", "turismor", "reaper", "tempesta", "xa21", "adder" },
          3, "g_m_y_ballaeast_01", "WEAPON_PISTOL", 1, 0, 110000, true },
        { "Cargo Raid", "Merc crate at the docks. Grab it and go.", jobs::Kind::GrabPackage,
          { { "the docks", { 1000.0f, -3100.0f, 5.9f } }, { "LSIA", { -1037.0f, -2737.0f, 20.2f } } },
          {}, 6, "s_m_y_blackops_01", "WEAPON_CARBINERIFLE", 2, 0, 180000, false },
        { "Humane Labs Raid", "Steal a sample case from the labs. Heavily guarded.", jobs::Kind::GrabPackage,
          { { "Humane Labs", { 3620.0f, 3740.0f, 28.7f } } },
          {}, 8, "s_m_m_marine_01", "WEAPON_CARBINERIFLE", 4, 0, 650000, false },
    };

    void begin(const Heist& h)
    {
        jobs::Spec s;
        s.name = h.name;
        s.kind = h.kind;
        s.target = h.targets[(size_t)std::rand() % h.targets.size()];
        s.drop = jobs::pickDrop(s.target.pos);
        s.models = h.models;
        s.guards = h.guards;
        s.guardModel = h.guardModel;
        s.guardWeapon = h.guardWeapon;
        s.wanted = h.wanted;
        s.crackSeconds = h.crackSeconds;
        s.payout = (int)(h.payout * payoutMult);
        s.scaleByDamage = h.scaleByDamage;
        std::string name = h.name;
        s.onSuccess = [this, name](int amount) {
            int cut = amount * crewCut / 100;
            int mine = amount - cut;
            money::add(mine);
            ++completed;
            earned += mine;
            WritePrivateProfileStringA(id(), "Completed", std::to_string(completed).c_str(), g_mod.ini.c_str());
            WritePrivateProfileStringA(id(), "TotalEarned", std::to_string(earned).c_str(), g_mod.ini.c_str());
            notify("~g~" + name + " complete!~s~ " + money::owner() + "'s take: ~g~" + dollars(mine) +
                   (cut ? "~s~ (crew got " + dollars(cut) + ")" : std::string("~s~")));
        };
        jobs::runner().start(s);
    }

public:
    const char* id() const override { return "Heists"; }
    const char* title() const override { return "Online: Heists"; }
    const char* description() const override { return "Free-to-play heists and jobs; paid when you reach the drop-off."; }

    void load() override
    {
        bindFloat(id(), "PayoutMultiplier", &payoutMult, 1.0f);
        bindInt(id(), "CrewCutPercent", &crewCut, 0);
        bindInt(id(), "Completed", &completed, 0);
        bindInt(id(), "TotalEarned", &earned, 0);
        crewCut = std::max(0, std::min(90, crewCut));
    }

    void buildMenu(Menu& m) override
    {
        Menu& list = m.submenu("Start a heist", "Pick one. A route shows you the way; the cash comes at the drop-off.");
        for (const Heist& h : heists)
            list.action(std::string(h.name) + "  " + dollars(h.payout), [this, &h] { begin(h); }, h.blurb);
        m.action("Call off the current job", [] { jobs::runner().cancel(); });
        m.action("Stats", [this] {
            notify("Heists done: ~y~" + std::to_string(completed) + "~s~. Earned: ~g~" + dollars(earned) + "~s~.");
        });
        m.number("Payout multiplier", &payoutMult, 0.1f, 10.0f, 0.1f);
        m.number("Crew cut %", &crewCut, 0, 90, 5, {}, "Online-style: your crew takes this share of every heist.");
    }

    void tick() override { jobs::runner().tick(); }
};

REGISTER_MODULE(Heists)
