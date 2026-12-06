// Plays the user's own media files: one audio slot (radio) and one video slot (TV).
//
// Everything runs on a dedicated media thread with its own message loop, so opening files can
// never stall the game. Playback uses Windows Media Foundation (MFPlay: mp3, mp4, m4a, wma, wav,
// mov...), loaded at run time so the trainer still starts on Windows "N" editions without it.
// If MFPlay can't open an audio file, MCI is tried instead. Video is shown in a borderless
// window owned by the game window (game in Borderless or Windowed mode).
#pragma once
#include "util.h"
#include <mfplay.h>
#include <mfapi.h>
#include <algorithm>
#include <deque>
#include <mutex>
#include <random>

namespace media
{
enum Slot { RADIO, TV, SLOT_COUNT };
enum class State { Idle, Loading, Playing, Paused, Ended, Failed };
enum Layout { FULL, CORNER };

struct Status
{
    State state = State::Idle;
    double pos = 0, len = 0;
    unsigned serial = 0;
};

// ------------------------------------------------------------------ text helpers

inline std::wstring widen(const std::string& s, UINT cp = CP_ACP)
{
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(cp, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(cp, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

inline std::string utf8(const std::wstring& w)
{
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

// "Some_Artist - Song.mp3" -> "Some Artist - Song"
inline std::string prettyName(const std::wstring& path)
{
    size_t slash = path.find_last_of(L"\\/");
    std::wstring f = slash == std::wstring::npos ? path : path.substr(slash + 1);
    size_t dot = f.find_last_of(L'.');
    if (dot != std::wstring::npos) f = f.substr(0, dot);
    for (wchar_t& c : f) if (c == L'_') c = L' ';
    return utf8(f);
}

// ------------------------------------------------------------------ channels (folders of files)

struct Channel
{
    std::string name;
    std::vector<std::wstring> files;
    int track = 0;
    double resumeSec = 0;
    bool started = false;
};

inline bool hasExtension(const std::wstring& name, const std::vector<std::wstring>& exts)
{
    size_t dot = name.find_last_of(L'.');
    if (dot == std::wstring::npos) return false;
    std::wstring e = name.substr(dot);
    for (wchar_t& c : e) c = (wchar_t)towlower(c);
    return std::find(exts.begin(), exts.end(), e) != exts.end();
}

inline std::vector<std::wstring> filesIn(const std::wstring& dir, const std::vector<std::wstring>& exts)
{
    std::vector<std::wstring> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do
    {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && hasExtension(fd.cFileName, exts))
            out.push_back(dir + L"\\" + fd.cFileName);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end());
    return out;
}

// Every sub-folder of `root` with media files in it is a channel. Files directly in `root`
// make one more channel called `looseName`.
inline std::vector<Channel> scanChannels(const std::string& root, const std::vector<std::wstring>& exts,
                                         const char* looseName, bool shuffle)
{
    std::vector<Channel> out;
    std::wstring wroot = widen(root);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((wroot + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            std::wstring n = fd.cFileName;
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n == L"." || n == L"..") continue;
            Channel c;
            c.name = utf8(n);
            c.files = filesIn(wroot + L"\\" + n, exts);
            if (!c.files.empty()) out.push_back(c);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::sort(out.begin(), out.end(), [](const Channel& a, const Channel& b) { return a.name < b.name; });
    Channel loose;
    loose.name = looseName;
    loose.files = filesIn(wroot, exts);
    if (!loose.files.empty()) out.push_back(loose);
    if (shuffle)
    {
        std::mt19937 rng(GetTickCount());
        for (Channel& c : out) std::shuffle(c.files.begin(), c.files.end(), rng);
    }
    return out;
}

// Creates <root>\<example> with a note, the first time, so people know where files go.
inline void makeExampleFolder(const std::string& root, const std::string& example, const std::string& note)
{
    if (GetFileAttributesA(root.c_str()) != INVALID_FILE_ATTRIBUTES) return;
    CreateDirectoryA((g_mod.dir + "\\SillyTrainer").c_str(), nullptr);
    CreateDirectoryA(root.c_str(), nullptr);
    std::string dir = root + "\\" + example;
    CreateDirectoryA(dir.c_str(), nullptr);
    FILE* f = std::fopen((dir + "\\PUT YOUR FILES HERE.txt").c_str(), "w");
    if (!f) return;
    std::fputs(note.c_str(), f);
    std::fclose(f);
}

// ------------------------------------------------------------------ media thread

namespace detail
{
    enum CmdType { PLAY, STOP, PAUSE, RESUME, VOLUME, LAYOUT, SHOW };
    struct Command
    {
        CmdType type;
        int slot;
        std::wstring path;
        double startSec, startFrac;
        float volume;
        unsigned serial;
        int value;
    };

    struct Player
    {
        IMFPMediaPlayer* mf = nullptr;
        bool mci = false;
        std::wstring alias, path;
        State state = State::Idle;
        double startSec = 0, startFrac = 0, pos = 0, len = 0;
        float volume = 1.0f;
        bool video = false, sawPlaying = false;
        unsigned serial = 0;
        DWORD loadStart = 0;
    };

    typedef HRESULT(WINAPI* CreatePlayerFn)(LPCWSTR, BOOL, MFP_CREATION_OPTIONS, IMFPMediaPlayerCallback*, HWND, IMFPMediaPlayer**);
    typedef HRESULT(WINAPI* MFStartupFn)(ULONG, DWORD);

    inline std::mutex lock;
    inline std::deque<Command> queue;
    inline Status published[SLOT_COUNT];
    inline HANDLE thread = nullptr;
    inline DWORD threadId = 0;
    inline CreatePlayerFn createPlayer = nullptr;
    inline Player players[SLOT_COUNT];
    inline HWND window = nullptr, gameWindow = nullptr;
    inline int layout = FULL;
    inline bool wantShow = false;
    inline RECT lastRect{};
    inline bool shown = false;
    inline bool debug = GetEnvironmentVariableA("SILLY_MEDIA_DEBUG", nullptr, 0) > 0;
    inline void dbg(const std::string& s) { if (debug) logLine("Media [" + std::to_string(GetTickCount() % 100000) + "] " + s); }
    inline const GUID POS_100NS = {};  // MFP_POSITIONTYPE_100NS (all zeros)

    inline BOOL CALLBACK findGameWindow(HWND w, LPARAM)
    {
        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        if (pid != GetCurrentProcessId() || !IsWindowVisible(w) || GetWindow(w, GW_OWNER) || w == window) return TRUE;
        RECT r;
        GetClientRect(w, &r);
        if (r.right * r.bottom < 320 * 200) return TRUE;
        gameWindow = w;
        return FALSE;
    }

    inline LRESULT CALLBACK windowProc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
    {
        switch (msg)
        {
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(w, &ps);
            if (players[TV].mf) players[TV].mf->UpdateVideo();
            else FillRect(dc, &ps.rcPaint, (HBRUSH)GetStockObject(BLACK_BRUSH));
            EndPaint(w, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            if (players[TV].mf) return 1;
            break;
        }
        return DefWindowProcW(w, msg, wp, lp);
    }

    inline void makeWindow()
    {
        WNDCLASSW wc{};
        wc.lpfnWndProc = windowProc;
        wc.hInstance = g_mod.module;
        wc.lpszClassName = L"SillyTrainerTV";
        wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        RegisterClassW(&wc);
        EnumWindows(findGameWindow, 0);
        window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"SillyTrainerTV", L"Silly TV", WS_POPUP,
                                 0, 0, 640, 360, gameWindow, nullptr, g_mod.module, nullptr);
    }

    inline std::string mciAnswer(const std::wstring& cmd)
    {
        wchar_t buf[128] = {};
        if (mciSendStringW(cmd.c_str(), buf, 128, nullptr) != 0) return "";
        return utf8(buf);
    }

    inline void close(Player& p)
    {
        if (p.mf)
        {
            p.mf->Shutdown();
            p.mf->Release();
            p.mf = nullptr;
        }
        if (p.mci) mciSendStringW((L"close " + p.alias).c_str(), nullptr, 0, nullptr);
        p.mci = false;
        p.state = State::Idle;
    }

    inline void applyVolume(Player& p)
    {
        if (p.mf) p.mf->SetVolume(p.volume);
        if (p.mci)
            mciSendStringW((L"setaudio " + p.alias + L" volume to " + std::to_wstring((int)(p.volume * 1000))).c_str(), nullptr, 0, nullptr);
    }

    inline bool openMci(Player& p, int slot)
    {
        p.alias = L"silly_media_" + std::to_wstring(slot);
        mciSendStringW((L"close " + p.alias).c_str(), nullptr, 0, nullptr);
        if (mciSendStringW((L"open \"" + p.path + L"\" type mpegvideo alias " + p.alias).c_str(), nullptr, 0, nullptr) != 0) return false;
        p.mci = true;
        dbg("mci opened " + utf8(p.path));
        mciSendStringW((L"set " + p.alias + L" time format milliseconds").c_str(), nullptr, 0, nullptr);
        p.len = std::atof(mciAnswer(L"status " + p.alias + L" length").c_str()) / 1000.0;
        double start = p.startSec > 0 ? p.startSec : p.startFrac * p.len;
        if (start >= p.len - 1) start = 0;
        applyVolume(p);
        mciSendStringW((L"play " + p.alias + L" from " + std::to_wstring((long long)(start * 1000))).c_str(), nullptr, 0, nullptr);
        p.state = State::Playing;
        return true;
    }

    inline void start(Player& p, int slot, const Command& c)
    {
        close(p);
        p.path = c.path;
        p.startSec = c.startSec;
        p.startFrac = c.startFrac;
        p.volume = c.volume;
        p.serial = c.serial;
        p.video = slot == TV;
        p.pos = p.len = 0;
        p.sawPlaying = false;
        p.loadStart = GetTickCount();
        if (p.video && !window) makeWindow();
        HRESULT hr = createPlayer ? createPlayer(p.path.c_str(), TRUE, MFP_OPTION_NONE, nullptr, p.video ? window : nullptr, &p.mf) : E_NOTIMPL;
        dbg("open " + utf8(p.path) + " hr=" + std::to_string((long)hr));
        if (SUCCEEDED(hr) && p.mf)
        {
            p.state = State::Loading;
            return;
        }
        p.mf = nullptr;
        if (!p.video && openMci(p, slot)) return;
        p.state = State::Failed;
        logLine("Media: can't play " + utf8(p.path));
    }

    inline void poll(Player& p, int slot)
    {
        if (p.mf && (p.state == State::Loading || p.state == State::Playing || p.state == State::Paused))
        {
            MFP_MEDIAPLAYER_STATE st = MFP_MEDIAPLAYER_STATE_EMPTY;
            p.mf->GetState(&st);
            static int lastSt[SLOT_COUNT] = { -1, -1 };
            if ((int)st != lastSt[slot]) { lastSt[slot] = (int)st; dbg("slot " + std::to_string(slot) + " mf state " + std::to_string((int)st)); }
            PROPVARIANT v;
            PropVariantInit(&v);
            if (p.state == State::Loading)
            {
                if (st == MFP_MEDIAPLAYER_STATE_PLAYING)
                {
                    if (SUCCEEDED(p.mf->GetDuration(POS_100NS, &v))) p.len = (double)v.uhVal.QuadPart / 1e7;
                    PropVariantClear(&v);
                    double start = p.startSec > 0 ? p.startSec : p.startFrac * p.len;
                    if (start > 0 && start < p.len - 1)
                    {
                        v.vt = VT_I8;
                        v.hVal.QuadPart = (LONGLONG)(start * 1e7);
                        p.mf->SetPosition(POS_100NS, &v);
                        PropVariantClear(&v);
                    }
                    applyVolume(p);
                    if (p.video) p.mf->SetAspectRatioMode(MFVideoARMode_PreservePicture);
                    p.state = State::Playing;
                    p.sawPlaying = true;
                    dbg("playing, length " + std::to_string(p.len) + " s, from " + std::to_string(start) + " s");
                    lastRect = RECT{};  // force a video resize
                }
                else if (GetTickCount() - p.loadStart > 10000)
                {
                    p.mf->Shutdown();
                    p.mf->Release();
                    p.mf = nullptr;
                    if (p.video || !openMci(p, slot))
                    {
                        p.state = State::Failed;
                        logLine("Media: can't play " + utf8(p.path));
                    }
                }
                return;
            }
            if (SUCCEEDED(p.mf->GetPosition(POS_100NS, &v))) p.pos = (double)v.hVal.QuadPart / 1e7;
            PropVariantClear(&v);
            if (p.state == State::Playing && st == MFP_MEDIAPLAYER_STATE_STOPPED) dbg("ended at " + std::to_string(p.pos) + " s");
            if (p.state == State::Playing && (st == MFP_MEDIAPLAYER_STATE_STOPPED || st == MFP_MEDIAPLAYER_STATE_EMPTY ||
                                              (p.len > 0 && p.pos >= p.len - 0.05)))
                p.state = State::Ended;
            return;
        }
        if (p.mci && (p.state == State::Playing || p.state == State::Paused))
        {
            p.pos = std::atof(mciAnswer(L"status " + p.alias + L" position").c_str()) / 1000.0;
            if (p.state == State::Playing && mciAnswer(L"status " + p.alias + L" mode") == "stopped") p.state = State::Ended;
        }
    }

    inline void placeWindow()
    {
        if (!window) return;
        State ts = players[TV].state;  // stays up (black) while the next video loads, so the game doesn't flash
        bool want = wantShow && players[TV].mf && ts != State::Idle && ts != State::Failed;
        if (!gameWindow || !IsWindow(gameWindow)) EnumWindows(findGameWindow, 0);
        if (!want || !gameWindow)
        {
            if (shown) { ShowWindow(window, SW_HIDE); dbg("tv window hidden"); }
            shown = false;
            return;
        }
        RECT c;
        GetClientRect(gameWindow, &c);
        POINT tl{ 0, 0 };
        ClientToScreen(gameWindow, &tl);
        int w = c.right, h = c.bottom;
        RECT r;
        if (layout == FULL)
            r = RECT{ tl.x, tl.y, tl.x + w, tl.y + h - h * 7 / 100 };  // leaves a strip for the game's hint bar
        else
        {
            int pw = w * 34 / 100, ph = pw * 9 / 16, m = h * 3 / 100;
            r = RECT{ tl.x + w - pw - m, tl.y + m, tl.x + w - m, tl.y + m + ph };
        }
        if (!shown || std::memcmp(&r, &lastRect, sizeof r) != 0)
        {
            SetWindowPos(window, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            if (players[TV].mf) players[TV].mf->UpdateVideo();
            lastRect = r;
            shown = true;
            dbg("tv window at " + std::to_string(r.left) + "," + std::to_string(r.top) + " " + std::to_string(r.right - r.left) + "x" + std::to_string(r.bottom - r.top) + (gameWindow ? " over the game window" : ""));
        }
    }

    inline DWORD WINAPI threadMain(LPVOID)
    {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        HMODULE mfplat = LoadLibraryA("mfplat.dll");
        HMODULE mfplay = LoadLibraryA("mfplay.dll");
        MFStartupFn mfStartup = mfplat ? (MFStartupFn)(void*)GetProcAddress(mfplat, "MFStartup") : nullptr;
        if (mfStartup && mfplay && SUCCEEDED(mfStartup(MF_VERSION, MFSTARTUP_FULL)))
            createPlayer = (CreatePlayerFn)(void*)GetProcAddress(mfplay, "MFPCreateMediaPlayer");
        if (!createPlayer) logLine("Media: Media Foundation isn't available (Windows N edition?); radio uses MCI, TV is off.");

        for (;;)
        {
            MSG m;
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }

            std::deque<Command> cmds;
            {
                std::lock_guard<std::mutex> g(lock);
                cmds.swap(queue);
            }
            for (const Command& c : cmds)
            {
                Player& p = players[c.slot];
                switch (c.type)
                {
                case PLAY: start(p, c.slot, c); break;
                case STOP: close(p); break;
                case PAUSE:
                    if (p.state == State::Playing) { if (p.mf) p.mf->Pause(); if (p.mci) mciSendStringW((L"pause " + p.alias).c_str(), nullptr, 0, nullptr); p.state = State::Paused; }
                    break;
                case RESUME:
                    if (p.state == State::Paused) { if (p.mf) p.mf->Play(); if (p.mci) mciSendStringW((L"resume " + p.alias).c_str(), nullptr, 0, nullptr); p.state = State::Playing; }
                    break;
                case VOLUME: p.volume = c.volume; applyVolume(p); break;
                case LAYOUT: layout = c.value; lastRect = RECT{}; break;
                case SHOW: wantShow = c.value != 0; break;
                }
            }

            for (int s = 0; s < SLOT_COUNT; ++s) poll(players[s], s);
            placeWindow();
            {
                std::lock_guard<std::mutex> g(lock);
                for (int s = 0; s < SLOT_COUNT; ++s)
                    published[s] = Status{ players[s].state, players[s].pos, players[s].len, players[s].serial };
            }
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 30, QS_ALLINPUT);
        }
    }

    inline void send(Command c)
    {
        if (!thread) thread = CreateThread(nullptr, 0, threadMain, nullptr, 0, &threadId);
        std::lock_guard<std::mutex> g(lock);
        queue.push_back(std::move(c));
    }

    inline unsigned nextSerial()
    {
        static unsigned s = 0;
        return ++s;
    }
}

// ------------------------------------------------------------------ API for modules

// Starts a file. startSec > 0 resumes there; otherwise startFrac (0..1) of the way in.
// Returns a serial number: status(slot).serial equals it once the status is about this file.
inline unsigned play(Slot slot, const std::wstring& path, double startSec, double startFrac, float volume)
{
    unsigned serial = detail::nextSerial();
    detail::send({ detail::PLAY, slot, path, startSec, startFrac, volume, serial, 0 });
    return serial;
}

inline void stop(Slot slot) { if (detail::thread) detail::send({ detail::STOP, slot, L"", 0, 0, 0, 0, 0 }); }
inline void pause(Slot slot) { if (detail::thread) detail::send({ detail::PAUSE, slot, L"", 0, 0, 0, 0, 0 }); }
inline void resume(Slot slot) { if (detail::thread) detail::send({ detail::RESUME, slot, L"", 0, 0, 0, 0, 0 }); }
inline void setVolume(Slot slot, float v) { if (detail::thread) detail::send({ detail::VOLUME, slot, L"", 0, 0, v, 0, 0 }); }
inline void setLayout(int layout) { detail::send({ detail::LAYOUT, TV, L"", 0, 0, 0, 0, layout }); }

// Show or hide the TV window (hidden while a menu or the pause menu is open).
inline void showTv(bool show)
{
    static int last = -1;
    if (last == (int)show) return;
    last = show;
    detail::send({ detail::SHOW, TV, L"", 0, 0, 0, 0, show ? 1 : 0 });
}

inline Status status(Slot slot)
{
    std::lock_guard<std::mutex> g(detail::lock);
    return detail::published[slot];
}

inline bool busy(Slot slot)
{
    State s = status(slot).state;
    return s == State::Loading || s == State::Playing;
}

// Bottom-centre caption drawn with game text (station / channel name and the track).
inline void caption(const std::string& top, const std::string& bottom, float y = 0.86f)
{
    for (int i = 0; i < 2; ++i)
    {
        SET_TEXT_FONT(4);
        SET_TEXT_SCALE(0.0f, i ? 0.4f : 0.55f);
        SET_TEXT_COLOUR(255, 255, 255, 255);
        SET_TEXT_JUSTIFICATION(0);
        SET_TEXT_WRAP(0.0f, 1.0f);
        SET_TEXT_OUTLINE();
        BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
        ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME((i ? bottom : top).substr(0, 99).c_str());
        END_TEXT_COMMAND_DISPLAY_TEXT(0.5f, y + i * 0.04f, 0);
    }
}
}
