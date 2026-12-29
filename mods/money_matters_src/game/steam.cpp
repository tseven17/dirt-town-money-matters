// Money Matters: this player's name and number, from the Steam client the game already runs with. No web requests.
#include "mm.h"

namespace mm {
void* steam_call(const char* name) {
    const HMODULE h = GetModuleHandleW(L"steam_api64.dll");
    return h ? (void*)GetProcAddress(h, name) : nullptr;
}
void steam_self() {
    static auto user = (void* (*)())steam_call("SteamAPI_SteamUser_v023");
    static auto friends = (void* (*)())steam_call("SteamAPI_SteamFriends_v017");
    static auto id = (uint64_t (*)(void*))steam_call("SteamAPI_ISteamUser_GetSteamID");
    static auto name = (const char* (*)(void*))steam_call("SteamAPI_ISteamFriends_GetPersonaName");
    void *u = user ? user() : nullptr, *f = friends ? friends() : nullptr;
    if (u && id) if (const uint64_t v = id(u)) g_me = std::to_string(v);
    if (f && name) if (const char* n = name(f)) g_name = n;
}
}  // namespace mm
