// Writes down every text that Dear ImGui draws, with the edges of its letters, whoever draws it. Tests only: build.py puts one line into its copy of imgui_draw.cpp
// for the test program, at the top of ImDrawList::AddText, where every text comes by.
#pragma once
#include "imgui.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cfloat>
#include <string>
#include <vector>

namespace words {
struct Word { const ImDrawList* dl; std::string t; ImVec4 ink, full, clip; float px; int alpha; };      // ink: the edges of the letters. full: the room it takes by its measured width
inline bool on;
inline std::vector<Word> seen;
struct Note {
    ImDrawList* dl; ImFont* f; float px, wrap; ImVec2 at; ImU32 ink; const char *a, *b; ImVec4 clip; int from;
    Note(ImDrawList* l, ImFont* font, float size, const ImVec2& pos, ImU32 col, const char* begin, const char* end, float w, const ImVec4* fine)
        : dl(l), f(font ? font : l->_Data->Font), px(size ? size : l->_Data->FontSize), wrap(w), at(pos), ink(col), a(begin), b(end), clip(l->_CmdHeader.ClipRect), from(l->VtxBuffer.Size) {
        if (fine) clip = ImVec4(std::max(clip.x, fine->x), std::max(clip.y, fine->y), std::min(clip.z, fine->z), std::min(clip.w, fine->w));
    }
    ~Note() {
        if (!on || dl->VtxBuffer.Size <= from) return;
        ImVec4 r(FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX);
        for (int i = from; i < dl->VtxBuffer.Size; i++) { const ImVec2 p = dl->VtxBuffer[i].pos; r = ImVec4(std::min(r.x, p.x), std::min(r.y, p.y), std::max(r.z, p.x), std::max(r.w, p.y)); }
        const ImVec2 s = f->CalcTextSizeA(px, FLT_MAX, wrap, a, b);
        seen.push_back({dl, b ? std::string(a, b) : std::string(a), r, ImVec4(at.x, at.y, at.x + s.x, at.y + s.y), clip, px, (int)(ink >> 24)});
    }
};
}  // namespace words
