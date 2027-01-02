// The window "t7 mods" with the keys and settings of all our loaded mods, and the button for it at the top of the game's page Settings > Controls. Every mod of
// ours has it (t7_keys.h says how the mods find each other), so that nobody has to open a file to change something:
//
//     #include "../../shared/t7_keys/t7_window.h"
//     #include "t7_settings.h"                                 // kSettings, made from mod.toml by tools\t7_settings.py
//     t7keys::StartWindow(ml, MOD, "Stronger TNT", kKeys, kSettings, {.open = &OpenMyWindow, .in_play = true});      // once in DllMain, after the check of the build
//     static void OnFrame(uintptr_t site) { t7keys::Frame(site); ...      // the first line, before any way out: in the main menu too. Then paper::Begin has been called
//
// The window writes with SetSetting, so a mod only has to read its settings again: once a second, or at once with {.changed = &f}. Lists of machines: {.picks = &p}.
// The switch of each mod is in its head; Frame() turns the mod off and on (Power() in t7_keys.h), so it runs in a mod that is off too.
// A search line at the top finds a mod by its name, a key or the words of a key or setting. One mod draws for all (Owner). When its window faults, the next one takes over. The window's own key is one line for all mods, mod_configs\t7_mods.ini.
#pragma once
#include <cfloat>
#include <initializer_list>
#include "t7_keys.h"
#include "../t7_look.h"
#include "t7_window_words.h"                            // this window's own words in other languages, made by tools\t7_lang.py from lang\*.toml
#pragma comment(lib, "user32.lib")                         // MapVirtualKeyW: what is printed on a key

namespace t7keys {
constexpr char kFile[] = "t7_mods", kOwnKey[] = "hotkeys window", kOwnDefault[] = "Ctrl+`";      // free in the game, the loader, our mods: DESIGN.md. tools/our_mods.py reads this line
constexpr char kOwnName[] = "This window";                
constexpr float kPartW = 400, kGap = 22, kPad = 14;      // one column, between two, the edge. At scale 1
constexpr int kMostSettings = 128, kMostPicks = 200, kFindFrom = 8;      // so many mods have a search line
struct Window {
    bool open, freed, broken, guest, play;
    ULONGLONG asked;                                      // when the others were last asked
    const Mod* owner;
    Table all;
    Shown mods[kMostMods + 1]; int n, total;
    char find[64]; int show[kMostMods + 1], shown;        // what is searched for, and which mods are left then
    char found[64]; int wipe; bool top; ImGuiID field;    // found: as find was when it was last looked for. wipe: empty it in the next frames. top: back to the start of the list
    char key[64];
    ImGuiErrorRecoveryState recover;
    const Mod* unfold;                                    // whose settings show
    char value[kMostSettings][256];                       // as they are now, of that mod
    const Setting* inside;                                // whose list of machines or colors shows
    const Mod* edit; int row, cap; bool more;             // the key that is being changed; cap 2: its button on a gamepad, wheel or panel; more: a second key for it
    bool listens; char devices[400];                      // waiting for a button too, and which devices there are
    pads::Button button[kMostKeys]; bool there[kMostKeys];      // of each key, by its place in g_key. there: its device is plugged in
    ImGuiKey held; ULONGLONG quiet;                       // the key just pressed: until it is let go no mod and not the game may act on it
    const Mod* said_mod; int said_row; char said[320];    // a word about the key just set
    int drag; float to;                                   // the slider in hand: its number + 1, 0: none
    ULONGLONG sure;                                       // the button for all defaults was pressed once
    const char *rival[kMostKeys], *button_rival[kMostKeys];      // for each key: the other mod that has it too, or its button
    struct { const Mod* mod; int row; } warned[32]; int warnings;      // where such a line has shown: its place stays free when the other mod is switched off, or the switch under the mouse would move
    int parts, cut[4], cut_n, cut_room; float keep, tall; // the columns and where they split, how high the list is at least: all stay while it is open, so that a switch moves no other switch away
    int again;                                            // a mod was switched: it follows in its own next frame, so look again in the next few
    char code[16];                                        // the language it was laid out in
};
inline Window g_window;                                  // all zero at the start: one other value here would put the whole 42 KB into every DLL

inline void Show(bool on) {
    Window& w = g_window;
    w.open = on; w.asked = 0; w.edit = nullptr; w.inside = nullptr; w.said_mod = nullptr; w.drag = 0; w.sure = 0;
    w.parts = 0; w.keep = 0; w.warnings = 0; w.find[0] = w.found[0] = 0; w.wipe = 0; w.top = true;
    if (w.freed != on) { w.freed = on; g_ml->FreeMouse(kFile, on); }
}
inline void Call(void (*open)()) { __try { open(); } __except (EXCEPTION_EXECUTE_HANDLER) {} }
inline const Setting* SettingAt(const Mod* m, int i) {
    const Setting* const s = Has(m, &Mod::settings);
    const uint32_t size = Has(m, &Mod::setting_size);
    return s && size >= sizeof(Setting) && i >= 0 && i < Has(m, &Mod::setting_count) && i < kMostSettings ? (const Setting*)((const char*)s + i * size) : nullptr;
}
inline const Setting* SettingOf(const Mod* m, const char* name) { for (int i = 0; const Setting* s = SettingAt(m, i); i++) if (name && !strcmp(s->name, name)) return s; return nullptr; }
inline bool Plain(const Mod* m, const Setting* s) { return s->kind != kOwn && s->kind != kKey && !(Has(m, &Mod::power) && !strcmp(s->name, kPower)); }      // it has a line in the list: the switch is in the head
inline int Count(const Mod* m, bool own) { int n = 0; for (int i = 0; const Setting* s = SettingAt(m, i); i++) n += own ? s->kind == kOwn : Plain(m, s); return n; }
// The switch of a mod, code of its own DLL. set: -1 only asks. A mod without one is on
inline bool Switch(const Mod* m, int set = -1) { int (*const f)(int) = Has(m, &Mod::power); if (!f) return true; __try { return f(set) != 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return true; } }
// A text of a mod in the player's language: its own DLL has the words (Mod::say). A mod from before, or without that language, stays English
inline const char* Ask8(const char* (*f)(const char*, const char*), const char* en) { __try { const char* const t = f(en, t7lang::g_code); return t && t[0] && strlen(t) < 900 ? t : nullptr; } __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; } }
inline const char* Its(const Mod* m, const char* en) {
    if (!en || !en[0] || !strcmp(t7lang::g_code, "en")) return en;
    if (const auto f = Has(m, &Mod::say)) if (const char* const t = Ask8(f, en)) return t;
    return m->id == kFile ? TrOf(en) : en;
}
inline const char* NameOf(const Mod* m) { return m->id == kFile ? Tr(kOwnName) : m->name; }      // the names of mods stay English
inline const char* Later(const Mod* m) { const char* (*const f)() = Has(m, &Mod::later); if (!f) return nullptr; __try { const char* const t = f(); return t && t[0] && strlen(t) < 200 ? t : nullptr; } __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; } }

// ---- changing
inline void Put(const Mod* m, const char* name, const char* value) {
    if (!g_ml->SetSetting(m->id, name, value)) { t7lang::Toast(g_ml, Tr("Not saved: the game's folder cannot be written")); return; }
    if (void (*const f)(const char*) = Has(m, &Mod::changed)) { __try { f(name); } __except (EXCEPTION_EXECUTE_HANDLER) {} }
    g_window.asked = 0;
}
inline bool Same(const char* a, const char* b) { return !_stricmp(a, b); }
inline bool Yes(const char* v) { return Same(v, "true") || Same(v, "on") || Same(v, "yes") || Same(v, "1"); }
struct Tokens { char t[4][64]; int n; };                  // "Up or O"
inline Tokens Split(const char* s) {
    Tokens o = {};
    while (o.n < 4) {
        const char* e = s; while (*e && _strnicmp(e, " or ", 4)) e++;
        const char *a = s, *b = e; while (a < b && *a == ' ') a++; while (b > a && b[-1] == ' ') b--;
        if (b > a) { snprintf(o.t[o.n], sizeof o.t[0], "%.*s", (int)(b - a), a); if (!Same(o.t[o.n], "none")) o.n++; else o.t[o.n][0] = 0; }
        if (!*e) break;
        s = e + 4;
    }
    return o;
}
inline const char* BareOf(const char* key) { size_t n; return Bare(key, strlen(key), &n); }
inline bool Family(const Tokens& t) { if (t.n < 2) return false; for (int i = 1; i < t.n; i++) if (!Same(BareOf(t.t[0]), BareOf(t.t[i]))) return false; return true; }      // one key that also counts with Ctrl or Alt
inline int CapAt(const Tokens& t, int cap) { if (!cap) return 0; for (int i = 1; i < t.n; i++) if (!Same(BareOf(t.t[0]), BareOf(t.t[i]))) return i; return -1; }      // KeyText shows two keys at most
inline void Join(const Tokens& t, char* out, int n) { out[0] = 0; for (int i = 0; i < t.n; i++) { const size_t at = strlen(out); snprintf(out + at, n - at, "%s%s", i ? " or " : "", t.t[i]); } if (!t.n) snprintf(out, n, "none"); }

// The keys beside the letters: Dear ImGui calls them by their place on an American keyboard, the loader by Windows' virtual key, which sits elsewhere on others
struct Sign { char name; uint8_t vk, scan; ImGuiKey key; };
inline constexpr Sign kSigns[] = {{';', 0xBA, 0x27, ImGuiKey_Semicolon}, {'/', 0xBF, 0x35, ImGuiKey_Slash}, {'`', 0xC0, 0x29, ImGuiKey_GraveAccent}, {'[', 0xDB, 0x1A, ImGuiKey_LeftBracket}, {'\\', 0xDC, 0x2B, ImGuiKey_Backslash},
                                  {']', 0xDD, 0x1B, ImGuiKey_RightBracket}, {'\'', 0xDE, 0x28, ImGuiKey_Apostrophe}, {',', 0xBC, 0x33, ImGuiKey_Comma}, {'.', 0xBE, 0x34, ImGuiKey_Period}, {'-', 0xBD, 0x0C, ImGuiKey_Minus}, {'=', 0xBB, 0x0D, ImGuiKey_Equal}};
struct Named { ImGuiKey key; const char* name; };         // as the loader calls them
inline constexpr Named kNamed[] = {{ImGuiKey_CapsLock, "CapsLock"}, {ImGuiKey_MouseMiddle, "Mouse3"}, {ImGuiKey_MouseX1, "Mouse4"}, {ImGuiKey_MouseX2, "Mouse5"}, {ImGuiKey_Tab, "Tab"}, {ImGuiKey_Space, "Space"}, {ImGuiKey_Enter, "Enter"},
    {ImGuiKey_Backspace, "Backspace"}, {ImGuiKey_Insert, "Insert"}, {ImGuiKey_Delete, "Delete"}, {ImGuiKey_Home, "Home"}, {ImGuiKey_End, "End"}, {ImGuiKey_PageUp, "PageUp"}, {ImGuiKey_PageDown, "PageDown"}, {ImGuiKey_UpArrow, "Up"},
    {ImGuiKey_DownArrow, "Down"}, {ImGuiKey_LeftArrow, "Left"}, {ImGuiKey_RightArrow, "Right"}, {ImGuiKey_Pause, "Pause"}, {ImGuiKey_ScrollLock, "ScrollLock"}, {ImGuiKey_KeypadAdd, "NumpadPlus"}, {ImGuiKey_KeypadSubtract, "NumpadMinus"},
    {ImGuiKey_KeypadMultiply, "NumpadStar"}, {ImGuiKey_KeypadDivide, "NumpadSlash"}, {ImGuiKey_KeypadDecimal, "NumpadDot"}};
inline ImGuiKey Pressed(char* out, int n) {               // the key that went down in this frame, by the loader's name, without Ctrl, Alt and Shift
    const auto down = [](int k) { return ImGui::IsKeyPressed((ImGuiKey)k, false); };
    for (const Named& k : kNamed) if (down(k.key)) { snprintf(out, n, "%s", k.name); return k.key; }
    for (int i = 0; i < 26; i++) if (down(ImGuiKey_A + i)) { snprintf(out, n, "%c", 'A' + i); return (ImGuiKey)(ImGuiKey_A + i); }
    for (int i = 0; i < 10; i++) { if (down(ImGuiKey_0 + i)) { snprintf(out, n, "%d", i); return (ImGuiKey)(ImGuiKey_0 + i); } if (down(ImGuiKey_Keypad0 + i)) { snprintf(out, n, "Numpad%d", i); return (ImGuiKey)(ImGuiKey_Keypad0 + i); } }
    for (int i = 0; i < 24; i++) if (down(ImGuiKey_F1 + i)) { snprintf(out, n, "F%d", i + 1); return (ImGuiKey)(ImGuiKey_F1 + i); }
    for (const Sign& s : kSigns) if (down(s.key)) {
        const UINT vk = MapVirtualKeyW(s.scan, MAPVK_VSC_TO_VK);
        if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) { snprintf(out, n, "%c", (char)vk); return s.key; }
        for (const Sign& t : kSigns) if (t.vk == vk) { snprintf(out, n, "%c", t.name); return s.key; }
    }
    return ImGuiKey_None;
}
// "Ctrl+[" as it is printed on this keyboard
inline void Printed(const char* key, char* out, int n) {
    const size_t len = strlen(key);
    snprintf(out, n, "%s", key);
    if (len >= 4 && !strcmp(key + len - 4, "Caps") && (int)len + 5 < n) strcat_s(out, n, " Lock");
    if (!len || (len > 1 && key[len - 2] != '+') || (int)len + 2 > n) return;
    for (const Sign& s : kSigns) if (s.name == key[len - 1]) {
        const UINT c = MapVirtualKeyW(s.vk, MAPVK_VK_TO_CHAR) & 0xFFFF;      // the top bit: an accent key
        if (c <= 32 || c >= 0x800) return;
        char* const at = out + len - 1;
        if (c < 0x80) { at[0] = (char)c; at[1] = 0; } else { at[0] = (char)(0xC0 | c >> 6); at[1] = (char)(0x80 | (c & 63)); at[2] = 0; }
        return;
    }
}
// The game and its machines hear the bare key, also with Ctrl or Alt held
inline bool GameHas(const char* key) {
    const char* const k = BareOf(key);
    if (!k[1]) return (k[0] >= 'A' && k[0] <= 'Z') || (k[0] >= '1' && k[0] <= '9') || strchr("/,.;'", k[0]);
    for (const char* n : {"Space", "Tab", "Enter", "Backspace", "Up", "Down", "Left", "Right", "F1", "F7", "F8", "F9", "F10"}) if (Same(k, n)) return true;
    return false;
}
// ---- buttons of gamepads, wheels and panels (t7_pads.h)
inline bool Pads(const Mod* m, int row) { return Has(m, &Mod::pads) && m->rows[row].setting; }
inline pads::Button ButtonOf(const Mod* m, int row) { return Pads(m, row) ? pads::Get(g_ml, m->id, m->rows[row].setting) : pads::Button{}; }
inline void PutButton(const Mod* m, int row, const pads::Button& b) {
    char name[96], text[160]; pads::NameOf(m->rows[row].setting, name, sizeof name); pads::Write(b, text, sizeof text);
    if (!g_ml->SetSetting(m->id, name, text)) { t7lang::Toast(g_ml, Tr("Not saved: the game's folder cannot be written")); return; }
    if (void (*const f)(const char*) = Has(m, &Mod::changed)) { __try { f(m->rows[row].setting); } __except (EXCEPTION_EXECUTE_HANDLER) {} }
    g_window.asked = 0;
}
inline void AssignButton(const pads::Button& b, int type) {
    Window& w = g_window; const Mod* const m = w.edit;
    w.edit = nullptr; w.said_mod = m; w.said_row = w.row; w.said[0] = 0;
    PutButton(m, w.row, b);
    g_ml->Log(g_me.id, "%s, %s: %s on %s (%04x:%04x)", m->name, m->rows[w.row].setting, b.cap, b.name, b.vendor, b.product);
    if (type) snprintf(w.said, sizeof w.said, "%s", Tr("The game may use this button too. If both react, pick another one."));      // a gamepad, wheel or stick. A panel says that it is nothing of these
}
inline void Listen() {                                    // in each frame: while a key is being changed the next button counts as well
    Window& w = g_window;
    if (!w.edit || !Pads(w.edit, w.row)) { w.listens = false; return; }
    pads::Button b; int type = 0;
    const bool start = !w.listens, got = pads::Next(g_ml, start, &b, &type); w.listens = true;
    w.devices[0] = 0;
    for (int i = 0; i < pads::g.n; i++) { const size_t at = strlen(w.devices); if (at + 60 > sizeof w.devices) break; snprintf(w.devices + at, sizeof w.devices - at, "%s%s%s", i ? ", " : Tr("Found: "), pads::g.list[i].name, pads::g.list[i].buttons ? "" : Tr(" (off in the game)")); }
    static bool told;                                     // once in the log: what a player can send us when a device does not work
    if (start && !told) { told = true; for (int i = 0; i < pads::g.n; i++) { const pads::Device& d = pads::g.list[i]; g_ml->Log(g_me.id, "device %04x:%04x %s: kind %d%s, %d buttons, %d hats", d.vendor, d.product, d.name, d.type, d.pad ? ", gamepad" : "", d.buttons, d.hats); } if (!pads::g.n) g_ml->Log(g_me.id, pads::g.ready > 0 ? "no gamepad, wheel, joystick or panel found" : "buttons of gamepads, wheels and panels cannot be read here"); }
    if (got) AssignButton(b, type);
}
inline void Save(const Mod* m, int row, const Tokens& t) { char all[256]; Join(t, all, sizeof all); Put(m, m->rows[row].setting, all); }
inline void Assign(const char* key) {                     // the key that was asked for, such as "Ctrl+K"
    Window& w = g_window;
    const Mod* const m = w.edit; const int row = w.row; const char* const name = m->rows[row].setting;
    w.edit = nullptr; w.said_mod = m; w.said_row = row; w.said[0] = 0;
    char shown[64]; Printed(key, shown, sizeof shown);
    for (const char* no : {"Alt+F4", "Alt+Tab", "Ctrl+Alt+Delete", "Alt+Space", "Alt+Enter"}) if (Same(key, no)) { snprintf(w.said, sizeof w.said, Tr("Windows uses %s itself. The key stays as it was."), shown); return; }
    char now[256] = ""; g_ml->Setting(m->id, name, now, sizeof now);
    const Setting* const s = SettingOf(m, name);
    Tokens t = Split(now), def = Split(s ? s->def : now);
    if (Family(def)) {                                    // the talk key: it goes on counting with Ctrl and Alt
        t = def; key = BareOf(key);
        for (int i = 0; i < t.n; i++) { char with[64]; snprintf(with, sizeof with, "%.*s%s", (int)(BareOf(def.t[i]) - def.t[i]), def.t[i], key); snprintf(t.t[i], sizeof t.t[0], "%s", with); }
    } else {
        const int at = w.more ? t.n : CapAt(t, w.cap);
        const int i = at < 0 || at > 3 ? 0 : at;
        for (int j = 0; j < t.n; j++) if (j != i && Same(t.t[j], key)) return;      // it has that one already
        snprintf(t.t[i], sizeof t.t[0], "%s", key); if (i >= t.n) t.n = i + 1;
    }
    Save(m, row, t);
    char other[64] = "", chip[64] = ""; g_ml->KeyName(m->id, name, chip, sizeof chip);
    g_ml->KeyName("mod_loader", "spawner menu", other, sizeof other);
    if (other[0] && Same(other, key)) snprintf(w.said, sizeof w.said, Tr("The mod loader opens its own menu with %s. Better pick another key."), shown);
    else if (Same(BareOf(key), "F12")) snprintf(w.said, sizeof w.said, "%s", Tr("Steam takes a screenshot with F12. Better pick another key."));
    else if (GameHas(key)) snprintf(w.said, sizeof w.said, Tr("The game or a machine may use %s too. If both react, pick another key."), BareOf(shown));
}
inline void Remove() {
    Window& w = g_window; const Mod* const m = w.edit;
    char now[256] = ""; g_ml->Setting(m->id, m->rows[w.row].setting, now, sizeof now);
    Tokens t = Split(now);
    if (Family(t) || w.more) t.n = 0;
    else { const int i = CapAt(t, w.cap); if (i >= 0 && i < t.n) { for (int j = i; j + 1 < t.n; j++) memcpy(t.t[j], t.t[j + 1], sizeof t.t[0]); t.n--; } }
    Save(m, w.row, t); w.edit = nullptr; w.said_mod = nullptr;
}

// ---- drawing. Every part measures without dl and draws with it
struct Spot { ImVec2 a, b; };
// The keys of a row as caps, from the right edge; "A / B" are two. Gives the left end
inline float Caps(ImDrawList* dl, float right, float y, const char* keys, float most, Spot* spot = nullptr) {
    if (spot) spot[0] = spot[1] = {};
    if (!keys[0]) {
        dark::Font f(dark::fLabel, dark::kSmall);
        const char* const no = Tr("no key"); const ImVec2 t = ImGui::CalcTextSize(no);
        if (dl) dl->AddText(ImVec2(right - t.x, y), dark::kOff, no);
        if (spot) spot[0] = {ImVec2(right - t.x, y), ImVec2(right, y + t.y)};
        return right - t.x;
    }
    struct { char text[kKeyRoom]; } part[4]; int n = 0;
    for (const char* s = keys; s && n < 4; n++) {
        const char* const e = n < 3 ? strstr(s, " / ") : nullptr;
        char one[kKeyRoom]; snprintf(one, sizeof one, "%.*s", e ? (int)(e - s) : (int)strlen(s), s);
        Printed(one, part[n].text, sizeof part[n].text);
        s = e ? e + 3 : nullptr;
    }
    const float gap = std::floor(4 * dark::S());
    float size = dark::kSmall, all = 0;
    for (;; size -= 1) { all = -gap; for (int i = 0; i < n; i++) all += dark::Cap(nullptr, 0, 0, part[i].text, size) + gap; if (all <= most || size <= 7) break; }      // long keys get smaller
    float x = right - (all < most ? all : most), h; { dark::Font f(dark::fBold, size); h = ImGui::GetFontSize(); }
    const float left = x;
    for (int i = 0; i < n; i++) { const float w = dark::Cap(dl, x, y, part[i].text, size); if (spot && i < 2) spot[i] = {ImVec2(x, y), ImVec2(x + w, y + h)}; x += w + gap; }
    return left;
}
inline void Help(const char* t) {                         // a tip of more than one line
    if (!t || !t[0] || !ImGui::BeginTooltip()) return;
    dark::Own();
    dark::Font f(dark::fLabel, dark::kSmall);
    ImGui::PushTextWrapPos(300 * dark::S()); ImGui::TextUnformatted(t); ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
}
inline float Words(ImDrawList* dl, float x, float y, float room, const char* t, float size, ImU32 c) {      // gives its height
    dark::Font f(dark::fLabel, size);
    if (dl) dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(x, y), c, t, nullptr, room);
    return ImGui::CalcTextSize(t, nullptr, false, room).y;
}
inline bool Hit(const char* id, ImVec2 a, ImVec2 b) { ImGui::SetCursorScreenPos(a); return ImGui::InvisibleButton(id, ImVec2(b.x - a.x > 1 ? b.x - a.x : 1, b.y - a.y > 1 ? b.y - a.y : 1)); }
inline void Arrow(ImDrawList* dl, float x, float y, float r, int way, ImU32 c) {      // 0 right, 1 down, 2 left
    if (way == 1) dl->AddTriangleFilled(ImVec2(x - r, y - r * 0.55f), ImVec2(x + r, y - r * 0.55f), ImVec2(x, y + r * 0.7f), c);
    else if (way == 0) dl->AddTriangleFilled(ImVec2(x - r * 0.55f, y - r), ImVec2(x + r * 0.7f, y), ImVec2(x - r * 0.55f, y + r), c);
    else dl->AddTriangleFilled(ImVec2(x + r * 0.55f, y - r), ImVec2(x - r * 0.7f, y), ImVec2(x + r * 0.55f, y + r), c);
}
inline bool PickSafely(const Picks* p, const char* name, int i, char* label, int n, bool* on, int* count) {      // code of another DLL
    __try { if (count) *count = p->count(name); else *on = p->item(name, i, label, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { if (count) *count = 0; return false; }
}
inline void PickIt(const Picks* p, const char* name, int i, bool on) { __try { p->pick(name, i, on); } __except (EXCEPTION_EXECUTE_HANDLER) {} }
struct Pair { char value[64], words[64]; };
inline bool Next(const char*& s, Pair* p) {               // of a choice: "in rollers\nIn rollers\nalways\n..."
    if (!*s) return false;
    for (char* o : {p->value, p->words}) { const char* e = strchr(s, '\n'); const size_t n = e ? e - s : strlen(s); snprintf(o, 64, "%.*s", (int)n, s); s += n + (e ? 1 : 0); }
    return true;
}
inline float Wide(float least, std::initializer_list<const char*> words, float size, float pad) {      // as wide as the longest of these capitals needs, at least as in English
    const float k = dark::S(); float w = std::floor(least * k); dark::Font f(dark::fBold, size);
    for (const char* t : words) { char up[192]; dark::Upper(t, up, sizeof up); const float n = std::ceil(ImGui::CalcTextSize(up).x + pad * k); if (n > w) w = n; }
    return w;
}
inline float PillW() { const float k = dark::S(); dark::Font f(dark::fBold, 12); const float a = ImGui::CalcTextSize(Tr("On")).x, b = ImGui::CalcTextSize(Tr("Off")).x, w = std::ceil(45 * k + (a > b ? a : b)), least = std::floor(70 * k); return w > least ? w : least; }      // the switch with its longer word
inline float Pill(ImDrawList* dl, float right, float mid, bool on, bool over, bool dead) {      // a switch with its word; gives the left end
    const float k = dark::S(), pw = std::floor(38 * k), ph = std::floor(18 * k); const ImVec2 a(right - pw, mid - std::floor(ph * 0.5f)), b(right, a.y + ph);
    dl->AddRectFilled(a, b, dead ? dark::kPanel : on ? dark::kOrange : over ? dark::kHover : dark::kRaised, ph * 0.5f);
    dl->AddRect(a, b, over ? dark::kOrange : dark::kLine, ph * 0.5f, 0, dark::Px(1));
    dl->AddCircleFilled(ImVec2(on ? b.x - ph * 0.5f : a.x + ph * 0.5f, a.y + ph * 0.5f), ph * 0.5f - 3.5f * k, dead ? dark::kOff : on ? dark::kOnOrange : dark::kInk);
    dark::Font f(dark::fBold, 12); const char* const t = on ? Tr("On") : Tr("Off"); const ImVec2 s = ImGui::CalcTextSize(t);
    dl->AddText(ImVec2(std::floor(a.x - 7 * k - s.x), std::floor(mid - s.y * 0.5f)), dead ? dark::kOff : dark::kMuted, t);
    return std::floor(a.x - 7 * k - s.x);
}
inline float SettingRow(ImDrawList* dl, const Mod* m, int i, ImVec2 at, float width) {      // one setting; gives its height
    Window& w = g_window;
    const Setting& s = *SettingAt(m, i);
    const float k = dark::S(), ctrl = std::floor(158 * k), x0 = std::floor(at.x + 9 * k), right = at.x + width, room = std::floor(right - ctrl - x0 - 10 * k), h = std::floor(22 * k), top = std::floor(at.y + 2 * k), mid = top + std::floor(h * 0.5f);
    const char* const v = w.value[i];
    const bool off = (s.flags & kHost) && w.guest, open = w.inside == &s;
    float down = top + std::floor(2 * k);
    down += Words(dl, x0, down, room, Its(m, s.label), 14.5f, off ? dark::kOff : dark::kInk);
    if (s.flags & (kRestart | kSession)) down += Words(dl, x0, down, room, s.flags & kRestart ? Tr("After a restart of the game") : Tr("From your next session on"), 11.5f, dark::kMuted);
    float bottom = down > top + h ? down : top + h;
    if (dl) {
        ImGui::PushID(i);
        const auto hover = [&] { if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay | ImGuiHoveredFlags_AllowWhenDisabled)) Help(Its(m, s.help)); };
        Hit("##help", ImVec2(x0, at.y), ImVec2(right - ctrl - 6 * k, bottom)); hover();
        if (off) ImGui::BeginDisabled();
        const ImU32 ink = off ? dark::kOff : dark::kInk;
        const auto text = [&](float from, float to, const char* t, float size, ImU32 c) {      // in the middle of from..to, smaller when long
            for (;; size -= 0.5f) { dark::Font f(dark::fBold, size); const ImVec2 b = ImGui::CalcTextSize(t); if (b.x > to - from && size > 9) continue; ImGui::PushClipRect(ImVec2(from, top), ImVec2(to, top + h), true); dl->AddText(ImVec2(std::floor(b.x > to - from ? from : (from + to - b.x) * 0.5f), std::floor(mid - b.y * 0.5f)), c, t); ImGui::PopClipRect(); break; }
        };
        if (s.kind == kSwitch) {
            const bool on = Yes(v);
            if (Hit("##switch", ImVec2(right - ctrl * 0.45f, top), ImVec2(right, top + h))) Put(m, s.name, on ? "false" : "true");
            Pill(dl, right, mid, on, ImGui::IsItemHovered(), off);
        } else if (s.kind == kSlider) {
            char* end; const float now = (float)strtod(v, &end), say = std::floor(56 * k), r = 6 * k, a = right - ctrl + r, b = right - say - r;
            const bool number = end != v;
            Hit("##slider", ImVec2(a - r, top), ImVec2(b + r, top + h));
            const bool act = ImGui::IsItemActive() && !off, over = ImGui::IsItemHovered();
            if (act) {
                float t = (ImGui::GetIO().MousePos.x - a) / (b - a); t = t < 0 ? 0 : t > 1 ? 1 : t;
                float to = s.low + t * (s.high - s.low); if (s.step > 0) to = s.low + std::floor((to - s.low) / s.step + 0.5f) * s.step;
                w.drag = i + 1; w.to = to > s.high ? s.high : to;
            } else if (w.drag == i + 1) { w.drag = 0; if (w.to != now || !number) { char o[32]; snprintf(o, sizeof o, "%.6g", w.to); Put(m, s.name, o); snprintf(w.value[i], sizeof w.value[i], "%s", o); } }
            const float val = act ? w.to : now; float t = s.high > s.low ? (val - s.low) / (s.high - s.low) : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
            const float kx = std::floor(a + (b - a) * t), th = dark::Px(2);
            dl->AddRectFilled(ImVec2(a, mid - th), ImVec2(b, mid + th), dark::kLine, th); dl->AddRectFilled(ImVec2(a, mid - th), ImVec2(kx, mid + th), off ? dark::kOff : dark::kOrange, th);
            if (act || (over && !off)) dl->AddCircleFilled(ImVec2(kx, mid), 8.5f * k, dark::Col(dark::kOrange, 0.35f));
            dl->AddCircleFilled(ImVec2(kx, mid), r, off ? dark::kOff : dark::kInk); if (!off) dl->AddCircleFilled(ImVec2(kx, mid), 2.7f * k, dark::kOrange);
            char o[64]; if (number || act) snprintf(o, sizeof o, Its(m, s.form), val); else snprintf(o, sizeof o, "%s", v);
            text(right - say + 2 * k, right, o, 12.5f, ink);
        } else if (s.kind == kChoice) {
            Pair p, before = {}, after = {}, first = {}, last = {}; int n = 0; bool found = false, next = false; const double num = atof(v); const bool numbers = v[0] >= '0' && v[0] <= '9';
            for (const char* c = s.values; Next(c, &p); n++) {
                if (!n) first = p;
                if (next) { after = p; next = false; }
                if (Same(p.value, v)) { found = next = true; before = last; }
                last = p;
            }
            if (!found && numbers) for (const char* c = s.values; Next(c, &p); ) { if (atof(p.value) < num) before = p; else if (!after.value[0]) after = p; }      // a number that a file had
            const float a = right - ctrl, side = std::floor(26 * k); int go = 0;
            if (Hit("##less", ImVec2(a, top), ImVec2(a + side, top + h))) go = -1; const bool o1 = ImGui::IsItemHovered();
            if (Hit("##more", ImVec2(a + side, top), ImVec2(right, top + h))) go = 1; const bool o2 = ImGui::IsItemHovered();
            const Pair& to = go < 0 ? before.value[0] || numbers ? before : last : after.value[0] || numbers ? after : first;      // words go round, numbers end
            if (go && to.value[0]) Put(m, s.name, to.value);
            dl->AddRectFilled(ImVec2(a, top), ImVec2(right, top + h), off ? dark::kPanel : o1 || o2 ? dark::kHover : dark::kRaised, 4 * k);
            dl->AddRect(ImVec2(a, top), ImVec2(right, top + h), !off && (o1 || o2) ? dark::kOrange : dark::kLine, 4 * k, 0, dark::Px(1));
            Arrow(dl, a + side * 0.5f, mid, 5 * k, 2, off ? dark::kOff : o1 ? dark::kOrange : dark::kInk); Arrow(dl, right - side * 0.5f, mid, 5 * k, 0, off ? dark::kOff : o2 ? dark::kOrange : dark::kInk);
            const char* words = v; Pair q; for (const char* c = s.values; Next(c, &q); ) if (Same(q.value, v)) { words = Its(m, q.words); break; }
            text(a + side, right - side, words, 12.5f, ink);
        } else if (s.kind == kColor) {
            const unsigned c = strtoul(v[0] == '#' ? v + 1 : v, nullptr, 16); const float sw = std::floor(64 * k);
            if (Hit("##color", ImVec2(right - sw, top), ImVec2(right, top + h))) w.inside = open ? nullptr : &s;
            dl->AddRectFilled(ImVec2(right - sw, top), ImVec2(right, top + h), dark::Rgb(c >> 16 & 255, c >> 8 & 255, c & 255), 4 * k);
            dl->AddRect(ImVec2(right - sw, top), ImVec2(right, top + h), ImGui::IsItemHovered() || open ? dark::kOrange : dark::kLine, 4 * k, 0, dark::Px(1));
        } else if (s.kind == kPick) {
            const float bw = Wide(84, {Tr("Choose"), Tr("Done")}, 11.5f, 14);
            ImGui::SetCursorScreenPos(ImVec2(right - bw, top));
            if (dark::Button(open ? Tr("Done") : Tr("Choose"), ImVec2(bw, 0), open, 11.5f, h)) w.inside = open ? nullptr : &s;
        }
        if (off) ImGui::EndDisabled();
        ImGui::PopID();
    }
    if (open && s.kind == kColor) {
        const int across = 12, rows = 4; const float gap = std::floor(3 * k), box = std::floor((right - x0 - gap * (across - 1)) / across), high = std::floor(20 * k);
        bottom += std::floor(5 * k);
        for (int j = 0; dl && j < across * rows; j++) {
            float r, g, b; if (j / across == 3) r = g = b = (j % across) / 11.f; else ImGui::ColorConvertHSVtoRGB((j % across) / 12.f, j / across == 0 ? 0.55f : 0.88f, j / across == 2 ? 0.6f : 0.95f, r, g, b);
            const ImVec2 a(x0 + (j % across) * (box + gap), bottom + (j / across) * (high + gap)), z(a.x + box, a.y + high);
            const int R = int(r * 255 + 0.5f), G = int(g * 255 + 0.5f), B = int(b * 255 + 0.5f); char hex[8]; snprintf(hex, sizeof hex, "%02X%02X%02X", R, G, B);
            ImGui::PushID(1000 + i); ImGui::PushID(j);
            if (Hit("##c", a, z)) Put(m, s.name, hex);
            const bool over = ImGui::IsItemHovered();
            ImGui::PopID(); ImGui::PopID();
            dl->AddRectFilled(a, z, dark::Rgb(R, G, B), 3 * k); if (over || Same(hex, v)) dl->AddRect(a, z, dark::kInk, 3 * k, 0, dark::Px(2));
        }
        bottom += rows * (high + gap);
    } else if (open && s.kind == kPick) {
        const Picks* const p = Has(m, &Mod::picks); int n = 0;
        if (p) PickSafely(p, s.name, 0, nullptr, 0, nullptr, &n);
        n = n < 0 ? 0 : n > kMostPicks ? kMostPicks : n;
        bottom += std::floor(3 * k);
        if (!n) bottom += Words(dl, x0 + 8 * k, bottom, right - x0 - 8 * k, p && p->none ? Its(m, p->none) : Tr("Nothing to pick here now."), 12.5f, dark::kMuted) + 3 * k;
        const float rh = std::floor(21 * k), c = std::floor(14 * k);
        for (int j = 0; j < n; j++, bottom += rh) if (dl && ImGui::IsRectVisible(ImVec2(x0, bottom), ImVec2(right, bottom + rh))) {
            char label[128] = ""; bool on = false;
            if (!PickSafely(p, s.name, j, label, sizeof label, &on, nullptr)) break;
            ImGui::PushID(1000 + i); ImGui::PushID(j);
            if (Hit("##p", ImVec2(x0 + 8 * k, bottom), ImVec2(right, bottom + rh)) && !off) { PickIt(p, s.name, j, !on); w.asked = 0; }
            const bool over = ImGui::IsItemHovered();
            ImGui::PopID(); ImGui::PopID();
            const ImVec2 a(std::floor(x0 + 8 * k), std::floor(bottom + (rh - c) * 0.5f)), z(a.x + c, a.y + c);
            dl->AddRectFilled(a, z, on ? dark::kOrange : over ? dark::kHover : dark::kRaised, 3 * k); dl->AddRect(a, z, over || on ? dark::kOrange : dark::kLine, 3 * k, 0, dark::Px(1));
            if (on) { dl->PathLineTo(ImVec2(a.x + c * 0.22f, a.y + c * 0.52f)); dl->PathLineTo(ImVec2(a.x + c * 0.43f, a.y + c * 0.74f)); dl->PathLineTo(ImVec2(a.x + c * 0.79f, a.y + c * 0.28f)); dl->PathStroke(dark::kOnOrange, 0, 2 * k); }
            ImGui::PushClipRect(ImVec2(z.x, bottom), ImVec2(right, bottom + rh), true); Words(dl, z.x + 7 * k, bottom + 2 * k, 0, label, 13.5f, dark::kInk); ImGui::PopClipRect();
        }
    }
    return std::floor(bottom + 3 * k - at.y);
}
// One mod: its name, its keys, its settings behind a fold. flat: only what always shows, for an even split of the columns
inline float ModPart(int m, ImVec2 at, float width, bool draw, bool flat = false) {
    Window& w = g_window;
    const float k = dark::S(), right = at.x + width, x0 = std::floor(at.x + 9 * k);
    ImDrawList* const dl = draw ? ImGui::GetWindowDrawList() : nullptr;
    const Shown& s = w.mods[m]; const Mod* const mod = s.mod;
    bool on = Switch(mod);
    float y = at.y;
    if (dl) ImGui::PushID(m);
    {
        float high; { dark::Font f(dark::fBold, dark::kLabel); high = ImGui::GetFontSize(); }
        const float mid = y + std::floor(high * 0.5f); float end = right;      // where the name has to end
        if (dl && Has(mod, &Mod::power)) {
            const bool hit = Hit("##power", ImVec2(right - PillW(), y), ImVec2(right, y + high)), over = ImGui::IsItemHovered();
            if (over) dark::Tip(on ? Tr("Turn this mod off") : Tr("Turn this mod on"));
            if (hit) {
                on = Switch(mod, !on);
                w.again = 3; w.keep = w.keep > w.tall ? w.keep : w.tall;
                if (w.edit == mod) w.edit = nullptr;
                if (w.said_mod == mod) w.said_mod = nullptr;
                if (w.unfold == mod) { w.unfold = nullptr; w.inside = nullptr; w.drag = 0; w.sure = 0; }
            }
            Pill(dl, right, mid, on, over, false);
            end = right - PillW() - std::floor(10 * k);
        }
        if (void (*const open)() = Has(mod, &Mod::open); dl && open && on) {
            const bool more = Count(mod, true) > 0, no = Has(mod, &Mod::in_play) && !w.play;
            const char* const says = more ? Tr("Open settings") : Tr("Open"); const float bw = Wide(more ? 104.f : 58.f, {says}, 11.5f, 14), h = std::floor(20 * k);
            ImGui::SetCursorScreenPos(ImVec2(end - bw, y + std::floor((high - h) * 0.5f)));
            if (no) ImGui::BeginDisabled();
            const bool hit = dark::Button(says, ImVec2(bw, 0), false, 11.5f, h);
            if (no) { ImGui::EndDisabled(); if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) dark::Tip(Tr("Only while you play")); }
            if (hit && !no) { Show(false); Call(open); }
            end -= bw + std::floor(8 * k);
        }
        if (dl) for (float size = dark::kLabel; ; size -= 1) {      // a long name beside a button is smaller
            dark::Font f(dark::fBold, size); const char* const name = NameOf(mod); const ImVec2 b = ImGui::CalcTextSize(name);
            if (b.x > end - x0 && size > 10) continue;
            dl->AddRectFilled(ImVec2(at.x, y + 3 * k), ImVec2(at.x + dark::Px(3), y + high - 3 * k), on ? dark::kOrange : dark::kLine, k);
            dl->AddText(ImVec2(x0, std::floor(mid - b.y * 0.5f)), on ? dark::kInk : dark::kOff, name);
            break;
        }
        y += high + std::floor(2 * k);
        if (dl) dl->AddRectFilled(ImVec2(at.x, y), ImVec2(right, y + dark::Px(1)), dark::kRule);
        y += std::floor(4 * k);
    }
    if (const char* const t = Later(mod)) y += Words(dl, x0, y, right - x0, t, 12.5f, dark::kWarn) + std::floor(3 * k);
    for (int r = 0; r < s.count && r < mod->count && on; r++) {      // its number of keys can have changed since the last look
        Row row = mod->rows[r]; row.what = Its(mod, row.what); row.when = Its(mod, row.when); const int all = int(s.keys - g_key) + r;
        const bool edit = !flat && w.edit == mod && w.row == r;
        Spot spot[2];
        const float left = Caps(dl, right, y + std::floor(3 * k), edit && w.more ? "..." : s.keys[r], width * 0.55f, spot), room = std::floor(left - x0 - 10 * k);
        float down = y + std::floor(2 * k), what, when, high;
        { dark::Font f(dark::fLabel, 15); const ImVec2 b = ImGui::CalcTextSize(row.what); what = b.x; high = b.y; }
        { dark::Font f(dark::fLabel, 12); const ImVec2 b = ImGui::CalcTextSize(row.when); when = b.x; high -= b.y; }
        const bool beside = what + 9 * k + when <= room;  // the small words behind the others when there is room, else below
        down += Words(dl, x0, down, room, row.what, 15, dark::kInk);
        if (row.when[0] && !beside) down += Words(dl, x0, down, room, row.when, when > room && when <= room * 1.12f ? 10.5f : 12, dark::kMuted);      // a little too long: smaller, not two lines
        else if (row.when[0]) Words(dl, std::floor(x0 + what + 9 * k), std::floor(y + 2 * k + high * 0.75f), 0, row.when, 12, dark::kMuted);
        if (dl && !row.setting && spot[0].b.x > 0) dl->AddRectFilled(ImVec2(spot[0].a.x - k, spot[0].a.y - 3 * k), ImVec2(right + k, (spot[1].b.y > 0 ? spot[1] : spot[0]).b.y + 5 * k), dark::Col(dark::kPanel, 0.5f));      // a fixed key is paler: it cannot be clicked
        if (dl && row.setting) {
            ImGui::PushID(r);
            for (int c = 0; c < 2; c++) if (spot[c].b.x > 0) {
                const ImVec2 a(spot[c].a.x - 2 * k, spot[c].a.y - 3 * k), b(spot[c].b.x + 2 * k, spot[c].b.y + 4 * k);
                ImGui::PushID(c);
                const bool hit = Hit("##key", a, b), over = ImGui::IsItemHovered(), now = edit && !w.more && w.cap == c;
                ImGui::PopID();
                if (over || now) dl->AddRect(a, b, dark::kOrange, 4 * k, 0, dark::Px(now ? 2.f : 1.f));
                if (over && !edit) dark::Tip(Tr("Click to change"));
                if (hit) { if (now) w.edit = nullptr; else { w.edit = mod; w.row = r; w.cap = c; w.more = false; w.said_mod = nullptr; w.listens = false; } }
            }
            ImGui::PopID();
        }
        const float least = y + std::floor(23 * k);
        y = std::floor((down > least ? down : least) + 3 * k);
        if (const pads::Button& b = w.button[all]; b.kind) {      // its button, on a line of its own: the device, then the button as a cap
            char cap[96]; Spot s2[2]; const float from = Caps(dl, right, y, CapWords(b, cap, sizeof cap), width * 0.5f, s2), end = from - std::floor(7 * k);
            if (dl) {
                char t[160]; snprintf(t, sizeof t, "%s%s", b.name, w.there[all] ? "" : Tr(" (not plugged in)"));
                dark::Font f(dark::fLabel, 12); const ImVec2 z = ImGui::CalcTextSize(t);
                ImGui::PushClipRect(ImVec2(x0, y - 2 * k), ImVec2(end, y + 24 * k), true); dl->AddText(ImVec2(std::floor(z.x > end - x0 ? x0 : end - z.x), std::floor(y + 2 * k)), w.there[all] ? dark::kMuted : dark::kWarn, t); ImGui::PopClipRect();
                const ImVec2 a(s2[0].a.x - 2 * k, s2[0].a.y - 3 * k), c(s2[0].b.x + 2 * k, s2[0].b.y + 4 * k);
                ImGui::PushID(r); const bool hit = Hit("##button", a, c), over = ImGui::IsItemHovered(), now = edit && w.cap == 2; ImGui::PopID();
                if (over || now) dl->AddRect(a, c, dark::kOrange, 4 * k, 0, dark::Px(now ? 2.f : 1.f));
                if (over && !edit) dark::Tip(Tr("Click to change"));
                if (hit) { if (now) w.edit = nullptr; else { w.edit = mod; w.row = r; w.cap = 2; w.more = false; w.said_mod = nullptr; w.listens = false; } }
            }
            y += std::floor(24 * k);
        }
        if (flat) continue;
        if (edit) {
            const Setting* const set = SettingOf(mod, row.setting);
            const float pad = std::floor(8 * k), top = y, bh = std::floor(20 * k); float in = y + std::floor(6 * k);
            const bool both = Pads(mod, r), button = w.cap == 2;
            const char* const say = button ? Tr("Press the new button now. Esc cancels.") : w.more ? Tr("Press the second key now. Esc cancels.") : both ? Tr("Press a key or a button now. Esc cancels.") : Tr("Press the new key now. Esc cancels.");
            const char* const more = !both ? Tr("This mod takes keys of the keyboard only so far.") : w.devices[0] ? w.devices : Tr("No gamepad, wheel, joystick or panel found.");
            const float wide = right - x0 - 2 * pad, mh = Words(nullptr, 0, 0, wide, more, 11.5f, 0) + std::floor(5 * k);
            float th; { dark::Font f(dark::fLabel, 13); th = ImGui::CalcTextSize(say, nullptr, false, right - x0 - 2 * pad).y; }
            const float end = in + th + std::floor(3 * k) + mh + bh + std::floor(7 * k);
            if (dl) {
                dl->AddRectFilled(ImVec2(x0, top), ImVec2(right, end), dark::kRaised, 4 * k); dl->AddRect(ImVec2(x0, top), ImVec2(right, end), dark::kOrange, 4 * k, 0, dark::Px(1));
                Words(dl, x0 + pad, in, right - x0 - 2 * pad, say, 13, dark::kInk); in += th + std::floor(3 * k);
                Words(dl, x0 + pad, in, wide, more, 11.5f, dark::kMuted); in += mh;
                const int keys = !s.keys[r][0] ? 0 : strstr(s.keys[r], " / ") ? 2 : 1;
                struct { const char* t; bool show; } b[3] = {{Tr("Default"), set && set->def[0] && !button}, {button ? Tr("No button") : Tr("No key"), button || keys > 0}, {Tr("Second key"), keys == 1 && !button && !w.more && !(set && Family(Split(set->def)))}};
                float x = x0 + pad; const float bw = std::floor((right - x0 - 2 * pad - 2 * std::floor(6 * k)) / 3);
                for (int j = 0; j < 3; j++) if (b[j].show) {
                    ImGui::SetCursorScreenPos(ImVec2(x, in)); x += bw + std::floor(6 * k);
                    if (!dark::Button(b[j].t, ImVec2(bw, 0), false, 11.5f, bh)) continue;
                    if (j == 0) { w.edit = nullptr; Put(mod, row.setting, set->def); if (w.button[all].kind) PutButton(mod, r, {}); } else if (button) { w.edit = nullptr; PutButton(mod, r, {}); } else if (j == 1) Remove(); else w.more = true;
                }
            }
            y = end + std::floor(4 * k);
        }
        const bool said = w.said_mod == mod && w.said_row == r && w.said[0];
        char also[256] = ""; if (w.rival[all]) snprintf(also, sizeof also, Tr("%s uses this key too."), !strcmp(w.rival[all], kOwnName) ? Tr(kOwnName) : w.rival[all]); else if (w.button_rival[all]) snprintf(also, sizeof also, Tr("%s uses this button too."), !strcmp(w.button_rival[all], kOwnName) ? Tr(kOwnName) : w.button_rival[all]);
        int place = 0; while (place < w.warnings && (w.warned[place].mod != mod || w.warned[place].row != r)) place++;
        if (also[0] && place == w.warnings && place < (int)(sizeof w.warned / sizeof w.warned[0])) w.warned[w.warnings++] = {mod, r};
        if (also[0] || place < w.warnings) y += Words(also[0] ? dl : nullptr, x0, y - std::floor(2 * k), right - x0, also[0] ? also : "x", 12, dark::kRed) + std::floor(2 * k);
        if (said) y += Words(dl, x0, y - std::floor(2 * k), right - x0, w.said, 12, dark::kWarn) + std::floor(2 * k);
    }
    if (const int n = on ? Count(mod, false) : 0) {
        const bool open = !flat && w.unfold == mod; const float h = std::floor(22 * k);
        if (dl) {
            if (Hit("##fold", ImVec2(at.x, y), ImVec2(right, y + h))) { w.unfold = open ? nullptr : mod; w.inside = nullptr; w.drag = 0; w.sure = 0; w.asked = 0; for (auto& v : w.value) v[0] = 0; }
            const bool over = ImGui::IsItemHovered();
            if (over) dl->AddRectFilled(ImVec2(at.x + 4 * k, y), ImVec2(right, y + h), dark::kRaised, 4 * k);
            Arrow(dl, x0 + 5 * k, y + h * 0.5f, 5 * k, open, over || open ? dark::kOrange : dark::kMuted);
            Words(dl, x0 + 16 * k, y + 2 * k, 0, !s.count && n == 1 ? Tr("Setting") : Tr("Settings"), 14, over || open ? dark::kInk : dark::kMuted);
        }
        y += h + std::floor(2 * k);
        if (open) {
            bool host = false; const char* group = "";
            for (int i = 0; const Setting* x = SettingAt(mod, i); i++) host |= (x->flags & kHost) && Plain(mod, x);
            if (host && w.guest) y += Words(dl, x0, y, right - x0, Tr("The gray ones are up to the host of this game."), 12.5f, dark::kWarn) + std::floor(4 * k);
            for (int i = 0; const Setting* x = SettingAt(mod, i); i++) {
                if (!Plain(mod, x)) continue;
                if (strcmp(group, x->group)) {
                    group = x->group; y += std::floor(4 * k);
                    if (group[0]) { char up[160]; dark::Upper(Its(mod, group), up, sizeof up); dark::Font f(dark::fBold, 11.5f); if (dl) dl->AddText(ImVec2(x0, y), dark::kMuted, up); y += ImGui::CalcTextSize(up).y + std::floor(3 * k); }
                }
                y += SettingRow(dl, mod, i, ImVec2(at.x, y), width);
            }
            const float bw = Wide(150, {Tr("Sure? Click again###all"), Tr("Defaults for all###all")}, 11.5f, 14), bh = std::floor(20 * k);
            if (dl) {
                const ULONGLONG now = GetTickCount64(); const bool sure = w.sure && now - w.sure < 4000;
                ImGui::SetCursorScreenPos(ImVec2(right - bw, y + std::floor(3 * k)));
                if (dark::Button(sure ? Tr("Sure? Click again###all") : Tr("Defaults for all###all"), ImVec2(bw, 0), sure, 11.5f, bh)) {
                    if (!sure) w.sure = now;
                    else { w.sure = 0; for (int i = 0; const Setting* x = SettingAt(mod, i); i++) if (Plain(mod, x) && !((x->flags & kHost) && w.guest) && !Same(w.value[i], x->def)) Put(mod, x->name, x->def); }
                }
            }
            y += bh + std::floor(8 * k);
        }
    }
    if (dl) ImGui::PopID();
    return std::floor(y - at.y);
}
inline float Part(int from, int to, ImVec2 at, float width, bool draw) {      // the mods from..to of those that show below each other
    float y = at.y;
    for (int m = from; m < to; m++) { if (m > from) y += std::floor(9 * dark::S()); y += ModPart(g_window.show[m], ImVec2(at.x, y), width, draw); }
    return y - at.y;
}

// ---- the search
inline bool In(const char* s, const char* what, size_t n) { return t7lang::Holds(s, what, n); }
inline bool InIts(const Mod* m, const char* en, const char* what, size_t n) { if (In(en, what, n)) return true; const char* const t = Its(m, en); return t != en && In(t, what, n); }      // a mod is found by the English words too: guides and videos have those
inline bool IsKey(const char* keys, char c) {             // "- / Ctrl+K": one sign means the key itself, or nearly every mod would be found
    for (const char* s = keys; s; ) { const char* const e = strstr(s, " / "); size_t n; const char* const b = Bare(s, e ? (size_t)(e - s) : strlen(s), &n); if (n == 1 && !_strnicmp(b, &c, 1)) return true; s = e ? e + 3 : nullptr; }
    return false;
}
inline int Finds(const Shown& s, const char* what) {      // 1: this mod has every word of it, 2: one of them only in the settings that unfold here
    int r = 1;
    for (const char* p = what; *p; ) {
        while (*p == ' ') p++;
        size_t n = 0; while (p[n] && p[n] != ' ') n++;
        if (!n) break;
        bool is = n == 1 ? !_strnicmp(s.mod->name, p, 1) : In(s.mod->name, p, n) || In(NameOf(s.mod), p, n);
        for (int i = 0; i < s.count && i < s.mod->count && !is; i++) {
            if (n == 1) { is = IsKey(s.keys[i], *p); continue; }
            char shown[kKeyRoom]; Printed(s.keys[i], shown, sizeof shown);
            const pads::Button& b = g_window.button[(s.keys - g_key) + i];
            char cap[96]; is = (b.kind && (In(b.cap, p, n) || In(CapWords(b, cap, sizeof cap), p, n) || In(b.name, p, n))) || InIts(s.mod, s.mod->rows[i].what, p, n) || InIts(s.mod, s.mod->rows[i].when, p, n) || In(s.keys[i], p, n) || In(shown, p, n);
        }
        if (!is && n > 1) for (int i = 0; const Setting* x = SettingAt(s.mod, i); i++) if ((x->kind == kOwn || Plain(s.mod, x)) && (InIts(s.mod, x->label, p, n) || InIts(s.mod, x->group, p, n))) { is = true; if (x->kind != kOwn) r = 2; break; }      // one in the mod's own window: its button is here
        if (!is) return 0;
        p += n;
    }
    return r;
}
inline bool Search() {                                    // which mods show. true: what is searched for has changed
    Window& w = g_window;
    int how = 0;
    w.shown = 0;
    for (int m = 0; m < w.n; m++) if (const int f = Finds(w.mods[m], w.find)) { w.show[w.shown++] = m; how = f; }
    if (!strcmp(w.find, w.found)) return false;
    memcpy(w.found, w.find, sizeof w.found); w.top = true; w.edit = nullptr;
    if (w.shown == 1 && how == 2 && Switch(w.mods[w.show[0]].mod)) { w.unfold = w.mods[w.show[0]].mod; w.inside = nullptr; w.drag = 0; w.sure = 0; for (auto& v : w.value) v[0] = 0; w.asked = 0; }      // it is in its settings: open them
    return true;
}
inline void Columns(float width, int room, float most) {  // how many, and where they are as even as can be, in the order of the names. What is unfolded does not count: nothing jumps
    Window& w = g_window;
    static float to[kMostMods + 2]; const int n = w.shown;
    for (int i = 0; i < n; i++) to[i + 1] = to[i] + ModPart(w.show[i], ImVec2(0, 0), width, false, true) + std::floor(9 * dark::S());
    const auto cut = [&](int parts) {
        float best = FLT_MAX; w.cut[0] = 0; w.cut[1] = w.cut[2] = w.cut[3] = n;
        for (int a = parts > 1 && n > 1 ? 1 : n; a <= n; a++) for (int b = parts > 2 ? a : n; b <= n; b++) {
            const float x = to[a], y = to[b] - to[a], z = to[n] - to[b], t = x > y ? x > z ? x : z : y > z ? y : z;
            if (t < best) { best = t; w.cut[1] = a; w.cut[2] = b; }
        }
        return best;
    };
    if (w.parts && w.parts <= room && w.find[0]) { cut(w.parts); return; }      // a search changes what is in the window, not the window
    w.parts = room > 1 && w.n > 1 ? 2 : 1;
    if (const float high = cut(w.parts); room > 2 && w.n > 2 && high > most) cut(w.parts = 3);      // only when two do not fit on the screen
}
inline void DrawWindow() {
#ifdef T7_KEYS_TEST
    if (T7_KEYS_TEST) *(volatile int*)8 = 1;              // window_test: a fault of this one mod
#endif
    Window& w = g_window;
    const float k = dark::S(), pad = std::floor(kPad * k), gap = std::floor(kGap * k), bar = std::floor(14 * k);
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float most = std::floor(screen.y * 0.9f);
    int room = 1; while (room < 3 && screen.x >= ((room + 1) * kPartW + room * kGap + 2 * kPad + 60) * k) room++;
    float width = std::floor(kPartW * k); if (width > screen.x - 2 * pad - 20) width = screen.x - 2 * pad - 20;
    if (strcmp(w.code, t7lang::g_code)) { strcpy_s(w.code, t7lang::g_code); w.parts = 0; w.keep = w.tall = 0; }      // another language: laid out anew
    const char* const note = Tr("Click a key to change it. Buttons of gamepads, wheels, joysticks and panels work too. Everything is saved right away.");
    const bool finds = w.n >= kFindFrom; const float line = finds ? std::floor(28 * k) : 0, above = finds ? line + std::floor(9 * k) : 0;
    float foot; { dark::Font f(dark::fLabel, dark::kSmall); foot = ImGui::CalcTextSize(note, nullptr, false, width).y; }
    const float head = std::floor((dark::kBarH + dark::kTape + 9) * k), rest = head + above + foot + 2 * std::floor(9 * k);
    if (const bool other = Search(); other || !w.parts || w.cut_n != w.n || w.cut_room != room) { Columns(width, room, most - rest); w.cut_n = w.n; w.cut_room = room; }
    else if (w.cut[3] != w.shown) Columns(width, room, most - rest);      // a key or a switch changed what the search finds
    const int parts = w.parts;
    const float inner = parts * width + (parts - 1) * gap;
    float need = 0; for (int i = 0; i < parts; i++) { const float h = Part(w.cut[i], i + 1 < parts ? w.cut[i + 1] : w.shown, ImVec2(0, 0), width, false); if (h > need) need = h; }
    if (w.find[0] && w.tall > w.keep) w.keep = w.tall;    // the window stays as it was before the search
    const float tall = w.tall = need > w.keep ? need : w.keep;
    const float list = tall + rest > most ? most - rest : tall;
    const bool scrolls = (w.find[0] ? need : tall) > list;
    dark::Look look;
    ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::floor(inner + 2 * pad + bar), std::floor(list + rest)));      // always with room for the scroll bar: unfolding does not move anything
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, 0)); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    if (ImGui::Begin("##t7_mods_keys", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav)) {
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());      // the game's settings and pause menu would come in front of it
        ImGui::SetWindowPos(dark::KeepOnScreen());
        dark::Sheet();
        if (dark::Title(Tr("KEYS AND SETTINGS"), Tr("Close (Esc)"))) Show(false);
        const ImVec2 at = ImGui::GetWindowPos();
        if (finds && w.open) {
            dark::Font f(dark::fLabel, 15); const ImVec2 p(at.x + pad, at.y + head);
            ImGui::SetCursorScreenPos(p); ImGui::SetNextItemWidth(inner);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(std::floor(9 * k), std::floor((line - ImGui::GetFontSize()) * 0.5f))); ImGui::SetNextItemAllowOverlap();
            ImGui::InputTextWithHint("##find", Tr("Find a mod, key or setting"), w.find, sizeof w.find);
            ImGui::PopStyleVar(); w.field = ImGui::GetItemID();
            if (w.find[0]) {                              // an x empties it
                const float c = 4.5f * k; const ImVec2 m(p.x + inner - line * 0.5f, p.y + line * 0.5f);
                if (Hit("##empty", ImVec2(p.x + inner - line, p.y), ImVec2(p.x + inner, p.y + line))) w.wipe = 2;
                const bool over = ImGui::IsItemHovered(); if (over) ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
                for (const float s : {-1.f, 1.f}) ImGui::GetWindowDrawList()->AddLine(ImVec2(m.x - c, m.y - s * c), ImVec2(m.x + c, m.y + s * c), over ? dark::kOrange : dark::kMuted, 2 * k);
            }
            if (w.wipe) { w.wipe--; w.find[0] = 0; }      // after the field: it would bring its own text back
        }
        const bool child = w.open;
        if (child) ImGui::SetCursorScreenPos(ImVec2(at.x + pad, at.y + head + above));
        if (child && ImGui::BeginChild("list", ImVec2(inner + bar, list), ImGuiChildFlags_None, scrolls ? ImGuiWindowFlags_AlwaysVerticalScrollbar : ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            dark::Own();
            if (w.top) { ImGui::SetScrollY(0); w.top = false; }
            const ImVec2 p = ImGui::GetCursorScreenPos();
            for (int i = 0; i < parts; i++) Part(w.cut[i], i + 1 < parts ? w.cut[i + 1] : w.shown, ImVec2(p.x + i * (width + gap), p.y), width, true);
            if (!w.shown) Words(ImGui::GetWindowDrawList(), p.x, p.y + 4 * k, 0, Tr("Nothing found."), 15, dark::kMuted);
            ImGui::SetCursorScreenPos(p); ImGui::Dummy(ImVec2(inner, w.find[0] ? need : tall));
        }
        if (child) ImGui::EndChild();
        dark::Font f(dark::fLabel, dark::kSmall);
        ImDrawList* const dl = ImGui::GetWindowDrawList();
        const float y = at.y + head + above + list + std::floor(9 * k);
        dl->AddRectFilled(ImVec2(at.x + pad, y - std::floor(4 * k)), ImVec2(at.x + pad + inner, y - std::floor(4 * k) + dark::Px(1)), dark::kRule);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(at.x + pad, y), dark::kMuted, note, nullptr, inner);
    }
    ImGui::End();
}
inline void DrawButton(uint8_t* page) {
    const float fs = At<float>(page, kUnit), wide = At<float>(page, kWidth);
    if (!(fs > 4 && fs < 200 && wide > 10 * fs)) return;
    ImGuiWindow* const w = ImGui::GetCurrentWindow();
    if (w->SkipItems) return;
    dark::Look look;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float s = fs / (20 * dark::S()), k = dark::S() * s;      // as large as the page's own text, which has a scale of its own
    const float h = std::floor(38 * k), pad = std::floor(8 * k), plate = std::floor(24 * k), tape = dark::Px(dark::kTape);
    float words, key = 0, mods;
    { dark::Font f(dark::fBlack, 16 * s); mods = ImGui::CalcTextSize("mods").x; }
    { dark::Font f(dark::fBold, 16 * s); words = ImGui::CalcTextSize(Tr("KEYS AND SETTINGS")).x; }
    char cap[72]; Printed(g_window.key, cap, sizeof cap);
    if (cap[0]) key = dark::Cap(nullptr, 0, 0, cap, 13 * s);
    float full = pad * 2 + plate * 1.7f + 6 * k + mods + 34 * k + words + (key ? 26 * k + key : 0); if (full > wide) full = wide;
    const ImVec2 b(at.x + std::floor(full), at.y + h);
    ImGui::PushID("t7_mods");
    if (ImGui::InvisibleButton("##hotkeys", ImVec2(b.x - at.x, h))) Show(!g_window.open);
    const bool over = ImGui::IsItemHovered();
    ImGui::PopID();
    ImDrawList* const dl = w->DrawList;
    dl->AddRectFilled(at, b, over ? dark::kRaised : dark::kPanel, 6 * k);
    ImGui::PushClipRect(at, b, true);
    dark::Tape(dl, ImVec2(at.x + 6 * k, b.y - tape - dark::Px(2)), ImVec2(b.x - 6 * k, b.y - dark::Px(2)));
    const float mid = at.y + std::floor((h - tape - 2 * k) * 0.5f);
    float x = at.x + pad;
    x += dark::Plate(dl, ImVec2(x, mid - std::floor(plate * 0.5f)), plate) + 6 * k;
    const auto word = [&](ImFont* font, const char* t) { dark::Font f(font, 16 * s); const ImVec2 d = ImGui::CalcTextSize(t); dl->AddText(ImVec2(std::floor(x), std::floor(mid - d.y * 0.5f)), dark::kInk, t); x += d.x; };
    word(dark::fBlack, "mods");
    x += 16 * k; dl->AddRectFilled(ImVec2(std::floor(x), mid - 9 * k), ImVec2(std::floor(x) + dark::Px(1), mid + 9 * k), dark::kLine); x += 17 * k;
    word(dark::fBold, Tr("KEYS AND SETTINGS"));
    if (key) { float t; { dark::Font f(dark::fBold, 13 * s); t = ImGui::GetFontSize(); } dark::Cap(dl, std::floor(b.x - pad - key), std::floor(mid - t * 0.5f), cap, 13 * s); }
    ImGui::PopClipRect();
    dl->AddRect(at, b, over ? dark::kOrange : dark::kLine, 6 * k, 0, dark::Px(1));
    ImGui::SetCursorScreenPos(at); ImGui::Dummy(ImVec2(full, h + 0.5f * fs));
    ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + h + std::floor(0.5f * fs)));      // the page goes on below
}
inline bool Try(uint8_t* page) { __try { page ? DrawButton(page) : DrawWindow(); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
inline bool Safe(uint8_t* page) {
    ImGui::ErrorRecoveryStoreState(&g_window.recover);
    if (Try(page)) return true;
    ImGui::ErrorRecoveryTryToRecoverState(&g_window.recover);
    Show(false);
    g_me.board = nullptr;                                 // the next one of ours that can draws from now on
    g_ml->Log(g_me.id, "fault in the window with all keys and settings: this mod leaves it to the others until the next start");
    return false;
}
inline bool Ready(MLImGui* g) { *g = {}; if (!g_ml->ImGui(g) || !g->context) return false; paper::Begin(*g); return true; }
inline void Board(uint8_t* page, const List*) { MLImGui g; if (Ready(&g)) Safe(page); }

inline int OwnText(int, char* out, int n);
inline const Row kOwnRow[] = {{kOwnKey, nullptr, TrMark("Open and close this window"), ""}};
// Words that many of our mods have: translated here once for all of them (tools\t7_lang.py does not ask for them again)
inline constexpr const char* const kCommon[] = {TrMark("This window"), TrMark("Same as the game"), TrMark("on"), TrMark("off"), TrMark("not available"), TrMark("Open or close the window"), TrMark("Close the window"), TrMark("Opens its window"), TrMark("While it is open"), TrMark("While you play"), TrMark("In a vehicle"), TrMark("%.0f m"), TrMark("%.1f m"), TrMark("%.0f km/h"), TrMark("%.0f s"), TrMark("%.1f s"), TrMark("Created by T7")};
inline const Setting kOwnSetting[] = {{kOwnKey, kOwnDefault, "", "", "", kKey, 0, 0, 0, 0, "", ""},
    {t7lang::kChoice, "game", TrMark("Language"), TrMark("The language of all t7 mods. A mod that is not translated yet stays English."), "", kChoice, 0, 0, 0, 0, "", "game\nSame as the game\nen\nEnglish\nfr\nFran\u00e7ais\nru\n\u0420\u0443\u0441\u0441\u043a\u0438\u0439\n"}};
inline const Mod g_own = {sizeof(Mod), T7_KEYS_VERSION, kFile, kOwnName, kOwnRow, 1, &OwnText, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, kOwnSetting, 2, sizeof(Setting), nullptr, nullptr, 0, nullptr, nullptr, 1};
inline int OwnText(int, char* out, int n) { return KeyTextOf(kFile, kOwnRow[0], out, n); }
inline void Rivals() {                                    // which keys two of ours have. A mod's key that only shows a fixed text does not count
    Window& w = g_window;
    static Tokens t[kMostKeys]; static const char* who[kMostKeys]; const int n = w.total;
    for (int m = 0; m < w.n; m++) for (int r = 0; r < w.mods[m].count; r++) {
        const int at = (int)(w.mods[m].keys - g_key) + r; // its place in g_key, where ModPart looks: not the order of the names
        w.rival[at] = w.button_rival[at] = nullptr; who[at] = w.mods[m].mod->name; t[at] = {};
        char all[256] = ""; const Row& row = w.mods[m].mod->rows[r];
        if (row.setting) { g_ml->Setting(w.mods[m].mod->id, row.setting, all, sizeof all); t[at] = Split(all); }
    }
    for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) for (int i = 0; i < t[a].n; i++) for (int j = 0; j < t[b].n; j++)
        if (Same(t[a].t[i], t[b].t[j])) { w.rival[a] = who[b]; w.rival[b] = who[a]; }
    for (int a = 0; a < n; a++) if (w.button[a].kind) for (int b = a + 1; b < n; b++) if (pads::Same(w.button[a], w.button[b])) { w.button_rival[a] = who[b]; w.button_rival[b] = who[a]; }
}
inline void Values() {                                    // of the mod whose settings show
    Window& w = g_window;
    int player = 0; w.guest = g_ml->version >= 5 && g_ml->Session(&player) && player > 0;
    for (int i = 0; const Setting* s = w.unfold ? SettingAt(w.unfold, i) : nullptr; i++) if (!g_ml->Setting(w.unfold->id, s->name, w.value[i], sizeof w.value[i])) snprintf(w.value[i], sizeof w.value[i], "%s", s->def);      // not in the file yet, as the language

}
inline void Refresh() {                                   // a few times a second while it is open, else once: who is there, their keys, Dark Mode's colors
    Window& w = g_window;
    Everyone(&w.all);
    w.owner = Owner(&w.all);
    const t7::Palette* p = nullptr;
    __try { for (int i = 0; i < Number(&w.all) && !p; i++) if (p = Has(Nth(&w.all, i), &Mod::palette); p && p->size < sizeof(t7::Palette)) p = nullptr; }
    __except (EXCEPTION_EXECUTE_HANDLER) { p = nullptr; }
    dark::g_palette = p;
    if (w.owner != &g_me) return;
    char set[64] = "";
    if (!w.broken && !g_ml->Setting(kFile, kOwnKey, set, sizeof set)) w.broken = !g_ml->SetSetting(kFile, kOwnKey, "Ctrl+`   # Opens the window with the hotkeys of all t7 mods. \"none\" turns it off");      // the first start
    w.key[0] = 0; g_ml->KeyName(kFile, kOwnKey, w.key, sizeof w.key);
    if (!w.open) return;
    static Shown found[kMostMods]; w.n = Collect(&w.all, found, &w.total);
    for (int i = 0; i < w.n; i++) w.mods[i] = found[i];
    if (w.total < kMostKeys) { w.mods[w.n++] = {&g_own, g_key + w.total, 1}; OwnText(0, g_key[w.total++], kKeyRoom); }
    if (w.edit && !w.edit->count) w.edit = nullptr;       // it was turned off elsewhere
    for (int m = 0; m < w.n; m++) for (int r = 0; r < w.mods[m].count; r++) { const int at = (int)(w.mods[m].keys - g_key) + r; w.button[at] = r < w.mods[m].mod->count ? ButtonOf(w.mods[m].mod, r) : pads::Button{}; w.there[at] = pads::There(g_ml, w.button[at]); }
    Values(); Rivals();
}
inline void Quiet() { ImGui::GetCurrentContext()->PlatformImeData.WantTextInput = true; }      // as a text box says it: the game, the loader and our mods leave the keys alone
inline void Catch() {                                     // a new key
    Window& w = g_window;
    char bare[32], key[64];
    const ImGuiKey k = Pressed(bare, sizeof bare);
    if (!k) return;
    const ImGuiIO& io = ImGui::GetIO();
    snprintf(key, sizeof key, "%s%s%s%s", io.KeyCtrl ? "Ctrl+" : "", io.KeyAlt ? "Alt+" : "", io.KeyShift ? "Shift+" : "", bare);
    w.held = k;
    Assign(key);
}
inline void Frame(uintptr_t site = 1) {
    if (g_ml) t7lang::Follow(g_ml);                       // the game's language, or the one the player chose
    Turn();                                               // this mod was turned off or on: first of all, and also when there is no page
    if (!g_ml || !g_next) return;
    g_window.play = site != 0;
    MLImGui g;
    if (!Ready(&g)) { if (g_window.open) Show(false); return; }
    Window& w = g_window;
    const ULONGLONG now = GetTickCount64();
    if (w.again) { w.again--; w.asked = 0; }
    if (!w.asked || now - w.asked >= (w.open ? 300u : 1000u)) { w.asked = now ? now : 1; Refresh(); }
    dark::Follow();
    if (w.held) {                                         // the press that picked a key is not a press of it: until some time after it was let go
        if (ImGui::IsKeyDown(w.held)) w.quiet = now + 200; else if (now > w.quiet) w.held = ImGuiKey_None;
        Quiet();
    }
    if (w.owner != &g_me || !g_me.board) { if (w.open) Show(false); return; }
    static Press press{kOwnKey, true};                    // the window is there for all mods, also when the one that draws it is off
    const bool typing = ImGui::GetIO().WantTextInput;
    if (press(g_ml, kFile) && !typing && !w.edit) { Show(!w.open); if (w.open) { w.asked = now; Refresh(); } }
    if (!w.open) return;
    if (!w.n) { w.asked = now; Refresh(); }
    ImGui::SetNextFrameWantCaptureMouse(true);            // beside the window too: a click or the wheel does nothing in the game
    const ImGuiID mine = ImHashStr("t7_mods_keys");      // one press of Esc closes one window, and the game does not see it (agent-docs/06, section 3)
    const bool finding = w.field && ImGui::GetActiveID() == w.field;      // its own text box
    if ((!typing || w.edit || finding) && ImGui::TestKeyOwner(ImGuiKey_Escape, mine)) {
        ImGui::SetKeyOwner(ImGuiKey_Escape, mine, ImGuiInputFlags_LockUntilRelease);
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, ImGuiInputFlags_None, mine)) { if (finding) ImGui::ClearActiveID(); if (w.edit) w.edit = nullptr; else if (w.find[0]) w.wipe = 2; else { Show(false); return; } }
    }
    if (w.edit) { if (w.cap != 2) Catch(); Quiet(); }
    Listen();
    if (!w.asked) { w.asked = now; Refresh(); }
    Safe(nullptr);
    if (w.edit) Quiet();
}
template <int N> bool StartWindow(const MLApi* ml, const char* id, const char* name, const Row (&rows)[N], const Places* places = nullptr, const t7::Palette* palette = nullptr, void (*open)() = nullptr, const void* offers = nullptr) {
    if (!Start(ml, id, name, rows, places, palette, open, offers)) return false;
    g_me.board = &Board;
    return true;
}
struct More {                                             // what only some mods have
    const Places* places; const t7::Palette* palette;
    void (*open)(); int in_play;                          // the mod's own window; it shows only while a map is loaded
    const void* offers; const Picks* picks;
    void (*changed)(const char* setting);
};
template <int N, int M> bool StartWindow(const MLApi* ml, const char* id, const char* name, const Row (&rows)[N], const Setting (&settings)[M], const More& more = {}) {
    if (ml->version < 3 || !t7::MyBuild(ml->game_id)) return false;
    static void (*open)(); open = more.open;
    g_ml = ml;
    g_me = {sizeof(Mod), T7_KEYS_VERSION, id, name, rows, N, &KeyText, &Draw, more.places, more.palette, open ? +[] { dark::g_front = ImGui::GetFrameCount() + 30; open(); } : nullptr, &Board, more.offers,
            settings, M, sizeof(Setting), more.picks, more.changed, more.in_play};
    if (Hook()) return true;
    g_me.board = nullptr;
    return false;
}
// For a mod without keys
template <int M> bool StartWindow(const MLApi* ml, const char* id, const char* name, const Setting (&settings)[M], const More& more = {}) {
    static const Row none[1] = {};
    if (!StartWindow(ml, id, name, none, settings, more)) return false;
    g_me.count = g_power.full.count = 0;
    return true;
}
}  // namespace t7keys
