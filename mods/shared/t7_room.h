// A place in the loader's tick and frame for every mod of ours, however many mods are installed. The loader has 32 places for each event and refuses the next mod, which then did nothing.
// A mod of ours that is refused is called by another mod of ours that has a place, right after its own work. The player's switches, settings and windows work as always.
//
// In a mod, in the .cpp with DllMain, instead of ml->Subscribe and of the wrappers in t7_cost.h (which still measure the time):
//     #include "../../shared/t7_room.h"
//     t7room::Subscribe(ml, MOD, ML_TICK, (void*)&t7room::Tick<&OnTick>)         // as ml->Subscribe: 0 only when there is no place anywhere
//     t7room::Subscribe(ml, MOD, ML_FRAME, (void*)&t7room::Frame<&OnFrame>)
// A mod that stays with another is never unloaded, as the other one holds its address. A fault counts for the mod that made it, not for the others: after three it is left out, as the loader does.
// No threads, files, messages or memory: a table in each DLL that the others find by one exported function, T7RoomTable. Main thread only, as the loader's own calls.
// A new mod of ours goes into kOurs. Mods from before this file have no table and give no place; that is enough as long as one newer one is there.
// Limit: when the mod that gives the place is replaced while the game runs (the loader's hot reload), its guests are not called until the next start.
//
// Frozen: other DLLs hold Table. New fields go at its end and are read only when size says that they are there.
#pragma once
#include <windows.h>
#include <cstring>
#include "t7_cost.h"
#include "t7_find.h"

namespace t7room {
using Fn = void (*)(uintptr_t);
inline constexpr int kGuests = 16, kFaults = 3;
struct Guest { Fn fn; int faults; char mod[40]; };
struct Table { uint32_t size, version; int has[2]; Guest guest[2][kGuests]; };      // has: this mod has a place of its own (tick, frame)
inline Table g_table = {sizeof(Table), 1, {}, {}};
inline const char* const kOurs[] = {"day_night", "road_manager", "vehicle_search", "nature_plus", "quality_of_life", "better_optimizer", "money_matters", "mud_town", "sounds_plus", "cb_radio", "custom_signs", "cruise_control", "diff_lock",
    "maintenance", "tire_fixes", "roller_overlay", "grade_sticks_plus", "stronger_tnt", "horn_plus", "backup_camera", "mini_map", "live_feed", "dark_mode", "mod_redownload_fix", "machines_stay_running", "flying_glider", "rock_shotgun",
    "dirtman", "dirt_duels", "terraformer", "vehicle_sync_fix", "roller_compaction", "contracts"};
inline void (*g_log)(const char*, const char*, ...); inline void (*g_toast)(const char*);      // the loader's
inline const char* g_mod = ""; inline int g_faults; inline bool g_stopped;      // this mod's own faults while it has guests
inline constexpr const char* kName[2] = {"tick", "frame"};
inline void Told(const char* mod, int i, int n, unsigned long code) {
    if (g_log) g_log(mod, n < kFaults ? "fault %08lX in its %s callback" : "fault %08lX in its %s callback, the third: turned off until the game restarts", code, kName[i]);
    if (n >= kFaults && g_toast) { char t[160] = ""; strncpy_s(t, mod, 60); strcat_s(t, " stopped working and was turned off (mods\\modloader.log)"); g_toast(t); }
}
inline void Fault(Guest& g, int i, unsigned long code) {      // one that keeps failing is left out of both events: half a mod does harm
    Told(g.mod, i, ++g.faults, code); if (g.faults < kFaults) return;
    for (auto& e : g_table.guest) for (Guest& o : e) if (&o != &g && !strcmp(o.mod, g.mod)) o.fn = nullptr;
    g.fn = nullptr;
}
inline void Call(Guest& g, int i, uintptr_t site) { const Fn f = g.fn; __try { f(site); } __except (EXCEPTION_EXECUTE_HANDLER) { Fault(g, i, GetExceptionCode()); } }
inline void Guests(int i, uintptr_t site) { for (Guest& g : g_table.guest[i]) if (g.fn) Call(g, i, site); }
inline bool Any() { for (auto& e : g_table.guest) for (Guest& g : e) if (g.fn) return true; return false; }
// This mod's own work. Without guests a fault goes to the loader, as ever. With guests it stays here: the loader would turn off this mod's place after three, and the guests with it
inline void Own(Fn f, int i, uintptr_t site) {
    if (!Any()) { f(site); return; }
    if (g_stopped) return;
    __try { f(site); } __except (EXCEPTION_EXECUTE_HANDLER) { g_stopped = ++g_faults >= kFaults; Told(g_mod, i, g_faults, GetExceptionCode()); }
}
template <auto F> void Tick(uintptr_t site) { Own(&t7cost::Tick<F>, 0, site); Guests(0, site); }
template <auto F> void Frame(uintptr_t site) { Own(&t7cost::Frame<F>, 1, site); Guests(1, site); }

template <class F> void Others(F&& with) {                // with(table, id) for each other mod of ours that has a table, until it says true
    HMODULE self = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&g_table, &self);
    for (const char* id : kOurs) {
        const HMODULE h = t7find::Mod(id); if (!h || h == self) continue;
        const auto ask = (Table* (*)())(void*)GetProcAddress(h, "T7RoomTable"); Table* const t = ask ? ask() : nullptr;
        if (t && t->size >= sizeof(Table) && with(*t, id)) return;
    }
}
inline bool Stay(Table& t, int i, const char* mod, Fn fn) {
    if (t.has[i]) for (Guest& g : t.guest[i]) if (!g.fn) { g.faults = 0; strncpy_s(g.mod, mod, _TRUNCATE); g.fn = fn; return true; }
    return false;
}
inline bool Reloaded() {                                  // this DLL is one of the loader's copies for its hot reload. Only then is the look at all others worth its 2000 questions to Windows at each start
    HMODULE self = nullptr; char at[MAX_PATH] = ""; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&g_table, &self);
    GetModuleFileNameA(self, at, sizeof at); return strstr(at, "\\hot\\") != nullptr;
}
// ml: the loader's MLApi. The event is ML_TICK or ML_FRAME. 0: no place anywhere, which is in the log then; the mod adds what does not work
template <class Api> int Subscribe(const Api* ml, const char* mod, int event, void* fn) {
    const int i = event - 1; if (i < 0 || i > 1) return 0;      // ML_TICK 1, ML_FRAME 2
    g_log = ml->Log; g_toast = ml->Toast; g_mod = mod;
    if (Reloaded()) Others([&](Table& t, const char*) { for (Guest& g : t.guest[i]) if (!strcmp(g.mod, mod)) { g.fn = nullptr; g.mod[0] = 0; } return false; });      // an older copy of this mod, from before a reload: wherever it was
    if (ml->Subscribe(mod, event, fn)) return g_table.has[i] = 1;
    const char* with = nullptr; Others([&](Table& t, const char* id) { if (!Stay(t, i, mod, (Fn)fn)) return false; with = id; return true; });
    if (!with) { ml->Log(mod, "the loader gives no %s place (it has 32 for all mods), and no other t7 mod has one to share", kName[i]); return 0; }
    HMODULE self = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)&g_table, &self);
    ml->Log(mod, "the loader's %s places are all taken: this mod runs together with %s and works as always", kName[i], with); return 1;
}
inline bool Full(int event) {                             // true: a mod of ours was refused, so there is no place left to take
    const int i = event - 1; bool full = !g_table.has[i];
    Others([&](Table& t, const char*) { for (Guest& g : t.guest[i]) full = full || g.fn; return full; }); for (Guest& g : g_table.guest[i]) full = full || g.fn;
    return full;
}
}  // namespace t7room
extern "C" __declspec(dllexport) inline t7room::Table* T7RoomTable() { return &t7room::g_table; }
