// Silly Radio - your own radio stations from folders of mp3 (or mp4, m4a, wma, wav...) files.
//
//   <GTA V>\SillyTrainer\Radio\<Station name>\*.mp3   -> one station per folder
//
// In a car the stations slot into the normal station switching: keep pressing "next radio
// station" past the last game station (or "previous" past the first) to reach them. They can
// also be picked from F7 > Silly Radio. Picking a game station in the radio wheel switches back.
#include "../common/module.h"
#include "../common/media.h"

class SillyRadio : public Module
{
    static const int CTRL_NEXT_RADIO = 81, CTRL_PREV_RADIO = 82;

    bool on = true, shuffle = true, tuneIn = true, mixIn = true, onFoot = false, showNames = true;
    int volume = 70;

    std::vector<media::Channel> stations;
    Menu* stationMenu = nullptr;
    int selected = -1;         // station being listened to, -1 = game radio
    bool loaded = false;       // the selected station's current track is in the media slot
    bool paused = false;
    unsigned serial = 0;
    int failures = 0;
    int lastVeh = 0, lastGameIndex = 255;
    DWORD forceOffUntil = 0, captionUntil = 0;
    std::string captionTrack;

    std::string root() const { return dataDir(); }

    void rescan()
    {
        stopStation();
        stations = media::scanChannels(root(), { L".mp3", L".mp4", L".m4a", L".aac", L".wma", L".wav", L".flac", L".ogg" },
                                       "My Music", shuffle);
        if (!stationMenu) return;
        stationMenu->items.clear();
        stationMenu->children.clear();
        stationMenu->selected = stationMenu->scroll = 0;
        for (int i = 0; i < (int)stations.size(); ++i)
            stationMenu->action(stations[(size_t)i].name, [this, i] { select(i); },
                                std::to_string(stations[(size_t)i].files.size()) + " songs");
        if (stations.empty())
            stationMenu->action("(no stations yet)", [this] { tellFolder(); },
                                "Make a folder per station in SillyTrainer\\Radio and put mp3 files in it.");
    }

    void tellFolder() { notify("Radio stations go in ~y~SillyTrainer\\Radio\\<station name>\\~s~ next to the .asi."); }

    void stopStation()
    {
        if (selected >= 0 && loaded)
        {
            media::Status st = media::status(media::RADIO);
            if (st.serial == serial && st.pos > 0) stations[(size_t)selected].resumeSec = st.pos;
        }
        media::stop(media::RADIO);
        loaded = paused = false;
    }

    // -1 = back to the game's radio.
    void select(int index)
    {
        stopStation();
        selected = index;
        failures = 0;
        if (selected < 0) return;
        forceOffUntil = GetTickCount() + 800;
        captionUntil = 0;
    }

    void startTrack(bool fresh)
    {
        media::Channel& c = stations[(size_t)selected];
        double frac = 0;
        if (!c.started)
        {
            c.started = true;
            if (tuneIn && shuffle)
            {
                c.track = std::rand() % (int)c.files.size();
                frac = 0.05 + 0.5 * (double)std::rand() / RAND_MAX;  // tune in mid-song, like real radio
            }
        }
        double resume = fresh ? 0 : c.resumeSec;
        serial = media::play(media::RADIO, c.files[(size_t)c.track], resume, frac, volume / 100.0f);
        loaded = true;
        paused = false;
        captionTrack = media::prettyName(c.files[(size_t)c.track]);
        captionUntil = GetTickCount() + 5000;
    }

    void nextTrack()
    {
        media::Channel& c = stations[(size_t)selected];
        c.track = (c.track + 1) % (int)c.files.size();
        c.resumeSec = 0;
        startTrack(true);
    }

    bool audible(int veh)
    {
        if (selected < 0 || IS_PAUSE_MENU_ACTIVE() || IS_CUTSCENE_PLAYING()) return false;
        if (media::busy(media::TV)) return false;  // the TV has the floor
        return veh != 0 || onFoot;
    }

    // Car radio integration: our stations come after the last game station.
    void carRadio(int veh)
    {
        int idx = GET_PLAYER_RADIO_STATION_INDEX();
        int count = GET_NUM_UNLOCKED_RADIO_STATIONS();
        bool next = IS_CONTROL_JUST_PRESSED(0, CTRL_NEXT_RADIO) || IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_NEXT_RADIO);
        bool prev = IS_CONTROL_JUST_PRESSED(0, CTRL_PREV_RADIO) || IS_DISABLED_CONTROL_JUST_PRESSED(0, CTRL_PREV_RADIO);
        int n = (int)stations.size();
        DWORD t = GetTickCount();

        if (selected >= 0)
        {
            if (next) select(selected + 1 < n ? selected + 1 : -1);
            else if (prev) select(selected - 1);
            else if ((int)(t - forceOffUntil) >= 0 && idx != 255) select(-1);  // picked a game station in the wheel
            if (selected >= 0 && idx != 255 && (int)(t - forceOffUntil) < 0) SET_VEH_RADIO_STATION(veh, "OFF");
            lastGameIndex = 255;
            return;
        }
        if (mixIn && n > 0 && count > 0)
        {
            if (next && lastGameIndex == count - 1) select(0);
            else if (prev && lastGameIndex == 0) select(n - 1);
            if (selected >= 0) { SET_VEH_RADIO_STATION(veh, "OFF"); return; }
        }
        lastGameIndex = idx;
    }

public:
    const char* id() const override { return "Radio"; }
    const char* title() const override { return "Silly Radio: Custom Stations"; }
    const char* description() const override { return "Your own radio stations from folders of mp3 files."; }

    void load() override
    {
        bindBool("Radio", "Enabled", &on, true);
        bindInt("Radio", "Volume", &volume, 70);
        bindBool("Radio", "Shuffle", &shuffle, true);
        bindBool("Radio", "TuneInMidSong", &tuneIn, true);
        bindBool("Radio", "AddToCarRadio", &mixIn, true);
        bindBool("Radio", "KeepPlayingOnFoot", &onFoot, false);
        bindBool("Radio", "ShowSongNames", &showNames, true);
        media::makeExampleFolder(root(), "My Station",
            "Put mp3 files (or m4a, wma, wav, mp4...) in this folder and it becomes a radio station.\n"
            "Make one folder per station; the folder name is the station name.\n"
            "In a car, press 'next radio station' past the last game station to reach yours,\n"
            "or pick one in the F7 menu > Silly Radio. Use F7 > Silly Radio > Rescan after adding files.\n");
    }

    void buildMenu(Menu& m) override
    {
        auto toggleOn = [this] { if (!on) select(-1); };
        m.toggle("Enabled", &on, toggleOn);
        stationMenu = &m.submenu("Stations", "Pick a station. In a car you can also scroll past the game's stations.");
        rescan();
        m.action("Next song", [this] { if (selected >= 0) nextTrack(); else notify("No Silly Radio station is on."); });
        m.action("Turn off (game radio)", [this] { select(-1); });
        m.number("Volume", &volume, 0, 100, 5, [this] { media::setVolume(media::RADIO, volume / 100.0f); });
        m.toggle("In the car's station list", &mixIn, {}, "Next/previous radio station goes past the game's stations into yours.");
        m.toggle("Keep playing on foot", &onFoot, {}, "Like headphones. Off: it pauses when you leave the vehicle.");
        m.toggle("Shuffle", &shuffle, [this] { rescan(); });
        m.toggle("Tune in mid-song", &tuneIn, {}, "Stations start partway through a random song, like real radio.");
        m.toggle("Show song names", &showNames);
        m.action("Rescan the Radio folder", [this] { rescan(); notify("Silly Radio: " + std::to_string(stations.size()) + " stations."); },
                 "After adding or removing files.");
        m.action("Where do my files go?", [this] { tellFolder(); });
    }

    void tick() override
    {
        if (!on) return;
        int p = PLAYER_PED_ID();
        int veh = IS_PED_IN_ANY_VEHICLE(p, FALSE) ? GET_VEHICLE_PED_IS_IN(p, FALSE) : 0;
        if (veh != lastVeh)
        {
            lastVeh = veh;
            if (veh && selected >= 0) forceOffUntil = GetTickCount() + 2500;  // a new car starts its own radio
            lastGameIndex = 255;
        }
        if (veh) carRadio(veh);
        if (selected < 0) return;

        if (!audible(veh))
        {
            if (loaded && !paused) { media::pause(media::RADIO); paused = true; }
            return;
        }
        if (!loaded) { startTrack(false); return; }
        if (paused) { media::resume(media::RADIO); paused = false; captionUntil = GetTickCount() + 3000; }

        media::Status st = media::status(media::RADIO);
        if (st.serial == serial)
        {
            if (st.state == media::State::Playing) { stations[(size_t)selected].resumeSec = st.pos; failures = 0; }
            else if (st.state == media::State::Ended) nextTrack();
            else if (st.state == media::State::Failed)
            {
                if (++failures >= (int)stations[(size_t)selected].files.size())
                {
                    notify("Silly Radio: none of the files in ~y~" + stations[(size_t)selected].name + "~s~ would play.");
                    select(-1);
                    return;
                }
                nextTrack();
            }
        }
        if (showNames && (int)(GetTickCount() - captionUntil) < 0)
            media::caption("~b~" + stations[(size_t)selected].name, captionTrack);
    }
};

REGISTER_MODULE(SillyRadio)
