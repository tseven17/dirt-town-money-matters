// Finds another mod's DLL, however the loader named it. With the loader's hot reload on (modder mode) a mod runs from mods\.cache\hot\<name>.<n>.dll, so GetModuleHandle("name.dll") finds nothing.
// Both DLLs of a mod are loaded, and the one for the other game build rests: this gives the one for OUR build. Null: not loaded.
//   const HMODULE h = t7find::Mod("rock_shotgun");
// Meant for a key press or now and then, not for every frame: without the mod it asks Windows 65 times. For files beside a mod: snd::bank_path in sound/soundbank.h, never the DLL's own folder.
#pragma once
#include <windows.h>
#include <cstdio>

namespace t7find {
#ifdef T7_STAGING5
inline constexpr const char* kBuild = "_staging5";
#else
inline constexpr const char* kBuild = "";
#endif
inline HMODULE Mod(const char* id) {
    char n[MAX_PATH];
    for (int i = 64; i > 0; i--) {                        // the newest copy first: the older ones stay loaded after a reload
        snprintf(n, sizeof n, "%s%s.%d.dll", id, kBuild, i);
        if (const HMODULE h = GetModuleHandleA(n)) return h;
    }
    snprintf(n, sizeof n, "%s%s.dll", id, kBuild);
    return GetModuleHandleA(n);
}
}  // namespace t7find
