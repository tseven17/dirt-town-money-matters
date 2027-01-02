// Other languages for all t7 mods. A mod shows the language that the game itself shows and changes with it while the game runs; the player can choose another
// one in the window t7 mods. English stays in the source, is the key of every text, and shows where a translation is missing. How to move a mod: t7_lang.md.
//
//     Say(Tr("Nothing found."));                                     // a text. tools\t7_lang.py finds it in the source
//     snprintf(t, sizeof t, Trn(n, "1 machine", "%d machines"), n);  // with a number: each language has its own forms
//     static const char* const kName[] = {TrMark("Low"), TrMark("High")};   ...   Say(TrOf(kName[i]));      // texts that wait in a table
//     t7lang::Toast(ml, Tr("Too much loose dirt"));                  // in place of ml->Toast: capitals of every language, never half a letter
//     { t7lang::English in; ... ml->Log(MOD, "%s", t); }             // the log, files and messages to other players stay English, or better: numbers
//
// The translations are plain files, <mod>_src\lang\fr.toml, built into the DLL as t7_words.h. No file, no import, no hook, no thread: the language is read in the game's memory.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// What is marked so stands once in the DLL and is only called from the hundreds of places with a text: copied into each of them they took 15 KB
#define T7_ONCE __declspec(noinline) inline

namespace t7lang {
constexpr uint64_t Hash(const char* s) { uint64_t h = 0xCBF29CE484222325; for (; *s; s++) h = (h ^ (uint8_t)*s) * 0x100000001B3; return h; }
constexpr uint32_t Short(uint64_t h) { return (uint32_t)(h ^ h >> 32); }      // what is kept of it. The tool refuses two texts with the same
struct Key { const char* en; uint32_t sum; consteval Key(const char* s) : en(s), sum(Short(Hash(s))) {} };      // only a text that stands right there: what the tool cannot find does not compile
constexpr uint16_t kNot = 0xFFFF;                         // this language does not have the text
enum Rule : int { kOne, kOneOther, kFrench, kRussian, kPolish, kCzech, kRomanian };      // the game's own names for how a language counts
struct Book { const char* code; int rule; const uint16_t* at; const char* text; };      // where each text begins. With a number: the forms one after the other, each with its \0
struct Shelf { const uint32_t* keys; int texts; const Book* books; int count; const Book* now; };      // keys: in order, the same for all languages. So a text costs 4 bytes, and 2 in each language, besides its letters
inline Shelf g_shelf[2];                                  // 0: of this mod. 1: of the window t7 mods, which every mod of ours has in it
inline char g_code[16] = "en";                            // the language that shows
inline bool Add(int shelf, const uint32_t* keys, int texts, const Book* books, int count) { g_shelf[shelf] = {keys, texts, books, count, nullptr}; return true; }      // t7_words.h does it

// ---- which language
#ifdef T7_STAGING5
constexpr uint32_t kGameLanguages = 0x2054790;            // the game's table of languages, null until it has one (its own way to it: 0x1284A00)
#else
constexpr uint32_t kGameLanguages = 0x22A9210;            // 0x13B9970
#endif
constexpr uint32_t kGameNow = 0x20;                       // in it: the language that shows now, which begins with its code as a string. t7_lang\test.cpp asks the game's own code
constexpr char kChoiceFile[] = "t7_mods", kChoice[] = "language";      // what the player chose in the window t7 mods: "game" or a code
inline bool GameCode(const uint8_t* game, char (&out)[16]) {
    __try {
        const uint8_t* const all = *(const uint8_t* const*)(game + kGameLanguages);
        const uint8_t* const now = all ? *(const uint8_t* const*)(all + kGameNow) : nullptr;
        if (!now) return false;
        const char* const p = *(const char* const*)now; const uint64_t n = *(const uint64_t*)(now + 8);
        if (!p || n < 2 || n >= sizeof out) return false;
        for (uint64_t i = 0; i < n; i++) { const char c = p[i]; if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-')) return false; out[i] = c; }
        out[n] = 0;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
inline const Book* Pick(const Shelf& s, const char* code) {      // "es-419" can read "es", but the two kinds of Chinese are not the same
    for (int i = 0; i < s.count; i++) if (!_stricmp(s.books[i].code, code)) return &s.books[i];
    const size_t n = strcspn(code, "-");
    if (strncmp(code, "zh", 2)) for (int i = 0; i < s.count; i++) if (strcspn(s.books[i].code, "-") == n && !_strnicmp(s.books[i].code, code, n)) return &s.books[i];
    return nullptr;
}
T7_ONCE void Use(const char* code) { snprintf(g_code, sizeof g_code, "%s", code); for (Shelf& s : g_shelf) s.now = Pick(s, g_code); }
// In every frame before anything is drawn (t7keys::Frame does it). The choice is read once a second
template <class Api> void Follow(const Api* ml) {      // Api: MLApi, which a small test does not need
    static ULONGLONG next; static char chosen[16];
    if (const ULONGLONG now = GetTickCount64(); now >= next || next > now + 1000) { next = now + 1000; chosen[0] = 0; ml->Setting(kChoiceFile, kChoice, chosen, sizeof chosen); }
    char code[16];
    if (chosen[0] && _stricmp(chosen, "game")) snprintf(code, sizeof code, "%s", chosen); else if (!GameCode(ml->game, code)) strcpy_s(code, "en");
    if (strcmp(code, g_code)) Use(code);
}
struct English {                                          // as long as it stands, all texts are English
    const Book* was[2];
    English() { for (int i = 0; i < 2; i++) { was[i] = g_shelf[i].now; g_shelf[i].now = nullptr; } }
    ~English() { for (int i = 0; i < 2; i++) g_shelf[i].now = was[i]; }
    English(const English&) = delete; English& operator=(const English&) = delete;
};

// ---- the texts
T7_ONCE const Book* Look(uint32_t key, const char** to) {
    for (const Shelf& s : g_shelf) if (const Book* const b = s.now) {
        int lo = 0, hi = s.texts;
        while (lo < hi) { const int m = (lo + hi) / 2; if (s.keys[m] < key) lo = m + 1; else hi = m; }
        if (lo < s.texts && s.keys[lo] == key && b->at[lo] != kNot) { *to = b->text + b->at[lo]; return b; }
    }
    return nullptr;
}
inline int Form(int rule, long long n) {
    if (n < 0) n = -n;
    const int a = (int)(n % 10), b = (int)(n % 100); const bool few = a >= 2 && a <= 4 && (b < 12 || b > 14);
    switch (rule) {
    case kOne: return 0;
    case kFrench: return n > 1;
    case kRussian: return a == 1 && b != 11 ? 0 : few ? 1 : 2;
    case kPolish: return n == 1 ? 0 : few ? 1 : 2;
    case kCzech: return n == 1 ? 0 : n >= 2 && n <= 4 ? 1 : 2;
    case kRomanian: return n == 1 ? 0 : !n || (b >= 1 && b <= 19) ? 1 : 2;
    default: return n != 1;
    }
}
constexpr const char* TrMark(const char* en) { return en; }
T7_ONCE const char* Find(const char* en, uint32_t sum) { const char* t; return Look(sum, &t) ? t : en; }
__forceinline const char* Tr(Key k) { return Find(k.en, k.sum); }
T7_ONCE const char* TrOf(const char* en) { const char* t; return en && en[0] && (g_shelf[0].now || g_shelf[1].now) && Look(Short(Hash(en)), &t) ? t : en; }
T7_ONCE const char* FindN(long long n, const char* one, const char* many, uint32_t sum) {
    const char* t; const Book* const b = Look(sum, &t);
    if (!b) return n == 1 ? one : many;
    for (int i = Form(b->rule, n); i > 0; i--) t += strlen(t) + 1;
    return t;
}
__forceinline const char* Trn(long long n, Key one, Key many) { return FindN(n, one.en, many.en, many.sum); }
// For the window t7 mods in another DLL (Mod::say): a text of this mod in that language, or null. A mod without that language is all English there, not half and half
T7_ONCE const char* Say(const char* en, const char* code) {
    if (strcmp(code, g_code)) Use(code);                  // it has looked a moment earlier than this mod
    const char* t;
    return g_shelf[0].now && en && en[0] && Look(Short(Hash(en)), &t) ? t : nullptr;
}

// ---- letters. Names and search words can be in any language
T7_ONCE unsigned Next(const char*& s) {                    // the letter at s, and on to the next one
    const uint8_t* const p = (const uint8_t*)s;
    const int n = p[0] < 0x80 ? 1 : (p[0] & 0xE0) == 0xC0 ? 2 : (p[0] & 0xF0) == 0xE0 ? 3 : (p[0] & 0xF8) == 0xF0 ? 4 : 1;
    unsigned c = n == 1 ? p[0] : p[0] & (0xFF >> (n + 1));
    for (int i = 1; i < n; i++) { if ((p[i] & 0xC0) != 0x80) { s++; return p[0]; } c = c << 6 | (p[i] & 0x3F); }
    s += n;
    return c;
}
T7_ONCE int Put(unsigned c, char* o) {
    if (c < 0x80) { o[0] = (char)c; return 1; }
    if (c < 0x800) { o[0] = (char)(0xC0 | c >> 6); o[1] = (char)(0x80 | (c & 63)); return 2; }
    if (c < 0x10000) { o[0] = (char)(0xE0 | c >> 12); o[1] = (char)(0x80 | (c >> 6 & 63)); o[2] = (char)(0x80 | (c & 63)); return 3; }
    o[0] = (char)(0xF0 | c >> 18); o[1] = (char)(0x80 | (c >> 12 & 63)); o[2] = (char)(0x80 | (c >> 6 & 63)); o[3] = (char)(0x80 | (c & 63)); return 4;
}
constexpr unsigned Capital(unsigned c) {
    if (c < 0x80) return c >= 'a' && c <= 'z' ? c - 32 : c;
    if (c < 0x100) return c == 0xFF ? 0x178 : c >= 0xE0 && c != 0xF7 ? c - 32 : c;
    if (c == 0x131) return 'I';
    if ((c >= 0x100 && c < 0x138) || (c >= 0x14A && c < 0x178) || (c >= 0x218 && c < 0x21C) || c == 0x1A1 || (c >= 0x1EA0 && c < 0x1EFA)) return c & ~1u;
    if ((c >= 0x139 && c < 0x149) || (c >= 0x179 && c < 0x17F) || c == 0x1B0) return c & 1 ? c : c - 1;
    if (c >= 0x3B1 && c <= 0x3CB) return c == 0x3C2 ? 0x3A3 : c - 32;
    if (c == 0x3AC) return 0x386; if (c >= 0x3AD && c <= 0x3AF) return c - 37; if (c == 0x3CC) return 0x38C; if (c == 0x3CD || c == 0x3CE) return c - 63;
    if (c >= 0x430 && c < 0x450) return c - 32;
    if (c >= 0x450 && c < 0x460) return c - 80;
    return c == 0x491 ? 0x490 : c;
}
// In place of paper::Upper, which knows a to z only. What stands behind ## is for Dear ImGui, as there
T7_ONCE void Upper(const char* t, char* out, size_t n) {
    size_t k = 0;
    while (*t && !(t[0] == '#' && t[1] == '#')) { char o[4]; const int m = Put(Capital(Next(t)), o); if (k + m >= n) break; memcpy(out + k, o, m); k += m; }
    out[k] = 0;
}
constexpr unsigned Plain(unsigned c) {                    // for a search: capital, without its accent. A player types "reglage" for "réglage", "е" for "ё"
    c = Capital(c);
    if (c == 0x2019) return '\''; if (c == 0xA0) return ' '; if (c == 0x401) return 0x415; if (c == 0x178) return 'Y';
    if (c < 0xC0 || c > 0xDD) return c;
    constexpr char to[] = "AAAAAA\0CEEEEIIII\0NOOOOO\0\0UUUUY";
    return to[c - 0xC0] ? (unsigned)to[c - 0xC0] : c;
}
T7_ONCE bool Holds(const char* text, const char* word, size_t n) {      // has the text this word of n bytes in it?
    if (!text) return false;
    for (const char* at = text; *at; Next(at)) {
        const char *a = at, *b = word;
        while (b < word + n && *a) { const char *x = a, *y = b; if (Plain(Next(x)) != Plain(Next(y))) break; a = x; b = y; }
        if (b >= word + n) return true;
    }
    return false;
}
T7_ONCE void Cut(char* t, size_t most) { if (strlen(t) > most) { while (most && (t[most] & 0xC0) == 0x80) most--; t[most] = 0; } }      // at most so many bytes, never half a letter
// The loader shows a toast in capitals, but only of a to z, and cuts it after 95 bytes: in the middle of a letter, where that has two
constexpr int kToast = 95;
template <class Api> void Toast(const Api* ml, const char* t) {
    bool plain = true; for (const char* s = t; *s; s++) plain &= (uint8_t)*s < 0x80;
    if (plain) return ml->Toast(t);
    char up[kToast + 1]; Upper(t, up, sizeof up); ml->Toast(up);
}
}  // namespace t7lang
using t7lang::Tr; using t7lang::TrMark; using t7lang::Trn; using t7lang::TrOf;
