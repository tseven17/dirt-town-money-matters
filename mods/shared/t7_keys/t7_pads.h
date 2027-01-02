// Buttons of gamepads, wheels, joysticks and button panels for the keys of our mods. Part of t7_keys.h: Press and Hold ask here beside the keyboard.
// The game opens every such device itself and reads it once a frame. We open nothing and need no import: we ask the game's own SDL 3 for the devices it has open and
// whether a button is down, as the game does (public 0x8CFC0, staging5 0x84300). While no key of a mod has a button, nothing is asked but that mod's own setting.
//
// The button of the setting "menu key" stands in the same file as a setting of its own, "menu key button": the loader refuses a key it does not know and would take the
// default instead, and an older version of the mod never looks at that line.
//     0738:2218 3f2a91bc b7 Button 8|Side Panel Control Deck        maker:product, which of them (from its place, * when there were two alike), the button, its words
// Only on the game's main thread, in a step or frame.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include "modloader.h"
#ifndef T7_PADS_CLOCK
#define T7_PADS_CLOCK GetTickCount64                       // the test has its own
#endif

namespace t7keys::pads {
// SDL's public functions in dirttown.exe, each a jump through SDL's own table ("48 FF 25"). check_pads.py proves them
#ifdef T7_STAGING5
constexpr uint32_t kAll = 0x130C060, kFree = 0x130E950, kOpened = 0x130BEA0, kVendor = 0x130C050, kProduct = 0x130BFD0, kPath = 0x130BF80, kName = 0x130BF60, kType = 0x130C030, kIsPad = 0x130CDB0,
                   kPad = 0x130BB00, kPadButton = 0x130BAA0, kPadLabel = 0x130BAC0, kButtons = 0x130C230, kHats = 0x130C240, kButton = 0x130BE70, kHat = 0x130BF30, kFocus = 0x130C0A0;
#else
constexpr uint32_t kAll = 0x1437480, kFree = 0x1439D70, kOpened = 0x14372C0, kVendor = 0x1437470, kProduct = 0x14373F0, kPath = 0x14373A0, kName = 0x1437380, kType = 0x1437450, kIsPad = 0x14381D0,
                   kPad = 0x1436F20, kPadButton = 0x1436EC0, kPadLabel = 0x1436EE0, kButtons = 0x1437650, kHats = 0x1437660, kButton = 0x1437290, kHat = 0x1437350, kFocus = 0x14374C0;
#endif
constexpr int kMost = 16, kMostButtons = 256, kMostHats = 8, kPadButtons = 26;      // devices at once, and of each
constexpr ULONGLONG kLook = 1000, kRead = 500, kSettle = 300;      // ms: how often we look for devices, and read the setting; how long after a change a button that is down is no press

struct Button {                                           // what a key is set to. kind: 0 none, 'b' button, 'h' hat, 'g' button of a gamepad by its place ("A")
    uint16_t vendor, product; uint32_t path;
    bool twin; char kind; int n, way;                     // twin: two alike were there, so only the one in that place counts. way: of a hat, 1 up, 2 right, 4 down, 8 left
    char cap[20], name[44];
};
struct Device { uint32_t id, path; uint16_t vendor, product; int type, buttons, hats; bool pad; char name[44]; };
struct Seen { uint32_t id; ULONGLONG since; uint8_t down[(kMostButtons + kPadButtons + 4 * kMostHats + 7) / 8]; };      // for the window, while it waits for a button
struct State { uint8_t* game; int ready; Device list[kMost]; int n; ULONGLONG looked; Seen seen[kMost]; };      // ready: 0 not looked, 1 yes, -1 this is not the code we know, or it faulted
inline State g;

template <class F> F Sdl(uint32_t rva) { return (F)(g.game + rva); }
inline bool Ready(const MLApi* ml) {
    if (g.ready) return g.ready > 0;
    g.game = ml->game; g.ready = -1;
    __try {
        for (const uint32_t f : {kAll, kFree, kOpened, kVendor, kProduct, kPath, kName, kType, kIsPad, kPad, kPadButton, kPadLabel, kButtons, kHats, kButton, kHat, kFocus}) if (memcmp(g.game + f, "\x48\xFF\x25", 3)) return false;
        g.ready = 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return g.ready > 0;
}
inline void Clean(const char* s, char* out, int n) {      // a name as it can stand in the settings file: no # and |, whole UTF-8 letters
    int k = 0;
    for (; s && *s; s++) {
        const uint8_t c = (uint8_t)*s; const int len = c < 0x80 ? 1 : c < 0xC0 ? 0 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        if (!len || c < 32 || c == '#' || c == '|' || c == 127 || (c == ' ' && (!k || out[k - 1] == ' '))) continue;
        if (k + len >= n) break;
        int i = 1; while (i < len && ((uint8_t)s[i] & 0xC0) == 0x80) i++;
        if (i < len) continue;
        memcpy(out + k, s, len); k += len; s += len - 1;
    }
    while (k && out[k - 1] == ' ') k--;
    out[k] = 0;
}
inline uint32_t Hash(const char* s) { uint32_t h = 2166136261u; for (; s && *s; s++) h = (h ^ (uint8_t)*s) * 16777619u; return h; }
inline void LookNow() {                                   // which devices are there
    int count = 0; g.n = 0;
    uint32_t* const ids = Sdl<uint32_t* (*)(int*)>(kAll)(&count);
    if (!ids) return;
    for (int i = 0; i < count && g.n < kMost; i++) {
        Device& d = g.list[g.n++]; d = {}; d.id = ids[i];
        d.vendor = Sdl<uint16_t (*)(uint32_t)>(kVendor)(d.id); d.product = Sdl<uint16_t (*)(uint32_t)>(kProduct)(d.id); d.path = Hash(Sdl<const char* (*)(uint32_t)>(kPath)(d.id));
        d.type = Sdl<int (*)(uint32_t)>(kType)(d.id); d.pad = Sdl<bool (*)(uint32_t)>(kIsPad)(d.id);
        Clean(Sdl<const char* (*)(uint32_t)>(kName)(d.id), d.name, sizeof d.name);
        if (!d.name[0]) snprintf(d.name, sizeof d.name, "Device %04x:%04x", d.vendor, d.product);
        if (void* const j = Sdl<void* (*)(uint32_t)>(kOpened)(d.id)) {      // null: the game has it switched off
            d.buttons = Sdl<int (*)(void*)>(kButtons)(j); d.hats = Sdl<int (*)(void*)>(kHats)(j);
            d.buttons = d.buttons < 0 ? 0 : d.buttons > kMostButtons ? kMostButtons : d.buttons; d.hats = d.hats < 0 ? 0 : d.hats > kMostHats ? kMostHats : d.hats;
        }
    }
    Sdl<void (*)(void*)>(kFree)(ids);
}
inline void Look(ULONGLONG now, ULONGLONG every) { if (!g.looked || now - g.looked >= every) { g.looked = now ? now : 1; LookNow(); } }
// The device of a button: the one in that place, or the only one of its kind when it was plugged in somewhere else. With two alike nobody guesses
inline const Device* Find(const Button& b) {
    const Device* only = nullptr; int alike = 0;
    for (int i = 0; i < g.n; i++) if (const Device& d = g.list[i]; d.vendor == b.vendor && d.product == b.product) { if (d.path == b.path) return &d; only = &d; alike++; }
    return alike == 1 && !b.twin ? only : nullptr;
}
inline bool IsDown(const Device& d, char kind, int n, int way) {
    void* const j = Sdl<void* (*)(uint32_t)>(kOpened)(d.id);      // asked each time: it may just have been unplugged
    if (!j || n < 0) return false;
    if (kind == 'b') return n < d.buttons && Sdl<bool (*)(void*, int)>(kButton)(j, n);
    if (kind == 'h') return n < d.hats && (Sdl<uint8_t (*)(void*, int)>(kHat)(j, n) & way) != 0;
    void* const p = kind == 'g' && n < kPadButtons && d.pad ? Sdl<void* (*)(uint32_t)>(kPad)(d.id) : nullptr;
    return p && Sdl<bool (*)(void*, int)>(kPadButton)(p, n);
}

// ---- the setting
inline void NameOf(const char* setting, char* out, int n) { snprintf(out, n, "%s button", setting); }
inline void Write(const Button& b, char* out, int n) {
    char what[16];
    if (b.kind == 'h') snprintf(what, sizeof what, "h%d%c", b.n, b.way == 1 ? 'u' : b.way == 2 ? 'r' : b.way == 4 ? 'd' : 'l'); else snprintf(what, sizeof what, "%c%d", b.kind, b.n);
    if (!b.kind) snprintf(out, n, "none"); else snprintf(out, n, "%04x:%04x %08x%s %s %s|%s", b.vendor, b.product, b.path, b.twin ? "*" : "", what, b.cap, b.name);
}
inline Button Read(const char* s) {                       // kind 0 when it is not one of ours
    Button b = {}, none = {}; char* e;
    b.vendor = (uint16_t)strtoul(s, &e, 16); if (e == s || *e != ':') return none;
    s = e + 1; b.product = (uint16_t)strtoul(s, &e, 16); if (e == s || *e != ' ') return none;
    s = e + 1; b.path = (uint32_t)strtoul(s, &e, 16); if (e == s) return none;
    if (*e == '*') { b.twin = true; e++; }
    if (*e != ' ') return none;
    b.kind = e[1]; if (b.kind != 'b' && b.kind != 'h' && b.kind != 'g') return none;
    s = e + 2; if (*s < '0' || *s > '9') return none;
    b.n = (int)strtoul(s, &e, 10); if (b.n >= (b.kind == 'b' ? kMostButtons : b.kind == 'h' ? kMostHats : kPadButtons)) return none;
    if (b.kind == 'h') { b.way = *e == 'u' ? 1 : *e == 'r' ? 2 : *e == 'd' ? 4 : *e == 'l' ? 8 : 0; if (!b.way) return none; e++; }
    if (*e != ' ') return none;
    s = e + 1; const char* const bar = strchr(s, '|'); if (!bar || bar == s) return none;
    char cap[sizeof b.cap]; snprintf(cap, sizeof cap, "%.*s", (int)(bar - s), s); Clean(cap, b.cap, sizeof b.cap); Clean(bar + 1, b.name, sizeof b.name);
    return b.cap[0] ? b : none;
}
inline Button Get(const MLApi* ml, const char* mod, const char* setting) {
    char name[96], v[160] = ""; NameOf(setting, name, sizeof name);
    ml->Setting(mod, name, v, sizeof v);
    return v[0] ? Read(v) : Button{};
}
inline bool Same(const Button& a, const Button& b) { return a.kind && a.kind == b.kind && a.vendor == b.vendor && a.product == b.product && a.n == b.n && a.way == b.way && (a.path == b.path || (!a.twin && !b.twin)); }

// ---- for Press and Hold: one for each key
struct Bound { Button b; ULONGLONG read, asked, calm; uint32_t id; bool was, free, down; };      // free: it was seen up since it was set, calm: until then nothing is a press
inline void AskNow(const MLApi* ml, Bound& s, ULONGLONG now) {
    if (!Ready(ml)) return;
    Look(now, kLook);
    const bool front = Sdl<void* (*)()>(kFocus)() != nullptr;      // another window is in front: SDL lets go of all buttons, and a switch that stays down comes back later
    const Device* const d = front ? Find(s.b) : nullptr;
    if ((d ? d->id : 0) != s.id) { s.id = d ? d->id : 0; s.calm = now + kSettle; }
    s.down = d && IsDown(*d, s.b.kind, s.b.n, s.b.way);
}
inline bool Ask(const MLApi* ml, const char* mod, const char* setting, Bound& s) {      // true: it went down since the last time. s.down && s.free: it is held
    const ULONGLONG now = T7_PADS_CLOCK();
    if (!s.read || now - s.read >= kRead) {
        s.read = now ? now : 1;
        if (const Button b = Get(ml, mod, setting); b.kind != s.b.kind || b.twin != s.b.twin || (b.kind && !(Same(b, s.b) && b.path == s.b.path))) { s.b = b; s.free = false; s.calm = now + kSettle; }
    }
    if (!s.b.kind) return s.down = s.was = false;
    if (now - s.asked > kRead) s.calm = now + kSettle;    // nobody asked for a while
    s.asked = now; s.down = false;
    __try { AskNow(ml, s, now); }
    __except (EXCEPTION_EXECUTE_HANDLER) { g.ready = -1; s.down = false; ml->Log(mod, "fault while reading the buttons of gamepads, wheels and panels: keys only until the next start"); }
    const bool pressed = s.down && !s.was && now >= s.calm;
    s.was = s.down; if (!s.down) s.free = true;
    return pressed;
}

// ---- for the window: the next button that goes down on any device
inline int Bit(char kind, int n, int way) { return kind == 'b' ? n : kind == 'g' ? kMostButtons + n : kMostButtons + kPadButtons + 4 * n + (way == 1 ? 0 : way == 2 ? 1 : way == 4 ? 2 : 3); }
inline void Words(const Device& d, Button& b) {
    static constexpr const char* const names[kPadButtons] = {"A", "B", "X", "Y", "Back", "Guide", "Start", "Left stick press", "Right stick press", "LB", "RB", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "Extra button 1",
        "Paddle 1", "Paddle 2", "Paddle 3", "Paddle 4", "Touchpad", "Extra button 2", "Extra button 3", "Extra button 4", "Extra button 5", "Extra button 6"};
    static constexpr const char* const labels[] = {"", "A", "B", "X", "Y", "Cross", "Circle", "Square", "Triangle"};
    if (b.kind == 'b') snprintf(b.cap, sizeof b.cap, "Button %d", b.n + 1);      // counted from 1, as the game's own page does
    else if (b.kind == 'h') { const char* const way = b.way == 1 ? "up" : b.way == 2 ? "right" : b.way == 4 ? "down" : "left"; if (d.hats > 1) snprintf(b.cap, sizeof b.cap, "Hat %d %s", b.n + 1, way); else snprintf(b.cap, sizeof b.cap, "Hat %s", way); }
    else {
        int label = 0; if (void* const p = b.n < 4 ? Sdl<void* (*)(uint32_t)>(kPad)(d.id) : nullptr) label = Sdl<int (*)(void*, int)>(kPadLabel)(p, b.n);      // what is printed on this one
        snprintf(b.cap, sizeof b.cap, "%s", label > 0 && label < 9 ? labels[label] : names[b.n]);
    }
}
inline bool NextNow(ULONGLONG now, bool start, Button* out, int* type) {
    Look(now, start ? 0 : 500);
    bool found = false; Seen keep[kMost] = {};
    for (int i = 0; i < g.n; i++) {
        const Device& d = g.list[i]; Seen& s = keep[i]; s.id = d.id; s.since = start ? 0 : now;
        const Seen* old = nullptr; for (const Seen& o : g.seen) if (!start && o.id == d.id && d.id) old = &o;
        if (old) s.since = old->since;
        const bool counts = old && now - s.since >= kSettle;      // one that was just plugged in first says which of its switches are on
        const auto look = [&](char kind, int n, int way) {
            if (!IsDown(d, kind, n, way)) return;
            const int bit = Bit(kind, n, way); s.down[bit / 8] |= 1 << bit % 8;
            if (!counts || found || (old->down[bit / 8] >> bit % 8 & 1)) return;
            Button b = {}; b.vendor = d.vendor; b.product = d.product; b.path = d.path; b.kind = kind; b.n = n; b.way = way;
            int place = 1; for (int k = 0; k < g.n; k++) if (const Device& o = g.list[k]; k != i && o.vendor == d.vendor && o.product == d.product) { b.twin = true; place += o.path < d.path || (o.path == d.path && k < i); }
            Words(d, b); char name[64]; if (b.twin) snprintf(name, sizeof name, "%.36s (%d)", d.name, place); else snprintf(name, sizeof name, "%s", d.name);
            Clean(name, b.name, sizeof b.name); *out = b; *type = d.pad ? 1 : d.type; found = true;
        };
        if (d.pad) for (int n = 0; n < kPadButtons; n++) look('g', n, 0);      // first by its name, such as LB
        for (int n = 0; n < d.buttons; n++) look('b', n, 0);
        for (int n = 0; n < d.hats; n++) for (int way = 1; way < 16; way *= 2) look('h', n, way);
    }
    memcpy(g.seen, keep, sizeof keep);
    return found;
}
inline bool Next(const MLApi* ml, bool start, Button* out, int* type) {      // start: what is down now does not count
    if (!Ready(ml)) return false;
    __try { return NextNow(T7_PADS_CLOCK(), start, out, type); }
    __except (EXCEPTION_EXECUTE_HANDLER) { g.ready = -1; return false; }
}
inline bool There(const MLApi* ml, const Button& b) {     // is its device plugged in
    if (!b.kind || !Ready(ml)) return false;
    __try { Look(T7_PADS_CLOCK(), kLook); return Find(b) != nullptr; } __except (EXCEPTION_EXECUTE_HANDLER) { g.ready = -1; return false; }
}
}  // namespace t7keys::pads
