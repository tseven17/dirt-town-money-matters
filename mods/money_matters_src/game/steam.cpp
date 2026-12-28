// Money Matters: a player's Steam level and picture, from the Steam client the game already runs with. Public things only;
// no web requests. Steam fetches them in the background: until they are here there is just none.
#include "mm.h"

namespace mm {
namespace {
struct Face { bool have = false; ULONGLONG next = 0; int tries = 0; uint32_t px[32 * 32]; };
std::map<std::string, Face> g_faces;
template <class F> F get(const char* name) { return (F)steam_call(name); }
void* friends() { static auto f = get<void* (*)()>("SteamAPI_SteamFriends_v017"); return f ? f() : nullptr; }
uint64_t number(const std::string& id) { return id.starts_with("n:") ? 0 : strtoull(id.c_str(), nullptr, 10); }
}  // namespace

void* steam_call(const char* name) {
    const HMODULE h = GetModuleHandleW(L"steam_api64.dll");
    return h ? (void*)GetProcAddress(h, name) : nullptr;
}
void steam_self() {
    static auto user = get<void* (*)()>("SteamAPI_SteamUser_v023");
    static auto id = get<uint64_t (*)(void*)>("SteamAPI_ISteamUser_GetSteamID");
    static auto name = get<const char* (*)(void*)>("SteamAPI_ISteamFriends_GetPersonaName");
    void *u = user ? user() : nullptr, *f = friends();
    if (u && id) if (const uint64_t v = id(u)) g_me = std::to_string(v);
    if (f && name) if (const char* n = name(f)) g_name = n;
}
int steam_level(const std::string& id) {
    static auto mine = get<int (*)(void*)>("SteamAPI_ISteamUser_GetPlayerSteamLevel");
    static auto user = get<void* (*)()>("SteamAPI_SteamUser_v023");
    static auto theirs = get<int (*)(void*, uint64_t)>("SteamAPI_ISteamFriends_GetFriendSteamLevel");
    int l = 0;
    if (id == g_me) { if (void* u = user ? user() : nullptr; u && mine) l = mine(u); }
    else if (void* f = friends(); f && theirs && number(id)) l = theirs(f, number(id));
    return l > 0 && l < 100000 ? l : 0;
}

const uint32_t* steam_face(const std::string& id) {
    static auto ask = get<bool (*)(void*, uint64_t, bool)>("SteamAPI_ISteamFriends_RequestUserInformation");
    static auto small_ = get<int (*)(void*, uint64_t)>("SteamAPI_ISteamFriends_GetSmallFriendAvatar");
    static auto utils = get<void* (*)()>("SteamAPI_SteamUtils_v010");
    static auto size = get<bool (*)(void*, int, uint32_t*, uint32_t*)>("SteamAPI_ISteamUtils_GetImageSize");
    static auto rgba = get<bool (*)(void*, int, uint8_t*, int)>("SteamAPI_ISteamUtils_GetImageRGBA");
    const uint64_t who = number(id);
    if (!who || !ask || !small_ || !utils || !size || !rgba) return nullptr;
    Face& f = g_faces[id];
    if (f.have) return f.px;
    const ULONGLONG ms = GetTickCount64();
    if (ms < f.next || f.tries > 60) return nullptr;
    f.next = ms + 500; f.tries++;
    void *fr = friends(), *u = utils();
    if (!fr || !u) return nullptr;
    if (f.tries == 1) ask(fr, who, false);
    const int pic = small_(fr, who);
    uint32_t w = 0, h = 0;
    if (pic <= 0 || !size(u, pic, &w, &h) || w != 32 || h != 32 || !rgba(u, pic, (uint8_t*)f.px, sizeof f.px)) return nullptr;
    f.have = true;
    return f.px;
}
}  // namespace mm
