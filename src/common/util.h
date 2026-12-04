// Shared helpers for the ASI mods: settings, keys, sounds, notifications, models, entry point.
#pragma once
#include "shv.h"
#include "natives.h"
#include <mmsystem.h>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

// ------------------------------------------------------------------ basics

inline Hash joaat(const char* s)
{
    Hash h = 0;
    for (; *s; ++s)
    {
        h += (Hash)std::tolower((unsigned char)*s);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

struct Vec3 { float x, y, z; };

inline Vec3 toVec(const Vector3& v) { return Vec3{ v.x, v.y, v.z }; }

inline std::string trim(const std::string& s)
{
    size_t a = s.find_first_not_of(" \t\r\n\"");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n\"");
    return s.substr(a, b - a + 1);
}

inline std::string upper(std::string s)
{
    for (char& c : s) c = (char)std::toupper((unsigned char)c);
    return s;
}

// ------------------------------------------------------------------ mod context / log

struct ModContext
{
    HMODULE module = nullptr;
    std::string name;  // e.g. "Kachow"
    std::string dir;   // folder the .asi is in (normally the GTA V folder)
    std::string ini;   // <dir>\<name>.ini
};
inline ModContext g_mod;

inline void initModContext(HMODULE module, const char* name)
{
    char path[MAX_PATH] = {};
    GetModuleFileNameA(module, path, MAX_PATH);
    std::string p(path);
    size_t slash = p.find_last_of("\\/");
    g_mod.module = module;
    g_mod.name = name;
    g_mod.dir = slash == std::string::npos ? "." : p.substr(0, slash);
    g_mod.ini = g_mod.dir + "\\" + name + ".ini";
}

inline void logLine(const std::string& msg)
{
    std::string path = g_mod.dir + "\\" + g_mod.name + ".log";
    FILE* f = std::fopen(path.c_str(), "a");
    if (!f) return;
    std::fprintf(f, "%s\n", msg.c_str());
    std::fclose(f);
}

// ------------------------------------------------------------------ settings (.ini)

inline std::string iniString(const char* section, const char* key, const char* def)
{
    char buf[1024] = {};
    GetPrivateProfileStringA(section, key, def, buf, sizeof(buf), g_mod.ini.c_str());
    return trim(buf);
}

inline int iniInt(const char* section, const char* key, int def)
{
    std::string s = iniString(section, key, "");
    if (s.empty()) return def;
    char* end = nullptr;
    long v = std::strtol(s.c_str(), &end, 10);
    return end == s.c_str() ? def : (int)v;
}

inline float iniFloat(const char* section, const char* key, float def)
{
    std::string s = iniString(section, key, "");
    if (s.empty()) return def;
    char* end = nullptr;
    float v = std::strtof(s.c_str(), &end);
    return end == s.c_str() ? def : v;
}

inline bool iniBool(const char* section, const char* key, bool def)
{
    std::string s = upper(iniString(section, key, ""));
    if (s.empty()) return def;
    return s == "TRUE" || s == "1" || s == "YES" || s == "ON";
}

inline std::vector<std::string> iniList(const char* section, const char* key, const char* def)
{
    std::vector<std::string> out;
    std::string s = iniString(section, key, def) + ",";
    size_t start = 0, comma;
    while ((comma = s.find(',', start)) != std::string::npos)
    {
        std::string item = trim(s.substr(start, comma - start));
        if (!item.empty()) out.push_back(item);
        start = comma + 1;
    }
    return out;
}

inline Vec3 iniVec(const char* section, const char* key, Vec3 def)
{
    std::vector<std::string> p = iniList(section, key, "");
    if (p.size() != 3) return def;
    return Vec3{ std::strtof(p[0].c_str(), nullptr), std::strtof(p[1].c_str(), nullptr), std::strtof(p[2].c_str(), nullptr) };
}

// ------------------------------------------------------------------ keyboard

// Accepts names like F11, X, 5, NumPad5, Space, LShiftKey, Insert, PageUp.
inline int parseKey(const std::string& raw)
{
    std::string s = upper(trim(raw));
    if (s.empty()) return 0;
    if (s.size() == 1 && std::isalnum((unsigned char)s[0])) return s[0];
    if (s[0] == 'F' && s.size() <= 3 && std::isdigit((unsigned char)s[1]))
    {
        int n = std::atoi(s.c_str() + 1);
        if (n >= 1 && n <= 24) return VK_F1 + n - 1;
    }
    if (s.rfind("NUMPAD", 0) == 0 && s.size() == 7 && std::isdigit((unsigned char)s[6])) return VK_NUMPAD0 + (s[6] - '0');
    if (s.size() == 2 && s[0] == 'D' && std::isdigit((unsigned char)s[1])) return s[1];
    struct { const char* name; int vk; } table[] = {
        { "SPACE", VK_SPACE }, { "TAB", VK_TAB }, { "CAPSLOCK", VK_CAPITAL }, { "CAPITAL", VK_CAPITAL },
        { "SHIFT", VK_SHIFT }, { "SHIFTKEY", VK_SHIFT }, { "LSHIFTKEY", VK_LSHIFT }, { "RSHIFTKEY", VK_RSHIFT },
        { "CONTROL", VK_CONTROL }, { "CONTROLKEY", VK_CONTROL }, { "CTRL", VK_CONTROL },
        { "LCONTROLKEY", VK_LCONTROL }, { "RCONTROLKEY", VK_RCONTROL },
        { "ALT", VK_MENU }, { "MENU", VK_MENU }, { "LMENU", VK_LMENU }, { "RMENU", VK_RMENU },
        { "INSERT", VK_INSERT }, { "DELETE", VK_DELETE }, { "HOME", VK_HOME }, { "END", VK_END },
        { "PAGEUP", VK_PRIOR }, { "PRIOR", VK_PRIOR }, { "PAGEDOWN", VK_NEXT }, { "NEXT", VK_NEXT },
        { "UP", VK_UP }, { "DOWN", VK_DOWN }, { "LEFT", VK_LEFT }, { "RIGHT", VK_RIGHT },
        { "ADD", VK_ADD }, { "SUBTRACT", VK_SUBTRACT }, { "MULTIPLY", VK_MULTIPLY }, { "DIVIDE", VK_DIVIDE },
        { "DECIMAL", VK_DECIMAL }, { "BACK", VK_BACK }, { "BACKSPACE", VK_BACK }, { "RETURN", VK_RETURN }, { "ENTER", VK_RETURN },
    };
    for (auto& k : table)
        if (s == k.name) return k.vk;
    return 0;
}

inline int iniKey(const char* section, const char* key, const char* def)
{
    int vk = parseKey(iniString(section, key, def));
    if (!vk) vk = parseKey(def);
    return vk;
}

// Key state comes from two sources, because the game doesn't always pass every key to
// ScriptHookV's keyboard handler: (1) that handler, (2) polling GetAsyncKeyState while the
// game window has focus. updateInput() merges them once per frame; keyJustPressed() is then
// true for exactly one frame per press, for every caller.
inline volatile bool g_keyHeld[256];     // from the handler
inline volatile bool g_keyTapped[256];   // handler saw a press since the last frame
inline bool g_keyDown[256], g_keyWasDown[256];

inline void onKeyboard(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDownBefore, BOOL isUpNow)
{
    if (key >= 256) return;
    if (!isUpNow && !wasDownBefore) g_keyTapped[key] = true;
    g_keyHeld[key] = !isUpNow;
}

inline bool gameHasFocus()
{
    HWND w = GetForegroundWindow();
    DWORD pid = 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

inline void updateInput()
{
    bool focus = gameHasFocus();
    for (int vk = 1; vk < 256; ++vk)
    {
        bool polled = focus && (GetAsyncKeyState(vk) & 0x8000) != 0;
        bool down = g_keyHeld[vk] || g_keyTapped[vk] || polled;
        g_keyTapped[vk] = false;
        g_keyWasDown[vk] = g_keyDown[vk];
        g_keyDown[vk] = down;
    }
}

inline bool keyJustPressed(int vk) { return vk > 0 && vk < 256 && g_keyDown[vk] && !g_keyWasDown[vk]; }

inline bool keyHeld(int vk) { return vk > 0 && vk < 256 && g_keyDown[vk]; }

// Wait one frame and keep the key state current (use this instead of scriptWait in loops).
inline void waitFrame()
{
    shv::scriptWait(0);
    updateInput();
}

// ------------------------------------------------------------------ sounds

// Loads every .wav in a folder into memory and plays a random one (Windows audio, not the game's).
struct SoundBank
{
    std::vector<std::vector<char>> clips;

    void load(const std::string& dir)
    {
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA((dir + "\\*.wav").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return;
        do
        {
            std::string path = dir + "\\" + fd.cFileName;
            FILE* f = std::fopen(path.c_str(), "rb");
            if (!f) continue;
            std::fseek(f, 0, SEEK_END);
            long size = std::ftell(f);
            std::fseek(f, 0, SEEK_SET);
            if (size > 44)
            {
                std::vector<char> data((size_t)size);
                if (std::fread(data.data(), 1, data.size(), f) == data.size()) clips.push_back(std::move(data));
            }
            std::fclose(f);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }

    // Sounds built into the .asi (see tools/build.sh): resources named SND_<FOLDER>_<FILE>.
    void loadEmbedded(const std::string& folder)
    {
        std::pair<SoundBank*, std::string> ctx(this, "SND_" + upper(folder) + "_");
        EnumResourceNamesA(g_mod.module, MAKEINTRESOURCEA(10) /* RT_RCDATA */, &SoundBank::addResource, (LONG_PTR)&ctx);
    }

    // Plays the .wav files in <dir> if there are any (your own sounds), otherwise the built-in ones
    // for that folder (dir ends in \<Folder>\Sounds).
    void loadFolderOrEmbedded(const std::string& dir)
    {
        load(dir);
        if (!clips.empty()) return;
        std::string d = dir;
        size_t cut = d.rfind("\\Sounds");
        if (cut != std::string::npos) d = d.substr(0, cut);
        size_t slash = d.find_last_of("\\/");
        loadEmbedded(slash == std::string::npos ? d : d.substr(slash + 1));
    }

    bool empty() const { return clips.empty(); }

    void playRandom()
    {
        if (clips.empty()) return;
        const std::vector<char>& clip = clips[(size_t)std::rand() % clips.size()];
        PlaySoundA(clip.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }

    static void stop() { PlaySoundA(nullptr, nullptr, 0); }

private:
    static BOOL CALLBACK addResource(HMODULE m, LPCSTR type, LPSTR name, LONG_PTR param)
    {
        if (IS_INTRESOURCE(name)) return TRUE;
        auto* ctx = reinterpret_cast<std::pair<SoundBank*, std::string>*>(param);
        if (upper(name).rfind(ctx->second, 0) != 0) return TRUE;
        HRSRC r = FindResourceA(m, name, type);
        HGLOBAL g = r ? LoadResource(m, r) : nullptr;
        const char* data = g ? (const char*)LockResource(g) : nullptr;
        DWORD size = r ? SizeofResource(m, r) : 0;
        if (data && size > 44) ctx->first->clips.emplace_back(data, data + size);
        return TRUE;
    }
};

// First run: write the commented default SillyTrainer.ini (built into the .asi) next to it.
inline void writeDefaultIniIfMissing()
{
    if (GetFileAttributesA(g_mod.ini.c_str()) != INVALID_FILE_ATTRIBUTES) return;
    HRSRC r = FindResourceA(g_mod.module, "DEFAULT_INI", MAKEINTRESOURCEA(10));
    HGLOBAL g = r ? LoadResource(g_mod.module, r) : nullptr;
    const char* data = g ? (const char*)LockResource(g) : nullptr;
    if (!data) return;
    FILE* f = std::fopen(g_mod.ini.c_str(), "wb");
    if (!f) return;
    std::fwrite(data, 1, SizeofResource(g_mod.module, r), f);
    std::fclose(f);
}

// ------------------------------------------------------------------ game helpers

inline void notify(const std::string& msg)
{
    BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
    ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(msg.substr(0, 99).c_str());
    END_TEXT_COMMAND_THEFEED_POST_TICKER(FALSE, FALSE);
}

inline bool requestModel(Hash model, int timeoutMs)
{
    if (!IS_MODEL_IN_CDIMAGE(model)) return false;
    REQUEST_MODEL(model);
    DWORD until = GetTickCount() + (DWORD)timeoutMs;
    while (!HAS_MODEL_LOADED(model))
    {
        if (GetTickCount() > until) return false;
        waitFrame();
    }
    return true;
}

inline bool exists(int entity) { return entity != 0 && DOES_ENTITY_EXIST(entity); }

inline void deleteEntity(int& entity)
{
    if (exists(entity))
    {
        SET_ENTITY_AS_MISSION_ENTITY(entity, TRUE, TRUE);
        DELETE_ENTITY(&entity);
    }
    entity = 0;
}

inline bool isPlayerModel(int ped, const char* model) { return GET_ENTITY_MODEL(ped) == joaat(model); }

inline const char* onOff(bool on) { return on ? "~g~ON" : "~r~OFF"; }

// ------------------------------------------------------------------ saved settings

// bindX() reads a value from the .ini now and remembers it, so saveSettings() can write
// back whatever the menu changed. The pointer is kept forever: bind module members or
// statics only, never a local variable.
struct SettingBinding
{
    std::string section, key;
    char type; // b, i, f, s
    void* ptr;
};

inline std::vector<SettingBinding>& settingBindings()
{
    static std::vector<SettingBinding> v;
    return v;
}

inline void bindBool(const char* sec, const char* key, bool* p, bool def)
{
    *p = iniBool(sec, key, def);
    settingBindings().push_back({ sec, key, 'b', p });
}

inline void bindInt(const char* sec, const char* key, int* p, int def)
{
    *p = iniInt(sec, key, def);
    settingBindings().push_back({ sec, key, 'i', p });
}

inline void bindFloat(const char* sec, const char* key, float* p, float def)
{
    *p = iniFloat(sec, key, def);
    settingBindings().push_back({ sec, key, 'f', p });
}

inline void bindString(const char* sec, const char* key, std::string* p, const char* def)
{
    *p = iniString(sec, key, def);
    settingBindings().push_back({ sec, key, 's', p });
}

inline void saveSettings()
{
    for (const SettingBinding& b : settingBindings())
    {
        char buf[64];
        std::string v;
        switch (b.type)
        {
        case 'b': v = *(bool*)b.ptr ? "true" : "false"; break;
        case 'i': v = std::to_string(*(int*)b.ptr); break;
        case 'f': std::snprintf(buf, sizeof(buf), "%g", *(float*)b.ptr); v = buf; break;
        default:  v = *(std::string*)b.ptr; break;
        }
        WritePrivateProfileStringA(b.section.c_str(), b.key.c_str(), v.c_str(), g_mod.ini.c_str());
    }
}

// Opens GTA's on-screen keyboard. Returns false if cancelled.
inline bool keyboardInput(std::string& value, int maxLen)
{
    DISPLAY_ONSCREEN_KEYBOARD(0, "FMMC_KEY_TIP8", "", value.c_str(), "", "", "", maxLen);
    int status;
    while ((status = UPDATE_ONSCREEN_KEYBOARD()) == 0) waitFrame();
    if (status != 1) return false;
    const char* result = GET_ONSCREEN_KEYBOARD_RESULT();
    if (!result) return false;
    value = trim(result);
    return true;
}

// ------------------------------------------------------------------ entry point

// Each mod defines ScriptMain() and calls SHV_MOD(name, ScriptMain) once.
#define SHV_MOD(NAME, MAIN)                                                                 \
    BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID)                             \
    {                                                                                       \
        if (reason == DLL_PROCESS_ATTACH)                                                   \
        {                                                                                   \
            DisableThreadLibraryCalls(module);                                              \
            initModContext(module, NAME);                                                   \
            if (!shv::load())                                                               \
            {                                                                               \
                logLine(NAME ": ScriptHookV.dll not found or incompatible. Install Script Hook V."); \
                return TRUE;                                                                \
            }                                                                               \
            shv::scriptRegister(module, MAIN);                                              \
            shv::keyboardHandlerRegister(onKeyboard);                                       \
        }                                                                                   \
        else if (reason == DLL_PROCESS_DETACH && shv::loaded)                               \
        {                                                                                   \
            shv::scriptUnregister(module);                                                  \
            shv::keyboardHandlerUnregister(onKeyboard);                                     \
        }                                                                                   \
        return TRUE;                                                                        \
    }
