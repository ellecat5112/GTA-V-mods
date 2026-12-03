// TrevorMarioVoice - Trevor's voice lines get cut off and replaced with random 8-bit sounds.
// Needs ScriptHookVDotNet 3. Sounds: every .wav in scripts\TrevorMarioVoice\Sounds\.
// C# 5 syntax on purpose so every ScriptHookVDotNet compiler can build it.

using System;
using System.Collections.Generic;
using System.IO;
using System.Media;
using System.Windows.Forms;
using GTA;
using GTA.Native;

public class TrevorMarioVoice : Script
{
    readonly Random rng = new Random();
    readonly List<SoundPlayer> sounds = new List<SoundPlayer>();
    SoundPlayer current;
    bool on = true;
    Keys toggleKey;
    bool replaceSpeech, onJump, onShoot, onHurt;
    int cooldownMs, nextSoundTime, lastHealth = -1;
    bool wasJumping;

    public TrevorMarioVoice()
    {
        ScriptSettings ini = ScriptSettings.Load(Path.Combine(BaseDirectory, "TrevorMarioVoice.ini"));
        on            = ini.GetValue("Settings", "Enabled", true);
        toggleKey     = ini.GetValue("Settings", "ToggleKey", Keys.F7);
        replaceSpeech = ini.GetValue("Settings", "ReplaceVoiceLines", true);
        onJump        = ini.GetValue("Settings", "SoundOnJump", true);
        onHurt        = ini.GetValue("Settings", "SoundOnHurt", true);
        onShoot       = ini.GetValue("Settings", "SoundOnShoot", false);
        cooldownMs    = ini.GetValue("Settings", "CooldownMs", 400);

        string dir = Path.Combine(BaseDirectory, Path.Combine("TrevorMarioVoice", "Sounds"));
        if (Directory.Exists(dir))
        {
            foreach (string file in Directory.GetFiles(dir, "*.wav"))
            {
                try { SoundPlayer sp = new SoundPlayer(file); sp.Load(); sounds.Add(sp); }
                catch (Exception) { }
            }
        }
        if (sounds.Count == 0)
            GTA.UI.Notification.Show("TrevorMarioVoice: no .wav files found in scripts\\TrevorMarioVoice\\Sounds");

        Tick += OnTick;
        KeyDown += OnKeyDown;
        Aborted += delegate { if (current != null) current.Stop(); };
    }

    void OnKeyDown(object sender, KeyEventArgs e)
    {
        if (e.KeyCode != toggleKey) return;
        on = !on;
        GTA.UI.Notification.Show("Trevor's 8-bit voice " + (on ? "~g~ON" : "~r~OFF"));
    }

    void OnTick(object sender, EventArgs e)
    {
        Ped me = Game.Player.Character;
        if (!on || sounds.Count == 0 || me == null || !me.Exists()
            || me.Model.Hash != new Model(PedHash.Trevor).Hash)
        {
            lastHealth = -1;
            wasJumping = false;
            return;
        }

        if (replaceSpeech && Function.Call<bool>(Hash.IS_ANY_SPEECH_PLAYING, me))
        {
            Function.Call(Hash.STOP_CURRENT_PLAYING_SPEECH, me);
            Function.Call(Hash.STOP_CURRENT_PLAYING_AMBIENT_SPEECH, me);
            Play(150);
        }

        bool jumping = me.IsJumping;
        if (onJump && jumping && !wasJumping) Play(cooldownMs);
        wasJumping = jumping;

        if (onShoot && me.IsShooting) Play(cooldownMs);

        int hp = me.Health;
        if (onHurt && lastHealth >= 0 && hp < lastHealth) Play(cooldownMs);
        lastHealth = hp;
    }

    void Play(int cooldown)
    {
        if (Game.GameTime < nextSoundTime || Game.IsPaused) return;
        nextSoundTime = Game.GameTime + cooldown;
        if (current != null) current.Stop();
        current = sounds[rng.Next(sounds.Count)];
        current.Play();
    }
}
