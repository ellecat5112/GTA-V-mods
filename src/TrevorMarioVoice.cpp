// TrevorMarioVoice.asi - Trevor's voice lines are cut off and replaced with random 8-bit sounds.
#include "common/util.h"

static bool on, replaceSpeech, onJump, onHurt, onShoot;
static int toggleKey, cooldownMs;
static SoundBank sounds;
static int nextSoundTime, lastHealth = -1;
static bool wasJumping;

static void play(int cooldown)
{
    int now = GET_GAME_TIMER();
    if (now < nextSoundTime || IS_PAUSE_MENU_ACTIVE()) return;
    nextSoundTime = now + cooldown;
    sounds.playRandom();
}

static void tick()
{
    if (keyJustPressed(toggleKey))
    {
        on = !on;
        notify(std::string("Trevor's 8-bit voice ") + onOff(on));
    }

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

static void ScriptMain()
{
    std::srand(GetTickCount());
    on            = iniBool("Settings", "Enabled", true);
    toggleKey     = iniKey("Settings", "ToggleKey", "F7");
    replaceSpeech = iniBool("Settings", "ReplaceVoiceLines", true);
    onJump        = iniBool("Settings", "SoundOnJump", true);
    onHurt        = iniBool("Settings", "SoundOnHurt", true);
    onShoot       = iniBool("Settings", "SoundOnShoot", false);
    cooldownMs    = iniInt("Settings", "CooldownMs", 400);
    sounds.load(g_mod.dir + "\\TrevorMarioVoice\\Sounds");

    bool warned = false;
    for (;;)
    {
        if (!warned && sounds.empty())
        {
            notify("TrevorMarioVoice: no .wav files in TrevorMarioVoice\\Sounds");
            warned = true;
        }
        tick();
        shv::scriptWait(0);
    }
}

SHV_MOD("TrevorMarioVoice", ScriptMain)
