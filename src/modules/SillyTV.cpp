// Silly TV - your own TV channels from folders of video files (mp4, m4v, mov, wmv, avi...).
//
//   <GTA V>\SillyTrainer\TV\<Channel name>\*.mp4   -> one channel per folder
//
// Watch from F7 > Silly TV, full screen or as a picture-in-picture corner while you play. The
// picture is a window over the game, so the game must run in Borderless or Windowed mode.
// Experimental: take over the safehouse TVs when you sit down to watch.
#include "../common/module.h"
#include "../common/media.h"

class SillyTV : public Module
{
    // Game controls used while watching full screen (A/D, Backspace/Esc).
    static const int CTRL_LEFT = 34, CTRL_RIGHT = 35, CTRL_CANCEL = 202, CTRL_PAUSE = 199, CTRL_PAUSE_ALT = 200;

    bool on = true, shuffle = true, tuneIn = true, takeOver = false;
    int volume = 80, screen = media::FULL;

    std::vector<media::Channel> channels;
    Menu* channelMenu = nullptr;
    int watching = -1;
    bool loaded = false, paused = false, tookOver = false, snoozed = false;
    unsigned serial = 0;
    int failures = 0;
    DWORD captionUntil = 0;
    std::string captionTrack;

    void rescan()
    {
        turnOff();
        channels = media::scanChannels(dataDir(), { L".mp4", L".m4v", L".mov", L".wmv", L".avi", L".mkv", L".webm" },
                                       "My Videos", shuffle);
        if (!channelMenu) return;
        channelMenu->items.clear();
        channelMenu->children.clear();
        channelMenu->selected = channelMenu->scroll = 0;
        for (int i = 0; i < (int)channels.size(); ++i)
            channelMenu->action(channels[(size_t)i].name, [this, i] { watch(i); },
                                std::to_string(channels[(size_t)i].files.size()) + " videos");
        if (channels.empty())
            channelMenu->action("(no channels yet)", [this] { tellFolder(); },
                                "Make a folder per channel in SillyTrainer\\TV and put mp4 files in it.");
    }

    void tellFolder() { notify("TV channels go in ~y~SillyTrainer\\TV\\<channel name>\\~s~ next to the .asi."); }

    void saveSpot()
    {
        if (watching < 0 || !loaded) return;
        media::Status st = media::status(media::TV);
        if (st.serial == serial && st.pos > 0) channels[(size_t)watching].resumeSec = st.pos;
    }

    void turnOff()
    {
        saveSpot();
        media::stop(media::TV);
        media::showTv(false);
        if (tookOver) SET_TV_VOLUME(0.0f);
        watching = -1;
        loaded = paused = tookOver = false;
    }

    void watch(int index)
    {
        if (index < 0 || index >= (int)channels.size()) return;
        saveSpot();  // the next video replaces this one without closing the window
        watching = index;
        loaded = paused = false;
        failures = 0;
        media::setLayout(screen);
    }

    void zap(int step)
    {
        int n = (int)channels.size();
        if (n == 0) return;
        watch(((watching < 0 ? 0 : watching + step) % n + n) % n);
    }

    void startVideo(bool fresh)
    {
        media::Channel& c = channels[(size_t)watching];
        double frac = 0;
        if (!c.started)
        {
            c.started = true;
            if (tuneIn && shuffle)
            {
                c.track = std::rand() % (int)c.files.size();
                frac = 0.05 + 0.5 * (double)std::rand() / RAND_MAX;  // switch on mid-show
            }
        }
        serial = media::play(media::TV, c.files[(size_t)c.track], fresh ? 0 : c.resumeSec, frac, volume / 100.0f);
        loaded = true;
        paused = false;
        captionTrack = media::prettyName(c.files[(size_t)c.track]);
        captionUntil = GetTickCount() + 5000;
    }

    void nextVideo()
    {
        media::Channel& c = channels[(size_t)watching];
        c.track = (c.track + 1) % (int)c.files.size();
        c.resumeSec = 0;
        startVideo(true);
    }

    // Experimental: GTA's own TV is on and the player is sat watching it.
    bool gameTvWatched()
    {
        int p = PLAYER_PED_ID();
        return GET_TV_CHANNEL() != -1 && !IS_PLAYER_CONTROL_ON(PLAYER_ID()) && !IS_PED_IN_ANY_VEHICLE(p, FALSE) &&
               !IS_CUTSCENE_PLAYING();
    }

public:
    const char* id() const override { return "TV"; }
    const char* title() const override { return "Silly TV: Custom Channels"; }
    const char* description() const override { return "Your own TV channels from folders of mp4 files."; }

    void load() override
    {
        bindBool("TV", "Enabled", &on, true);
        bindInt("TV", "Volume", &volume, 80);
        bindInt("TV", "Screen", &screen, media::FULL);
        bindBool("TV", "Shuffle", &shuffle, true);
        bindBool("TV", "SwitchOnMidShow", &tuneIn, true);
        bindBool("TV", "TakeOverSafehouseTV", &takeOver, false);
        if (screen != media::FULL && screen != media::CORNER) screen = media::FULL;
        media::makeExampleFolder(dataDir(), "My Channel",
            "Put video files (mp4, m4v, mov, wmv...) in this folder and it becomes a TV channel.\n"
            "Make one folder per channel; the folder name is the channel name.\n"
            "Watch from the F7 menu > Silly TV. Use F7 > Silly TV > Rescan after adding files.\n"
            "The game must be in Borderless or Windowed mode for the picture to show.\n");
    }

    void buildMenu(Menu& m) override
    {
        m.toggle("Enabled", &on, [this] { if (!on) turnOff(); });
        channelMenu = &m.submenu("Channels", "Pick a channel to watch.");
        rescan();
        m.action("Next channel", [this] { zap(1); });
        m.action("Previous channel", [this] { zap(-1); });
        m.action("Next video", [this] { if (watching >= 0) nextVideo(); });
        m.action("Turn the TV off", [this] { turnOff(); });
        m.list("Screen", &screen, { "Full screen", "Corner (keep playing)" }, [this] { media::setLayout(screen); },
               "Full screen: A/D change channel, Backspace/Esc turns it off. Corner: play while you watch.");
        m.number("Volume", &volume, 0, 100, 5, [this] { media::setVolume(media::TV, volume / 100.0f); });
        m.toggle("Shuffle", &shuffle, [this] { rescan(); });
        m.toggle("Switch on mid-show", &tuneIn, {}, "Channels start partway through a random video, like real TV.");
        m.toggle("Take over safehouse TVs", &takeOver, {},
                 "Experimental: when you sit and watch a TV at home, your channels play instead.");
        m.action("Rescan the TV folder", [this] { rescan(); notify("Silly TV: " + std::to_string(channels.size()) + " channels."); },
                 "After adding or removing files.");
        m.action("Where do my files go?", [this] { tellFolder(); });
    }

    void tick() override
    {
        if (!on) return;

        if (takeOver && !channels.empty())
        {
            bool tv = gameTvWatched();
            if (!tv) snoozed = false;
            if (tv && watching < 0 && !snoozed)
            {
                screen = media::FULL;
                watch(0);
                tookOver = true;
                SET_TV_VOLUME(-36.0f);
            }
            else if (!tv && tookOver) turnOff();
        }
        if (watching < 0) return;

        bool canSee = g_menusOpen == 0 && !IS_PAUSE_MENU_ACTIVE() && gameHasFocus();
        media::showTv(canSee);
        if (!loaded) { startVideo(false); return; }
        bool hold = IS_PAUSE_MENU_ACTIVE() || IS_CUTSCENE_PLAYING();
        if (hold && !paused) { media::pause(media::TV); paused = true; }
        else if (!hold && paused) { media::resume(media::TV); paused = false; }

        media::Status st = media::status(media::TV);
        if (st.serial == serial)
        {
            if (st.state == media::State::Playing) { channels[(size_t)watching].resumeSec = st.pos; failures = 0; }
            else if (st.state == media::State::Ended) nextVideo();
            else if (st.state == media::State::Failed)
            {
                if (++failures >= (int)channels[(size_t)watching].files.size())
                {
                    notify("Silly TV: none of the videos in ~y~" + channels[(size_t)watching].name + "~s~ would play.");
                    turnOff();
                    return;
                }
                nextVideo();
            }
        }

        if (screen == media::FULL && canSee)
        {
            // The picture leaves a strip at the bottom; the game draws the hint bar there.
            for (int c : { 30, 31, 32, 33, 34, 35, 21, 22, 24, 25, 37, 44, 140, 141, 142, 143, CTRL_CANCEL, CTRL_PAUSE, CTRL_PAUSE_ALT })
                DISABLE_CONTROL_ACTION(0, c, TRUE);
            DRAW_RECT(0.5f, 0.965f, 1.0f, 0.07f, 0, 0, 0, 255, FALSE);
            media::caption("~b~" + channels[(size_t)watching].name + "~s~  " + captionTrack,
                           "A / D: channel     Backspace / Esc: TV off     F7: menu", 0.935f);
            if (IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_LEFT)) zap(-1);
            else if (IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_RIGHT)) zap(1);
            else if (IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_CANCEL) || IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_PAUSE) ||
                     IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_PAUSE_ALT))
            {
                if (tookOver) snoozed = true;  // don't jump straight back in while the game's TV is still on
                turnOff();
            }
        }
        else if (canSee && (int)(GetTickCount() - captionUntil) < 0)
            media::caption("~b~" + channels[(size_t)watching].name, captionTrack);
    }
};

REGISTER_MODULE(SillyTV)
