// For the tests and pictures of our windows: the game's own fonts, put together as the game does it, and the game's language. Tests only.
// The fonts are the game's: take them out with  python -I vendor\DirtTownModLoader\tools\dt_files.py get "fonts/*.ttf"  into a temp folder, and never put them into a mod.
#pragma once
#include "imgui.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace testfonts {
struct Data { void* p = nullptr; int n = 0; };
inline Data Load(const std::string& path) {
    Data d; FILE* f = fopen(path.c_str(), "rb"); if (!f) return d;
    fseek(f, 0, SEEK_END); d.n = (int)ftell(f); rewind(f); d.p = ImGui::MemAlloc(d.n); d.n = (int)fread(d.p, 1, d.n, f); fclose(f); return d;
}
inline float Metric(const Data& d) {                      // units of the em by the height of a line: the game keeps the letters of two fonts equally large with it (public 0x6961C0)
    const auto* b = (const uint8_t*)d.p; const auto u16 = [&](int a) { return b[a] << 8 | b[a + 1]; }; const auto u32 = [&](int a) { return (int)((uint32_t)u16(a) << 16 | u16(a + 2)); };
    int em = 0, up = 0, down = 0; for (int i = 0, n = u16(4); i < n; i++) { const int t = 12 + i * 16, at = u32(t + 8); if (!memcmp(b + t, "head", 4)) em = u16(at + 18); if (!memcmp(b + t, "hhea", 4)) { up = (int16_t)u16(at + 4); down = (int16_t)u16(at + 6); } }
    return em && up > down ? (float)em / (up - down) : 1;
}
inline bool Merged(const std::string& main, const std::string& more, float px) {      // as public 0x697100: more gives the letters that main has not
    const Data a = Load(main), b = Load(more); if (!a.p || !b.p) return false;
    ImFont* const f = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(a.p, a.n, px);
    ImFontConfig c; c.MergeMode = true; c.DstFont = f; ImGui::GetIO().Fonts->AddFontFromMemoryTTF(b.p, b.n, px * Metric(a) / Metric(b), &c);
    return true;
}
// Regular, Bold, Black, Mono, Mono Bold, as MLImGui has them. dir: the folder with the game's fonts. Else Windows' own: all of them have the letters too, but other widths
inline bool Add(const char* dir, float px) {
    const std::string d = dir && *dir ? std::string(dir) + "\\" : "", w = "C:\\Windows\\Fonts\\";
    if (!d.empty() && Merged(d + "Roboto-Regular.ttf", d + "Roboto3-Regular.ttf", px) && Merged(d + "Roboto-Bold.ttf", d + "Roboto3-Bold.ttf", px) && Merged(d + "Roboto-Black.ttf", d + "Roboto3-Bold.ttf", px) &&
        Merged(d + "CourierPrime-Regular.ttf", d + "Cousine-Regular.ttf", px) && Merged(d + "CourierPrime-Bold.ttf", d + "Cousine-Bold.ttf", px)) return true;
    for (const char* n : {"arial", "arialbd", "ariblk", "cour", "courbd"}) { const Data a = Load(w + n + ".ttf"); if (a.p) ImGui::GetIO().Fonts->AddFontFromMemoryTTF(a.p, a.n, px); else ImGui::GetIO().Fonts->AddFontDefault(); }
    return false;
}
// The game shows this language: written where t7lang reads it, into the mapped exe (or any memory that stands for it)
inline void GameSpeaks(uint8_t* game, uint32_t languages, uint32_t now, const char* code) {
    static struct { const char* p; uint64_t n; uint64_t more[4]; } lang; static uint8_t all[0x40]; static char text[16];
    snprintf(text, sizeof text, "%s", code); lang.p = text; lang.n = strlen(text); *(void**)(all + now) = &lang; *(void**)(game + languages) = all;
}
}  // namespace testfonts
