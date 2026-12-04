// Minimal bridge to ScriptHookV.dll, resolved at load time so no SDK import library is needed.
// The export names are ScriptHookV's (MSVC-decorated) function names from its official SDK.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <type_traits>

typedef DWORD Hash;

#pragma pack(push, 1)
struct Vector3
{
    float x; DWORD _px;
    float y; DWORD _py;
    float z; DWORD _pz;
};
#pragma pack(pop)

namespace shv
{
    typedef void (*KeyboardHandler)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);

    inline void (*scriptRegister)(HMODULE, void (*)()) = nullptr;
    inline void (*scriptUnregister)(HMODULE) = nullptr;
    inline void (*scriptWait)(DWORD) = nullptr;
    inline void (*keyboardHandlerRegister)(KeyboardHandler) = nullptr;
    inline void (*keyboardHandlerUnregister)(KeyboardHandler) = nullptr;
    inline void (*nativeInit)(uint64_t) = nullptr;
    inline void (*nativePush64)(uint64_t) = nullptr;
    inline uint64_t* (*nativeCall)() = nullptr;
    // Optional: fill an array with the handles of every ped/vehicle in the world. Null if missing.
    inline int (*worldGetAllPeds)(int*, int) = nullptr;
    inline int (*worldGetAllVehicles)(int*, int) = nullptr;
    inline bool loaded = false;

    template <typename F>
    inline bool bind(HMODULE dll, F& fn, const char* name)
    {
        fn = reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(dll, name)));
        return fn != nullptr;
    }

    inline bool load()
    {
        HMODULE dll = GetModuleHandleA("ScriptHookV.dll");
        if (!dll) dll = LoadLibraryA("ScriptHookV.dll");
        if (!dll) return false;
        loaded = bind(dll, scriptRegister,            "?scriptRegister@@YAXPEAUHINSTANCE__@@P6AXXZ@Z")
              && bind(dll, scriptUnregister,          "?scriptUnregister@@YAXPEAUHINSTANCE__@@@Z")
              && bind(dll, scriptWait,                "?scriptWait@@YAXK@Z")
              && bind(dll, keyboardHandlerRegister,   "?keyboardHandlerRegister@@YAXP6AXKGEHHHH@Z@Z")
              && bind(dll, keyboardHandlerUnregister, "?keyboardHandlerUnregister@@YAXP6AXKGEHHHH@Z@Z")
              && bind(dll, nativeInit,                "?nativeInit@@YAX_K@Z")
              && bind(dll, nativePush64,              "?nativePush64@@YAX_K@Z")
              && bind(dll, nativeCall,                "?nativeCall@@YAPEA_KXZ");
        bind(dll, worldGetAllPeds,     "?worldGetAllPeds@@YAHPEAHH@Z");
        bind(dll, worldGetAllVehicles, "?worldGetAllVehicles@@YAHPEAHH@Z");
        return loaded;
    }

    template <typename T>
    inline void push(T value)
    {
        static_assert(sizeof(T) <= sizeof(uint64_t), "native argument too large");
        uint64_t raw = 0;
        std::memcpy(&raw, &value, sizeof(T));
        nativePush64(raw);
    }
}

template <typename R, typename... Args>
inline R invoke(uint64_t hash, Args... args)
{
    shv::nativeInit(hash);
    (shv::push(args), ...);
    uint64_t* result = shv::nativeCall();
    if constexpr (!std::is_void<R>::value) return *reinterpret_cast<R*>(result);
}
