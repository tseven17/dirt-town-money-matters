// The keys of all our mods in one place: a button at the top of the game's page Settings > Controls opens the window "t7 mods" (t7_window.h). Shared by all.
// Each mod hooks the same call of the page and brings only its own keys. In each frame the mod that the game reaches first asks
// the others through that chain of hooks, and the one with the newest version of this file draws for all of them. When no loaded mod of ours has ImGui, there
// is no window: then the page gets a list of the keys instead of the button.
// This file needs nothing but the loader: no ImGui in the mod, no imports, no files, no threads. For the game builds in builds.h.
//
//     static const t7keys::Row kKeys[] = {{"menu key", nullptr, "Open or close the window", ""}};      // the setting of mod.toml, or a fixed text such as "Esc"
//     t7keys::Start(ml, MOD, "Stronger TNT", kKeys);                                                    // once in DllMain, after the check of the game build
//
// All our mods include t7_window.h instead: there the player changes the keys and the settings too.
//
// The same chain lets a mod ask Road Manager where a place is ("Route #3"): FindPlaces(). Nobody needs Road Manager: without it, or with one from before
// this, the answer is null. And it tells a mod which others of ours are loaded and what keys they have: Everyone().
//
// The switch: the player turns each mod off and on in that window. Power() in DllMain, On() at the top of every hook and event: DESIGN.md, "Turning a mod off".
//
// The keys can be buttons of gamepads, wheels, joysticks and button panels too: t7_pads.h. A mod has it by asking with Press or Hold, never with ml->KeyPressed or ml->KeyHeld.
//
// Do not change Row, Mod, List, Table, Place, Places or t7::Palette: older DLLs hold them. New fields go at the end of Mod, read only when size says they are there.
#pragma once
#include <atomic>
#include <intrin.h>
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "modloader.h"
#include "builds.h"
#include "../t7_cost.h"
#include "../t7_lang.h"
#include "../t7_palette.h"
#include "t7_pads.h"
#ifndef T7_KEYS_VERSION
#define T7_KEYS_VERSION 9                                 // raise it with every change to what is drawn. 4: the button and the window. 5: keys and settings are changed there. 6: the switch of each mod. 7: room for more than 32 mods, the search. 8: buttons of gamepads, wheels and panels. 9: other languages
#endif

#define T7_KEYS_PLACES                                    // this file has Places: for the test, which mixes in older ones
#define T7_KEYS_EVERYONE                                  // and Everyone()
#define T7_KEYS_POWER                                     // and the switch
#define T7_KEYS_TABLE                                     // and room for more than 32 mods
#define T7_KEYS_LANG                                      // and its words in other languages
#define T7_KEYS_PADS                                      // and buttons
namespace t7keys {
struct Row { const char *setting, *fixed, *what, *when; };        // what: a few words. when: the small line under it, or ""
struct List;
struct Place { uint32_t size; int road; char words[64]; };       // road: its number on the map, 0: not on one. words: "Route #3", "near Route #3", "at Quarry", "square D6"
struct Places {                                       // given by Road Manager. Only on the game's main thread. false: not known (yet)
    uint32_t size;
    bool (*at)(double x, double z, float reach, Place* out);     // reach: how many meters beside a road still count as on it
    bool (*player)(int player, Place* out);           // where that player is, in a vehicle or on foot
};
// One [[setting]] of mod.toml with how the window shows it. Never written by hand: tools\t7_settings.py makes the table from mod.toml
enum Kind : int { kKey = 1, kSwitch, kSlider, kChoice, kColor, kPick, kOwn };      // kOwn: the mod's own window has it
enum Flag : int { kHost = 1, kRestart = 2, kSession = 4 };                         // the host's counts; works after a restart; from the next session
struct Setting {
    const char *name, *def, *label, *help, *group;         // group: the small heading over it and those after it, or ""
    int kind, flags;
    float low, high, step;                                // of a slider
    const char* form;                                     // how a slider's number looks: "%.0f%%"
    const char* values;                                   // of a choice: value, words, value, words, ... with \n behind each
};
// Lists of things that only the mod knows, such as the machines on the site. Called in the frame, while the list is open. The mod writes the setting itself
struct Picks {
    uint32_t size;
    int (*count)(const char* setting);
    bool (*item)(const char* setting, int i, char* label, int n);      // its name for the player; true: it is picked
    void (*pick)(const char* setting, int i, bool on);
    const char* none;                                     // what stands there while the list is empty
};
struct List;
struct Mod {
    uint32_t size, version;                               // sizeof(Mod) and T7_KEYS_VERSION of the DLL it is in
    const char *id, *name;
    const Row* rows;
    int count;
    int (*key)(int row, char* out, int n);                // the key as it is set now, "" when it is off. In the mod's own DLL
    void (*draw)(uint8_t* page, const List* list);
    const Places* places;                                 // null but for Road Manager. Not there in DLLs from before: ask size, as for all below
    // version 4
    const t7::Palette* palette;                           // null but for Dark Mode
    void (*open)();                                       // null: no button for this mod in the window t7 mods. Called in the frame, only sets a flag
    void (*board)(uint8_t* page, const List* list);       // draws the button on the page. Null: this mod has no ImGui, or its window failed
    const void* offers;                                   // for others of ours, null: small tables of functions, each with its own size
    // version 5
    const Setting* settings;
    int setting_count; uint32_t setting_size;
    const Picks* picks;
    void (*changed)(const char* setting);                 // null, or: the window has written this setting. In the frame
    int in_play;                                          // open() only works while a map is loaded
    // version 6
    int (*power)(int set);                                // the mod's switch. -1: only asked, 0: turn it off, 1: on. Gives how it is set. Null: it has none. In the frame
    const char* (*later)();                               // null, or: a short line about what the switch changes only at the next start of the game or map. It gives null while nothing is open
    // version 8
    uint32_t pads;                                        // 1: this DLL looks for the button in "<setting> button" beside each key. The window offers it only then
    // version 9
    const char* (*say)(const char* english, const char* language);      // a text of its rows or settings in that language ("fr"), or null: it has none. Null in a mod from before, which stays English
};
struct List { uint32_t size, count; const Mod* mods[32]; };
// DLLs from before version 7 know only List and put themselves in its 32 places. Newer ones see by its size that there is more behind it, and use that: DESIGN.md, 2
constexpr int kFirst = 32, kRest = 96, kMostMods = kFirst + kRest;
struct Table : List { uint32_t more, none; const Mod* rest[kRest]; };
static_assert(sizeof(List) == 264 && sizeof(Table) == 1040);
inline Table Empty() { Table t = {}; t.size = sizeof t; return t; }
inline int Number(const List* l) { return (int)(l->count < kFirst ? l->count : kFirst) + (l->size < sizeof(Table) ? 0 : (int)(((const Table*)l)->more < kRest ? ((const Table*)l)->more : kRest)); }      // of the mods in it
inline const Mod* Nth(const List* l, int i) { const int n = (int)(l->count < kFirst ? l->count : kFirst); return i < n ? l->mods[i] : ((const Table*)l)->rest[i - n]; }

constexpr uint64_t kAskA = 0x54374B4559533031, kAskB = 0x9D21C0E7A45B1F63, kDone = kAskA + 1;      // "T7KEYS01": one of ours is asking, not the game
// kCall: the page's call of GetCursorScreenPos right before DEVICES, its first section. Then its functions, then where it keeps its values (from its rsp)
#ifdef T7_STAGING5
constexpr uint32_t kCall = 0x117632C, kCursor = 0x171E090, kSetCursor = 0x171E0B0, kDummy = 0x17AE390, kSplit = 0x177BD10, kChannel = 0x177BEF0, kMerge = 0x177BFE0,
                   kHeading = 0x1166D90, kEnd = 0x1167320, kStyle = 0x120D930, kAddText = 0x178D7B0, kLabelHeight = 0x120E780, kLabel = 0x120E9A0, kTextSize = 0x120DBC0, kKeyText = 0x1166280;
constexpr uint32_t kUnit = 0x608, kWidth = 0x618, kLeft = 0x628, kRoom = 0x62C, kColumn = 0x700, kInk = 0x784, kLabelInk = 0x610, kDrawList = 0x6A8, kSplitter = 0x800, kHeadParts = 0xF10, kEndParts = 0xC20, kImGui = 0x2065CC8;
#else
constexpr uint32_t kCall = 0x12A0FA1, kCursor = 0x1849490, kSetCursor = 0x18494B0, kDummy = 0x18D9790, kSplit = 0x18A7110, kChannel = 0x18A72F0, kMerge = 0x18A73E0,
                   kHeading = 0x12905E0, kEnd = 0x1290B70, kStyle = 0x133BED0, kAddText = 0x18B8BB0, kLabelHeight = 0x133CB80, kLabel = 0x133CDA0, kTextSize = 0x133C160, kKeyText = 0x128FBE0;
constexpr uint32_t kUnit = 0x3B0, kWidth = 0x3C0, kLeft = 0x3D0, kRoom = 0x3D4, kColumn = 0x5B0, kInk = 0x634, kLabelInk = 0x3B8, kDrawList = 0x408, kSplitter = 0x6B0, kHeadParts = 0xC00, kEndParts = 0x8F0, kImGui = 0x22BA728;
#endif
constexpr uint32_t kFolds = kHeadParts + 5 * 8, kLayers = kSplitter + 4, kKeyMods = 0x14C, kTyping = 0xFA;      // kImGui: the game's ImGuiContext*, kKeyMods and kTyping: io.KeyMods and io.WantTextInput in it
using Ask = uint64_t (*)(uint64_t, List*, uint64_t);      // the game's own function takes nothing and leaves these alone

inline const MLApi* g_ml;
inline Mod g_me;
inline Ask g_next;
inline bool g_off;
constexpr int kMostKeys = 512, kKeyRoom = 128;
inline char g_key[kMostKeys][kKeyRoom];                   // all keys of this frame, read before anything is drawn
inline const Mod* g_bad[kMostMods];                              // mods whose keys could not be read: left out until the next start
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
inline int KeyTextOf(const char* id, const Row& r, char* out, int n) {
    if (!r.setting) return snprintf(out, n, "%s", r.fixed);
    out[0] = 0;
    g_ml->KeyName(id, r.setting, out, n);                 // only the first of "- or NumpadMinus"
    char all[256] = "";
    g_ml->Setting(id, r.setting, all, sizeof all);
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
inline int KeyText(int row, char* out, int n) { return KeyTextOf(g_me.id, g_me.rows[row], out, n); }

// ---- the switch
constexpr char kPower[] = "mod on";                       // the setting of every mod that has one, "true" at first. tools/t7_settings.py knows it
inline std::atomic<bool> g_on{true};
// Is this mod on? The first line of every hook and event: if (!t7keys::On()) return g_next(...). One look at a byte. It only changes between two frames,
// never while a hook of the main thread runs. What a hook has lent the game it gives back without asking
inline bool On() { return g_on.load(std::memory_order_relaxed); }
struct PowerState { const char* id; void (*turned)(bool on); const char* (*later)(); bool want = true, file = true; ULONGLONG read; Mod full; };      // file: as the setting was when it was last read
inline PowerState g_power;
inline bool PowerSetting() {
    char v[32] = "";
    g_ml->Setting(g_power.id, kPower, v, sizeof v);
    return _stricmp(v, "false") && _stricmp(v, "off") && _stricmp(v, "no") && strcmp(v, "0");
}
inline int SetPower(int set) {                            // Mod::power. It counts from this mod's next frame on
    if (set >= 0) {
        g_power.want = set != 0;
        if (g_ml->SetSetting(g_power.id, kPower, set ? "true" : "false")) g_power.file = set != 0; else t7lang::Toast(g_ml, Tr("Not saved: the game's folder cannot be written"));
    }
    return g_power.want;
}
// A mod that is off looks to all others, also to older ones, like one that is not there: no keys, no colors, nothing on offer. Only the window knows it
inline void Listed(bool on) {
    const Mod& f = g_power.full;
    g_me.count = on ? f.count : 0; g_me.places = on ? f.places : nullptr; g_me.palette = on ? f.palette : nullptr; g_me.open = on ? f.open : nullptr; g_me.offers = on ? f.offers : nullptr;
}
// Once in DllMain, right after the check of the game build and before anything is hooked: from here on On() is right. turned: puts back what the mod changed (false), or
// starts afresh (true). It is called at the start of a frame, not when the game starts, and before On() turns true. later: see Mod
inline void Power(const MLApi* ml, const char* id, void (*turned)(bool on) = nullptr, const char* (*later)() = nullptr) {
    g_ml = ml; g_power.id = id; g_power.turned = turned; g_power.later = later;
    g_power.want = g_power.file = PowerSetting();
    g_on = g_power.want; t7cost::g_off = !g_power.want;
}
inline void Turned(bool on) {
    if (!g_power.turned) return;
    __try { g_power.turned(on); }
    __except (EXCEPTION_EXECUTE_HANDLER) { g_ml->Log(g_power.id, "fault 0x%08lX while it was switched %s", GetExceptionCode(), on ? "on" : "off"); }
}
inline void Turn() {                                      // the first thing in each frame (Frame() does it)
    if (!g_power.id) return;
    const ULONGLONG now = GetTickCount64();
    if (now - g_power.read >= 1000) { g_power.read = now; const bool is = PowerSetting(); if (is != g_power.file) g_power.want = g_power.file = is; }
    const bool on = g_power.want;
    if (on == On()) return;
    if (on) Turned(true);
    g_on = on; t7cost::g_off = !on;
    if (g_me.id) Listed(on);
    if (!on) Turned(false);
    g_ml->Log(g_power.id, on ? "the player switched it on" : "the player switched it off");
}

// The keys of one mod, by a function in its own DLL. false: it faulted, and only its rows are missing
inline bool Keys(const Mod* m, char (*out)[kKeyRoom]) {
    __try {
        for (int r = 0; r < m->count; r++) { out[r][0] = 0; m->key(r, out[r], kKeyRoom); out[r][kKeyRoom - 1] = 0; const Row& t = m->rows[r]; if (!t.what || !t.when || strlen(t.what) > 300 || strlen(t.when) > 300) return false; }      // read here, before anything is drawn
        return m->name && m->name[0] && strlen(m->name) < 100;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
template <class T> T Has(const Mod* m, T Mod::* field) { return m->size >= (size_t)((const char*)&(m->*field) - (const char*)m) + sizeof(T) ? m->*field : T{}; }      // null when that DLL is older than the field
// The one mod that draws the button and the window: of those that can, the one with the newest file, then the first in the chain. The same for whoever asks
inline const Mod* Owner(const List* list) {
    const Mod* best = nullptr;
    for (int i = 0; i < Number(list); i++) if (const Mod* m = Nth(list, i); Has(m, &Mod::board) && (!best || m->version > best->version)) best = m;
    return best;
}
inline bool Gives(const Mod* m) { return Has(m, &Mod::places) || Has(m, &Mod::palette) || Has(m, &Mod::offers); }      // other mods look for this one
// This mod puts itself in the table of whoever asks
inline void Enter(List* l) {
    if (l->size >= sizeof(Table)) { Table* const t = (Table*)l; if (t->more < kRest) t->rest[t->more++] = &g_me; return; }
    if (l->count < kFirst) { l->mods[l->count++] = &g_me; return; }
    // An older DLL asks and its places are full. It has to see who draws, or there would be two windows, and who has something for others. One of the rest makes room.
    // The order of those that stay is kept: it decides who draws (Owner)
    const Mod* const draws = Owner(l);
    const bool mine = g_me.board && (!draws || g_me.version > draws->version);
    if (!mine && !Gives(&g_me)) return;
    int out = -1;
    for (int i = 0; i < kFirst; i++) if (!Gives(l->mods[i]) && (mine || l->mods[i] != draws)) out = i;
    if (out < 0) { if (!mine) return; out = kFirst - 1; }
    memmove(&l->mods[out], &l->mods[out + 1], (kFirst - 1 - out) * sizeof l->mods[0]);
    l->mods[kFirst - 1] = &g_me;
}
// All mods of the list by name, each with its keys as they are now, in g_key. The number of mods; total: of their keys
struct Shown { const Mod* mod; char (*keys)[kKeyRoom]; int count; };      // count: of these keys. The mod's own can change before the next look
inline int Collect(const List* list, Shown (&out)[kMostMods], int* total) {
    int n = 0; *total = 0;
    for (int i = 0; i < Number(list); i++) {
        const Mod* m = Nth(list, i);
        bool bad = false;
        for (int b = 0; b < g_bads; b++) bad |= g_bad[b] == m;
        if (bad || m->count < 0 || (!m->count && !Has(m, &Mod::settings) && !Has(m, &Mod::power)) || m->count > kMostKeys - *total) continue;
        if (!Keys(m, g_key + *total)) { if (g_bads < kMostMods) g_bad[g_bads++] = m; g_ml->Log(g_me.id, "the keys of one mod could not be read: it is missing in the list of keys until the next start"); continue; }
        int k = n++;
        for (; k && _stricmp(out[k - 1].mod->name, m->name) > 0; k--) out[k] = out[k - 1];
        out[k] = {m, g_key + *total, m->count}; *total += m->count;
    }
    return n;
}
struct Style { void* font; float size; uint32_t color; };   // the game's style 1 is that of its section titles: its bold font, as large as the text of a setting
struct Words { const char* text; size_t size; };          // the two fields of the game's std::string that the heading reads
inline void Draw(uint8_t* page, const List* list) {
    if (const Mod* m = Owner(list)) return m->board(page, list);
    const auto cursor = Fn<uint64_t (*)()>(kCursor);
    const auto set = Fn<void (*)(const uint64_t*)>(kSetCursor), dummy = Fn<void (*)(const uint64_t*)>(kDummy);
    const float fs = At<float>(page, kUnit), width = At<float>(page, kWidth), left = At<float>(page, kLeft) + 1.4f * fs, room = At<float>(page, kRoom), keys = At<float>(page, kColumn);
    const uint32_t ink = At<uint32_t>(page, kInk), label = At<uint32_t>(page, kLabelInk);
    void* const dl = At<void*>(page, kDrawList);
    if (!(fs > 4 && fs < 200 && width > 10 * fs && room > fs) || !dl) return;

    Shown mods[kMostMods]; int total;
    const int n = Collect(list, mods, &total);
    if (!n) return;
    const int theirs = At<int>(At<uint8_t*>(page, kFolds), 8);     // OPEN ALL and FOLD ALL of the page count for this section too
    if (theirs != g_folds_seen) { if (theirs == 0 || theirs == -1) At<int>(g_fold, 8) = theirs; g_folds_seen = theirs; }

    // as the page does it for DEVICES: paper on layer 0, words on layer 1
    const uint64_t top = cursor();
    float at[2]; memcpy(at, &top, 8);
    uint8_t* const layers = page + kSplitter;
    Fn<void (*)(void*, void*, int)>(kSplit)(layers, dl, 2);
    Fn<void (*)(void*, void*, int)>(kChannel)(layers, dl, 1);
    uint64_t p = Pack(at[0], at[1] + 0.1f * fs);
    set(&p);
    void* parts[9]; memcpy(parts, page + kHeadParts, sizeof parts);
    uint8_t focus = 0;
    parts[4] = &focus; parts[5] = g_fold;
    char sum[64]; snprintf(sum, sizeof sum, total == 1 ? "1 key" : n == 1 ? "%d keys" : "%d keys of %d mods", total, n);
    const Words left_words = {sum, strlen(sum)}, right_words = {"", 0};
    const bool open = Fn<bool (*)(void*, int, const char*, const Words*, const Words*)>(kHeading)(parts, 0, "T7 MODS", &left_words, &right_words);
    Style bold = {};
    Fn<void* (*)(Style*, int)>(kStyle)(&bold, 1);
    const float big = 1.2f * bold.size;                   // larger than the settings
    if (!bold.font || !(big > 4 && big < 200)) return Fn<void (*)(void*, uint64_t, bool)>(kEnd)(page + kEndParts, top, open);
    if (open) for (int i = 0; i < n; i++) {
        uint64_t c = cursor(); float y[2]; memcpy(y, &c, 8);
        const float head = big + (i ? 1.1f : 0.7f) * fs;
        p = Pack(width, head); dummy(&p);
        const float where[2] = {left, y[1] + head - 0.25f * fs - big};
        Fn<void (*)(void*, void*, float, const float*, uint32_t, const char*, const char*, float, const void*)>(kAddText)(dl, bold.font, big, where, bold.color, mods[i].mod->name, nullptr, 0, nullptr);
        p = Pack(y[0], y[1] + head); set(&p);
        for (int r = 0; r < mods[i].count; r++) {        // a row as the page draws its fixed bindings
            const Row& row = mods[i].mod->rows[r];
            const char* const key = mods[i].keys[r];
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
    Fn<void (*)(void*, uint64_t, bool)>(kEnd)(page + kEndParts, top, open);
}

inline void Section(uint8_t* page, const List* l) {
    const Mod* best = &g_me;
    for (int i = 0; i < Number(l); i++) if (Nth(l, i)->version > best->version) best = Nth(l, i);
    best->draw(page, l);
}
// After a fault: the page splits the same draw list again right after us. Left split, it would lose all it drew so far in this frame
inline void Join(uint8_t* page) {
    __try { if (At<int>(page, kLayers) > 1) Fn<void (*)(void*, void*)>(kMerge)(page + kSplitter, At<void*>(page, kDrawList)); }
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
        Enter(l);
        return g_next(a, l, b);
    }
    if (a == kDone && b == kAskB) return g_next(a, l, b);  // do not draw: the compiler turns these calls into jumps, so the return address alone does not tell
    if (g_off || _ReturnAddress() != g_ml->game + kCall + 5) return g_next(kDone, nullptr, kAskB);
    // The first of ours: the game called it itself. The chain is walked once, as without us: another author's hook in it may draw something too
    Table all = Empty(); Enter(&all);
    g_next(kAskA, &all, kAskB);
    Guarded((uint8_t*)_AddressOfReturnAddress() + 8, &all);
    return Fn<uint64_t (*)()>(kCursor)();
}
// Who can say where a place is, or null. Only inside the game's Dear ImGui frame (ML_FRAME): the chain ends in GetCursorScreenPos, which needs a window.
// It reads where the game's call goes now, so it reaches all of ours whatever order they were loaded in. The DLLs stay loaded, so the answer may be kept;
// ask again now and then, as a mod can come later
inline const Places* FindPlaces() {
    if (!g_next || g_off) return nullptr;
    __try {
        const uint8_t* const call = g_ml->game + kCall;
        if (*call != 0xE8) return nullptr;
        int32_t to; memcpy(&to, call + 1, 4);
        Table all = Empty();
        ((Ask)(call + 5 + to))(kAskA, &all, kAskB);
        for (int i = 0; i < Number(&all); i++)
            if (const Places* p = Has(Nth(&all, i), &Mod::places); p && p->size >= sizeof(Places)) return p;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {}
    return nullptr;
}
// All of ours that are loaded, this mod too, each with its rows: a mod that wants to know who else has a key asks here and needs no list of the others.
// Inside the frame only, as above. Their rows are in their DLLs: read them guarded.
//
//     t7keys::Table all;
//     if (t7keys::Everyone(&all)) for (int i = 0; i < t7keys::Number(&all); i++) ... t7keys::Nth(&all, i)
//
// With a List, as it was before version 7, 32 at most are in it: those that have something for others, and some of the rest
inline bool AskAll(List* all) {
    if (!g_next || g_off) return false;
    __try {
        const uint8_t* const call = g_ml->game + kCall;
        if (*call != 0xE8) return false;
        int32_t to; memcpy(&to, call + 1, 4);
        ((Ask)(call + 5 + to))(kAskA, all, kAskB);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
inline bool Everyone(Table* all) { *all = Empty(); if (AskAll(all)) return true; *all = Empty(); return false; }
inline bool Everyone(List* all) { *all = {sizeof(List), 0, {}}; if (AskAll(all)) return true; all->count = 0; return false; }
// Dark Mode's colors, or null. As FindPlaces(); a mod with t7_window.h need not ask, Frame() does
inline const t7::Palette* FindPalette() {
    Table all;
    if (Everyone(&all)) __try {
        for (int i = 0; i < Number(&all); i++) if (const t7::Palette* p = Has(Nth(&all, i), &Mod::palette); p && p->size >= sizeof(t7::Palette)) return p;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {}
    return nullptr;
}
// A press of one of our keys, in place of ml->KeyPressed. The loader says "pressed" when a key becomes held with just its own Ctrl and Alt. So when the player lets
// Ctrl of another mod's Ctrl+= go before =, it says that = was pressed. Then Ctrl was down until this question; at a real press it was not.
//
//     static t7keys::Press menu{"menu key"};             // one for each key, for as long as the game runs
//     const bool pressed = menu(ml, MOD);                // in every step or frame, also while the press would not count
class Press {
public:
    constexpr explicit Press(const char* setting, bool always = false) : setting_(setting), always_(always) {}      // always: also while the mod is off. Only for the window t7 mods
    bool operator()(const MLApi* ml, const char* id) {
        const bool pressed = ml->KeyPressed(id, setting_) != 0;
        bool typing = false;                              // also while the window t7 mods waits for a new key
        const uint32_t down = Down(ml, &typing), other = down | was_;
        was_ = down;
        const bool button = pads::Ask(ml, id, setting_, pad_);      // on a gamepad, wheel or panel
        if (typing || (!always_ && !On())) return false;
        if (button) return true;
        if (!pressed || !other) return pressed;
        char keys[256] = "";                              // Ctrl or Alt of our own key may be down
        ml->Setting(id, setting_, keys, sizeof keys);
        _strlwr_s(keys);
        return !(other & ~((strstr(keys, "ctrl") || strstr(keys, "control") ? kCtrl : 0) | (strstr(keys, "alt") ? kAlt : 0)));
    }
    static bool Typing(const MLApi* ml) { bool typing = false; Down(ml, &typing); return typing; }
private:
    static constexpr uint32_t kCtrl = 1 << 12, kAlt = 1 << 14;      // as Dear ImGui has them
    static uint32_t Down(const MLApi* ml, bool* typing) {               // as of the last picture, from the game's Dear ImGui: works in ML_TICK too, and in a mod without ImGui
        __try { const uint8_t* const ui = *(const uint8_t* const*)(ml->game + kImGui); if (!ui) return 0; *typing = ui[kTyping] == 1; return *(const uint32_t*)(ui + kKeyMods) & (kCtrl | kAlt); }
        __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    }
    const char* setting_;
    uint32_t was_ = 0;
    bool always_;
    pads::Bound pad_ = {};
};
// A key that is held, in place of ml->KeyHeld: true while it or its button is down. Ask in every step or frame too, before the other conditions
//
//     static t7keys::Hold talk{"talk key"};
//     const bool down = talk(ml, MOD);
class Hold {
public:
    constexpr explicit Hold(const char* setting) : setting_(setting) {}
    bool operator()(const MLApi* ml, const char* id) {
        const bool key = ml->KeyHeld(id, setting_) != 0;
        pads::Ask(ml, id, setting_, pad_);
        return key || (pad_.down && pad_.free && On() && !Press::Typing(ml));      // free: a switch that was on already at the start holds nothing until it was off once
    }
private:
    const char* setting_;
    pads::Bound pad_ = {};
};
// What a button is called in the player's language. The settings file and the log keep the English words
inline constexpr const char* kCapNames[] = {TrMark("Hat up"), TrMark("Hat right"), TrMark("Hat down"), TrMark("Hat left"), TrMark("D-pad up"), TrMark("D-pad down"), TrMark("D-pad left"), TrMark("D-pad right"), TrMark("Left stick press"), TrMark("Right stick press"),
    TrMark("Touchpad"), TrMark("Cross"), TrMark("Circle"), TrMark("Square"), TrMark("Triangle")}, *kCapNumbers[] = {TrMark("Button %d"), TrMark("Extra button %d"), TrMark("Paddle %d")};
inline const char* CapWords(const pads::Button& b, char* out, int n) {
    const char* const d = strpbrk(b.cap, "0123456789"); const int number = d ? atoi(d) : 0;
    snprintf(out, n, "%s", TrOf(b.cap));                  // A, LB and Start are printed on it and stay
    if (!d || !strcmp(t7lang::g_code, "en")) return out;
    if (b.kind == 'h') { char t[sizeof b.cap]; const char* const end = strchr(d, ' '); snprintf(t, sizeof t, "%.*s%s", int(d - b.cap) - (d > b.cap), b.cap, end ? end : ""); snprintf(out, n, "%s %d", TrOf(t), number); }      // "Hat 2 up"
    else for (const char* f : kCapNumbers) if (size_t(d - b.cap) == strlen(f) - 2 && !strncmp(b.cap, f, d - b.cap)) snprintf(out, n, TrOf(f), number);
    return out;
}
// What a mod shows as its key, in place of ml->KeyName: the key, or the button ("Button 7") when it has no key. "" when it has neither
inline int KeyWords(const MLApi* ml, const char* id, const char* setting, char* out, int n) {
    out[0] = 0; ml->KeyName(id, setting, out, n);
    if (!out[0]) CapWords(pads::Get(ml, id, setting), out, n);
    return (int)strlen(out);
}
inline bool Hook() {
    g_me.pads = 1;
    g_me.say = &t7lang::Say;
    if (g_power.id) { g_me.power = &SetPower; g_me.later = g_power.later; g_power.full = g_me; Listed(On()); }
    return g_ml->HookCall(g_me.id, kCall, kCursor, (void*)&OnCursor, (void**)&g_next) != 0;      // without it the mod works as before
}
template <int N> bool Start(const MLApi* ml, const char* id, const char* name, const Row (&rows)[N], const Places* places = nullptr, const t7::Palette* palette = nullptr, void (*open)() = nullptr, const void* offers = nullptr) {
    if (ml->version < 3 || !t7::MyBuild(ml->game_id)) return false;
    g_ml = ml;
    g_me = {sizeof(Mod), T7_KEYS_VERSION, id, name, rows, N, &KeyText, &Draw, places, palette, open, nullptr, offers};
    return Hook();
}
}  // namespace t7keys
