// T7 MODS on the game's own page Settings > Controls: every key of our mods in one place. Shared by all of them.
// Each mod hooks the same call of the page and brings only its own keys. In each frame the mod that the game reaches first asks
// the others through that chain of hooks, and the one with the newest version of this file draws one section for all of them.
// Needs nothing but the loader: no ImGui in the mod, no imports, no files, no threads. Game build 8bc760ee0dcf only.
//
//     static const t7keys::Row kKeys[] = {{"menu key", nullptr, "Open or close the window", ""}};      // the setting of mod.toml, or a fixed text such as "Esc"
//     t7keys::Start(ml, MOD, "Stronger TNT", kKeys);                                                    // once in DllMain, after the check of the game build
//
// Do not change Row, Mod or List: older DLLs hold them. New fields go at the end of Mod, read only when size says they are there.
#pragma once
#include <intrin.h>
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "modloader.h"
#ifndef T7_KEYS_VERSION
#define T7_KEYS_VERSION 3                                 // raise it with every change to what is drawn. 3: large, bold names of the mods
#endif

namespace t7keys {
struct Row { const char *setting, *fixed, *what, *when; };        // what: a few words. when: the small line under it, or ""
struct List;
struct Mod {
    uint32_t size, version;                               // sizeof(Mod) and T7_KEYS_VERSION of the DLL it is in
    const char *id, *name;
    const Row* rows;
    int count;
    int (*key)(int row, char* out, int n);                // the key as it is set now, "" when it is off. In the mod's own DLL
    void (*draw)(uint8_t* page, const List* list);
};
struct List { uint32_t size, count; const Mod* mods[32]; };

constexpr uint32_t kCall = 0x12A0FA1, kCursor = 0x1849490;        // GetCursorScreenPos right before DEVICES, the first section of the page
constexpr uint64_t kAskA = 0x54374B4559533031, kAskB = 0x9D21C0E7A45B1F63, kDone = kAskA + 1;      // "T7KEYS01": one of ours is asking, not the game
constexpr uint32_t kSetCursor = 0x18494B0, kDummy = 0x18D9790, kSplit = 0x18A7110, kChannel = 0x18A72F0, kMerge = 0x18A73E0, kHeading = 0x12905E0, kEnd = 0x1290B70,
                   kStyle = 0x133BED0, kAddText = 0x18B8BB0, kLabelHeight = 0x133CB80, kLabel = 0x133CDA0, kTextSize = 0x133C160, kKeyText = 0x128FBE0;
using Ask = uint64_t (*)(uint64_t, List*, uint64_t);      // the game's own function takes nothing and leaves these alone

inline const MLApi* g_ml;
inline Mod g_me;
inline Ask g_next;
inline bool g_off;
constexpr int kMostKeys = 256, kKeyRoom = 128;
inline char g_key[kMostKeys][kKeyRoom];                   // all keys of this frame, read before anything is drawn
inline const Mod* g_bad[32];                              // mods whose keys could not be read: left out until the next start
inline int g_bads;
inline uint8_t g_fold[16];                                // stands in for the page's own fold bits (+8): what we fold never gets into the game's settings
inline int g_folds_seen = 1;

inline uint64_t Pack(float x, float y) { float v[2] = {x, y}; uint64_t r; memcpy(&r, v, 8); return r; }
template <class T> T& At(uint8_t* p, uint32_t off) { return *(T*)(p + off); }
template <class F> F Fn(uint32_t rva) { return (F)(g_ml->game + rva); }

inline const char* Bare(const char* s, size_t n, size_t* len) {   // "Ctrl+Alt+CapsLock" -> "CapsLock"
    const char* b = s;
    for (size_t i = 1; i + 1 < n; i++) if (s[i] == '+') b = s + i + 1;
    *len = n - (size_t)(b - s);
    return b;
}
inline int KeyText(int row, char* out, int n) {
    const Row& r = g_me.rows[row];
    if (!r.setting) return snprintf(out, n, "%s", r.fixed);
    out[0] = 0;
    g_ml->KeyName(g_me.id, r.setting, out, n);            // only the first of "- or NumpadMinus"
    char all[256] = "";
    g_ml->Setting(g_me.id, r.setting, all, sizeof all);
    const char* first = all;
    const char* cut = strstr(all, " or ");
    if (!out[0] || !cut) return (int)strlen(out);
    size_t a, b;
    const char* one = Bare(first, (size_t)(cut - first), &a);
    for (const char* s = cut + 4; s; ) {                  // the first other key that is not the same one with Ctrl or Alt
        const char* e = strstr(s, " or ");
        const size_t len = e ? (size_t)(e - s) : strlen(s);
        const char* two = Bare(s, len, &b);
        if (len && (a != b || _strnicmp(one, two, a))) { const size_t at = strlen(out); snprintf(out + at, n - at, " / %.*s", (int)len, s); break; }
        s = e ? e + 4 : nullptr;
    }
    return (int)strlen(out);
}

// The keys of one mod, by a function in its own DLL. false: it faulted, and only its rows are missing
inline bool Keys(const Mod* m, char (*out)[kKeyRoom]) {
    __try {
        for (int r = 0; r < m->count; r++) { out[r][0] = 0; m->key(r, out[r], kKeyRoom); out[r][kKeyRoom - 1] = 0; if (!m->rows[r].what || !m->rows[r].when) return false; }
        return m->name && m->name[0];
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
struct Style { void* font; float size; uint32_t color; };   // the game's style 1 is that of its section titles: its bold font, as large as the text of a setting
struct Words { const char* text; size_t size; };          // the two fields of the game's std::string that the heading reads
inline void Draw(uint8_t* page, const List* list) {
    const auto cursor = Fn<uint64_t (*)()>(kCursor);
    const auto set = Fn<void (*)(const uint64_t*)>(kSetCursor), dummy = Fn<void (*)(const uint64_t*)>(kDummy);
    const float fs = At<float>(page, 0x3B0), width = At<float>(page, 0x3C0), left = At<float>(page, 0x3D0) + 1.4f * fs, room = At<float>(page, 0x3D4), keys = At<float>(page, 0x5B0);
    const uint32_t ink = At<uint32_t>(page, 0x634), label = At<uint32_t>(page, 0x3B8);
    void* const dl = At<void*>(page, 0x408);
    if (!(fs > 4 && fs < 200 && width > 10 * fs && room > fs) || !dl) return;

    const Mod* mods[32]; char (*keys_of[32])[kKeyRoom];
    int n = 0, total = 0;
    for (uint32_t i = 0; i < list->count && i < 32; i++) {    // by name, whatever order they were loaded in
        const Mod* m = list->mods[i];
        bool bad = false;
        for (int b = 0; b < g_bads; b++) bad |= g_bad[b] == m;
        if (bad || m->count < 1 || m->count > kMostKeys - total) continue;
        if (!Keys(m, g_key + total)) { if (g_bads < 32) g_bad[g_bads++] = m; g_ml->Log(g_me.id, "the keys of one mod could not be read: it is missing on the Controls page until the next start"); continue; }
        int k = n++;
        for (; k && _stricmp(mods[k - 1]->name, m->name) > 0; k--) { mods[k] = mods[k - 1]; keys_of[k] = keys_of[k - 1]; }
        mods[k] = m; keys_of[k] = g_key + total; total += m->count;
    }
    if (!n) return;
    const int theirs = At<int>(At<uint8_t*>(page, 0xC28), 8);     // OPEN ALL and FOLD ALL of the page count for this section too
    if (theirs != g_folds_seen) { if (theirs == 0 || theirs == -1) At<int>(g_fold, 8) = theirs; g_folds_seen = theirs; }

    // as the page does it for DEVICES: paper on layer 0, words on layer 1
    const uint64_t top = cursor();
    float at[2]; memcpy(at, &top, 8);
    uint8_t* const layers = page + 0x6B0;
    Fn<void (*)(void*, void*, int)>(kSplit)(layers, dl, 2);
    Fn<void (*)(void*, void*, int)>(kChannel)(layers, dl, 1);
    uint64_t p = Pack(at[0], at[1] + 0.1f * fs);
    set(&p);
    void* parts[9]; memcpy(parts, page + 0xC00, sizeof parts);
    uint8_t focus = 0;
    parts[4] = &focus; parts[5] = g_fold;
    char sum[64]; snprintf(sum, sizeof sum, total == 1 ? "1 key" : n == 1 ? "%d keys" : "%d keys of %d mods", total, n);
    const Words left_words = {sum, strlen(sum)}, right_words = {"", 0};
    const bool open = Fn<bool (*)(void*, int, const char*, const Words*, const Words*)>(kHeading)(parts, 0, "T7 MODS", &left_words, &right_words);
    Style bold = {};
    Fn<void* (*)(Style*, int)>(kStyle)(&bold, 1);
    const float big = 1.2f * bold.size;                   // larger than the settings
    if (!bold.font || !(big > 4 && big < 200)) return Fn<void (*)(void*, uint64_t, bool)>(kEnd)(page + 0x8F0, top, open);
    if (open) for (int i = 0; i < n; i++) {
        uint64_t c = cursor(); float y[2]; memcpy(y, &c, 8);
        const float head = big + (i ? 1.1f : 0.7f) * fs;
        p = Pack(width, head); dummy(&p);
        const float where[2] = {left, y[1] + head - 0.25f * fs - big};
        Fn<void (*)(void*, void*, float, const float*, uint32_t, const char*, const char*, float, const void*)>(kAddText)(dl, bold.font, big, where, bold.color, mods[i]->name, nullptr, 0, nullptr);
        p = Pack(y[0], y[1] + head); set(&p);
        for (int r = 0; r < mods[i]->count; r++) {        // a row as the page draws its fixed bindings
            const Row& row = mods[i]->rows[r];
            const char* const key = keys_of[i][r];
            c = cursor(); memcpy(y, &c, 8);
            const float need = Fn<float (*)(const char*, const char*, float)>(kLabelHeight)(row.what, row.when, room), h = need > 2 * fs ? need : 2 * fs;
            p = Pack(width, h); dummy(&p);
            Fn<void (*)(uint64_t, const char*, const char*, float, uint32_t)>(kLabel)(Pack(left, y[1]), row.what, row.when, room, label);
            const float size = Fn<float (*)(int)>(kTextSize)(3);
            Fn<void (*)(void*, float, uint64_t, uint64_t, uint32_t, const char*)>(kKeyText)(dl, size, Pack(keys, y[1] + 0.45f * fs), Pack(keys + 6.6f * fs, y[1] + 1.55f * fs),
                                                                                           key[0] ? ink : label, key[0] ? key : "not set");
            p = Pack(y[0], y[1] + h); set(&p);
        }
    }
    Fn<void (*)(void*, uint64_t, bool)>(kEnd)(page + 0x8F0, top, open);
}

inline void Section(uint8_t* page, const List* l) {
    const Mod* best = &g_me;
    for (uint32_t i = 1; i < l->count; i++) if (l->mods[i]->version > best->version) best = l->mods[i];
    best->draw(page, l);
}
// After a fault: the page splits the same draw list again right after us. Left split, it would lose all it drew so far in this frame
inline void Join(uint8_t* page) {
    __try { if (At<int>(page, 0x6B4) > 1) Fn<void (*)(void*, void*)>(kMerge)(page + 0x6B0, At<void*>(page, 0x408)); }
    __except (EXCEPTION_EXECUTE_HANDLER) {}
}
inline void Guarded(uint8_t* page, const List* l) {
    const uint64_t was = Fn<uint64_t (*)()>(kCursor)();
    __try { Section(page, l); }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true; Join(page); Fn<void (*)(const uint64_t*)>(kSetCursor)(&was); g_ml->Log(g_me.id, "the list of keys on the Controls page failed: off until the next start"); }
}
__declspec(noinline) inline uint64_t OnCursor(uint64_t a, List* l, uint64_t b) {
    if (a == kAskA && b == kAskB) {                       // another of ours collects
        if (l->count < 32) l->mods[l->count++] = &g_me;
        return g_next(a, l, b);
    }
    if (a == kDone && b == kAskB) return g_next(a, l, b);  // do not draw: the compiler turns these calls into jumps, so the return address alone does not tell
    if (g_off || _ReturnAddress() != g_ml->game + kCall + 5) return g_next(kDone, nullptr, kAskB);
    // The first of ours: the game called it itself. The chain is walked once, as without us: another author's hook in it may draw something too
    List all = {sizeof(List), 1, {&g_me}};
    g_next(kAskA, &all, kAskB);
    Guarded((uint8_t*)_AddressOfReturnAddress() + 8, &all);
    return Fn<uint64_t (*)()>(kCursor)();
}
template <int N> bool Start(const MLApi* ml, const char* id, const char* name, const Row (&rows)[N]) {
    if (ml->version < 3 || strcmp(ml->game_id, "8bc760ee0dcf")) return false;
    g_ml = ml;
    g_me = {sizeof(Mod), T7_KEYS_VERSION, id, name, rows, N, &KeyText, &Draw};
    return ml->HookCall(id, kCall, kCursor, (void*)&OnCursor, (void**)&g_next) != 0;      // without it the mod works as before
}
}  // namespace t7keys
