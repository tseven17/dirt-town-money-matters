// Finding what Road Manager, Mini Map and Live Feed have for one another (t7_offers.h). A mod gives its own with t7keys::StartWindow(), and calls Links() in each frame.
#pragma once
#include "t7_keys/t7_window.h"
#include "t7_offers.h"
#include "t7_find.h"
#include <initializer_list>
#include <type_traits>

namespace t7offers {
struct Found { const MapOffer* map = nullptr; const LiveOffer* live = nullptr; const SmallOffer* corner = nullptr; bool manager = false, old_manager = false; const DriveOffer* drive = nullptr; const MudOffer* mud = nullptr; };      // of the others. manager: the map is Road Manager's; old_manager: one from before 3.0, which has a small map and mini windows of its own
// Road Manager from before 3.0 says nothing of itself in the chain. Its DLL is loaded and does not have the mark of the newer ones
#define T7_ROAD_MANAGER_MARK "road_manager_3"
// Found also when the loader runs it under another name (hot reload: mods\.cache\hot\road_manager.1.dll), and always the one for our game build. Asked at most every 5 seconds: without it that is 65 questions to Windows
inline bool OldManager() {
    static ULONGLONG next; static bool old;
    if (const ULONGLONG now = GetTickCount64(); now >= next) { next = now + 5000; const HMODULE h = t7find::Mod("road_manager"); old = h && !GetProcAddress(h, T7_ROAD_MANAGER_MARK); }
    return old;
}
inline Found Look(const char* self) {
    Found f;
    t7keys::Table all;
    f.old_manager = OldManager();
    if (!t7keys::Everyone(&all)) return f;
    __try {
        for (int i = 0; i < t7keys::Number(&all); i++) {
            const t7keys::Mod* m = t7keys::Nth(&all, i);
            const auto* o = (const Offers*)t7keys::Has(m, &t7keys::Mod::offers);
            if (!o || !m->id || !strcmp(m->id, self)) continue;
            const bool manager = !strcmp(m->id, "road_manager");
            if (T7_HAS(o, map) && T7_HAS(o->map, open) && (manager || !f.manager)) { f.map = o->map; f.manager = manager; }
            if (T7_HAS(o, live) && T7_HAS(o->live, end)) f.live = o->live;
            if (T7_HAS(o, corner) && T7_HAS(o->corner, set)) f.corner = o->corner;
            if (T7_HAS(o, drive) && T7_HAS(o->drive, get)) f.drive = o->drive;
            if (T7_HAS(o, mud) && T7_HAS(o->mud, clean)) f.mud = o->mud;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return Found{nullptr, nullptr, nullptr, false, f.old_manager}; }
    return f;
}
inline Found g_links;
inline bool g_linked;                                        // asked at least once: before that nobody knows who does what
// Once in each frame, inside it. It asks in the first frames and then every second: a mod can come later, and the player can turn one off or on
inline const Found& Links(const char* self) {
    static ULONGLONG next;
    static int first;
    const ULONGLONG now = GetTickCount64();
    if (first < 3 || now >= next) { if (first < 3) first++; next = now + 1000; g_links = Look(self); g_linked = true; }
    return g_links;
}
// a call into another DLL: what it does wrong is not ours. f: a plain function of this DLL that makes the call, with nothing in it that has to be undone
template <class F> bool Guarded(F&& f) { __try { f(); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
}  // namespace t7offers
