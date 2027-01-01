// Writes down every text that Dear ImGui draws, with the edges of its letters, whoever draws it. Tests only: build.py puts one line into its copy of imgui_draw.cpp
// for the test program, at the top of ImDrawList::AddText, where every text comes by. Two more, in AddRect and AddRectFilled, note the boxes.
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
struct Box { const ImDrawList* dl; ImVec4 r; };         // a filled or framed rectangle: a bar, a box, a button
inline std::vector<Box> boxes;
inline void box(const ImDrawList* l, const ImVec2& a, const ImVec2& b) { if (!on) return; const ImVec4 c = l->_CmdHeader.ClipRect, r(std::max(a.x, c.x), std::max(a.y, c.y), std::min(b.x, c.z), std::min(b.y, c.w)); if (r.z > r.x && r.w > r.y) boxes.push_back({l, r}); }      // what is seen of it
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
