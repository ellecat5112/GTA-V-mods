// Trevor: 8-Bit Voice - Trevor's voice lines are cut off and replaced with random 8-bit sounds.
#include "../common/module.h"

class TrevorMarioVoice : public Module
{
    bool on = true, replaceSpeech = true, onJump = true, onHurt = true, onShoot = false;
    int cooldownMs = 400;
    std::string toggleKeyName;
    int toggleKey = 0;
    SoundBank sounds;
    int nextSoundTime = 0, lastHealth = -1;
    bool wasJumping = false;

    void play(int cooldown)
    {
        int now = GET_GAME_TIMER();
        if (now < nextSoundTime || IS_PAUSE_MENU_ACTIVE()) return;
        nextSoundTime = now + cooldown;
        sounds.playRandom();
    }

    void reloadSounds()
    {
        sounds.clips.clear();
        sounds.load(dataDir() + "\\Sounds");
    }

public:
    const char* id() const override { return "Trevor"; }
    const char* title() const override { return "Trevor: 8-Bit Voice"; }
    const char* description() const override { return "Trevor's voice lines become random 8-bit sound effects."; }

    void load() override
    {
        bindBool("Trevor", "Enabled", &on, true);
        bindBool("Trevor", "ReplaceVoiceLines", &replaceSpeech, true);
        bindBool("Trevor", "SoundOnJump", &onJump, true);
        bindBool("Trevor", "SoundOnHurt", &onHurt, true);
        bindBool("Trevor", "SoundOnShoot", &onShoot, false);
        bindInt("Trevor", "CooldownMs", &cooldownMs, 400);
        bindString("Trevor", "ToggleKey", &toggleKeyName, "");
        toggleKey = parseKey(toggleKeyName);
        reloadSounds();
    }

    void buildMenu(Menu& m) override
    {
        m.toggle("Enabled", &on);
        m.toggle("Replace voice lines", &replaceSpeech, {}, "Cut off Trevor's real lines and play a sound instead.");
        m.toggle("Sound on jump", &onJump);
        m.toggle("Sound when hurt", &onHurt);
        m.toggle("Sound when shooting", &onShoot, {}, "Very noisy with automatic weapons.");
        m.number("Cooldown (ms)", &cooldownMs, 0, 3000, 50, {}, "Minimum time between sounds.");
        m.action("Play a test sound", [this] { sounds.playRandom(); });
        m.action("Reload sounds folder", [this] {
            reloadSounds();
            notify("Loaded " + std::to_string(sounds.clips.size()) + " sounds from SillyTrainer\\Trevor\\Sounds");
        }, "Picks up .wav files you added without restarting the game.");
    }

    void tick() override
    {
        if (keyJustPressed(toggleKey)) { on = !on; notify(std::string("Trevor's 8-bit voice ") + onOff(on)); }

        int me = PLAYER_PED_ID();
        if (!on || sounds.empty() || !exists(me) || !isPlayerModel(me, "player_two"))
        {
            lastHealth = -1;
            wasJumping = false;
            return;
        }

        if (replaceSpeech && IS_ANY_SPEECH_PLAYING(me))
        {
            STOP_CURRENT_PLAYING_SPEECH(me);
            STOP_CURRENT_PLAYING_AMBIENT_SPEECH(me);
            play(150);
        }

        bool jumping = IS_PED_JUMPING(me);
        if (onJump && jumping && !wasJumping) play(cooldownMs);
        wasJumping = jumping;

        if (onShoot && IS_PED_SHOOTING(me)) play(cooldownMs);

        int hp = GET_ENTITY_HEALTH(me);
        if (onHurt && lastHealth >= 0 && hp < lastHealth) play(cooldownMs);
        lastHealth = hp;
    }
};

REGISTER_MODULE(TrevorMarioVoice)
