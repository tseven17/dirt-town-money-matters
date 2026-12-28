// Draws what Dear ImGui made into a picture file, so that the window can be looked at without the game. Tests only.
#pragma once
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

inline bool Screen(const char* path, ImU32 behind = IM_COL32(96, 104, 92, 255)) {
    const ImDrawData* d = ImGui::GetDrawData();
    const int W = (int)d->DisplaySize.x, H = (int)d->DisplaySize.y;
    std::vector<float> rgb((size_t)W * H * 3);
    for (size_t i = 0; i < (size_t)W * H; i++) for (int c = 0; c < 3; c++) rgb[i * 3 + c] = (float)(behind >> (8 * c) & 255);
    ImTextureData* tex = d->Textures && d->Textures->Size ? (*d->Textures)[0] : nullptr;
    for (const ImDrawList* l : d->CmdLists) for (const ImDrawCmd& cmd : l->CmdBuffer) {
        if (cmd.UserCallback) continue;
        if (d->Textures) for (ImTextureData* t : *d->Textures) if (cmd.TexRef._TexData == t) tex = t;
        const int cx0 = std::max(0, (int)cmd.ClipRect.x), cy0 = std::max(0, (int)cmd.ClipRect.y), cx1 = std::min(W, (int)cmd.ClipRect.z), cy1 = std::min(H, (int)cmd.ClipRect.w);
        for (unsigned i = 0; i + 2 < cmd.ElemCount; i += 3) {
            const ImDrawVert* v[3];
            for (int k = 0; k < 3; k++) v[k] = &l->VtxBuffer[cmd.VtxOffset + l->IdxBuffer[cmd.IdxOffset + i + k]];
            const float area = (v[1]->pos.x - v[0]->pos.x) * (v[2]->pos.y - v[0]->pos.y) - (v[2]->pos.x - v[0]->pos.x) * (v[1]->pos.y - v[0]->pos.y);
            if (std::fabs(area) < 1e-6f) continue;
            const int x0 = std::max(cx0, (int)std::floor(std::min({v[0]->pos.x, v[1]->pos.x, v[2]->pos.x}))), x1 = std::min(cx1 - 1, (int)std::ceil(std::max({v[0]->pos.x, v[1]->pos.x, v[2]->pos.x})));
            const int y0 = std::max(cy0, (int)std::floor(std::min({v[0]->pos.y, v[1]->pos.y, v[2]->pos.y}))), y1 = std::min(cy1 - 1, (int)std::ceil(std::max({v[0]->pos.y, v[1]->pos.y, v[2]->pos.y})));
            const auto edge = [&](const ImVec2& a, const ImVec2& b, float x, float y) { return ((b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x)) / area; };
            const auto corner = [&](const ImVec2& a, const ImVec2& b) { const float s = area > 0 ? 1.f : -1.f; const float dx = (b.x - a.x) * s, dy = (b.y - a.y) * s; return dy < 0 || (dy == 0 && dx > 0); };      // an edge belongs to one of its two triangles
            const bool own[3] = {corner(v[1]->pos, v[2]->pos), corner(v[2]->pos, v[0]->pos), corner(v[0]->pos, v[1]->pos)};
            for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
                const float px = x + 0.5f, py = y + 0.5f, w[3] = {edge(v[1]->pos, v[2]->pos, px, py), edge(v[2]->pos, v[0]->pos, px, py), edge(v[0]->pos, v[1]->pos, px, py)};
                bool in = true;
                for (int k = 0; k < 3; k++) in &= w[k] > 0 || (w[k] == 0 && own[k]);
                if (!in) continue;
                float c[4] = {}, u = 0, t = 0;
                for (int k = 0; k < 3; k++) { for (int e = 0; e < 4; e++) c[e] += w[k] * (float)(v[k]->col >> (8 * e) & 255); u += w[k] * v[k]->uv.x; t += w[k] * v[k]->uv.y; }
                float a = c[3] / 255;
                if (tex && tex->Pixels) {
                    const float tx = u * tex->Width - 0.5f, ty = t * tex->Height - 0.5f; const int ix = (int)std::floor(tx), iy = (int)std::floor(ty); const float fx = tx - ix, fy = ty - iy;
                    const auto at = [&](int i, int j) { i = std::clamp(i, 0, tex->Width - 1); j = std::clamp(j, 0, tex->Height - 1); const unsigned char* p = tex->Pixels + ((size_t)j * tex->Width + i) * tex->BytesPerPixel; return (float)p[tex->BytesPerPixel - 1] / 255; };
                    a *= (at(ix, iy) * (1 - fx) + at(ix + 1, iy) * fx) * (1 - fy) + (at(ix, iy + 1) * (1 - fx) + at(ix + 1, iy + 1) * fx) * fy;
                }
                float* o = &rgb[((size_t)y * W + x) * 3];
                for (int e = 0; e < 3; e++) o[e] += (c[e] - o[e]) * a;
            }
        }
    }
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    const int row = (W * 3 + 3) & ~3;
    uint8_t head[54] = {'B', 'M'};
    const auto put = [&](int at, uint32_t v) { for (int i = 0; i < 4; i++) head[at + i] = (uint8_t)(v >> (8 * i)); };
    put(2, 54 + row * H); put(10, 54); put(14, 40); put(18, W); put(22, H); head[26] = 1; head[28] = 24; put(34, row * H);
    fwrite(head, 1, 54, f);
    std::vector<uint8_t> line(row);
    for (int y = H - 1; y >= 0; y--) { for (int x = 0; x < W; x++) for (int c = 0; c < 3; c++) line[x * 3 + 2 - c] = (uint8_t)std::clamp(rgb[((size_t)y * W + x) * 3 + c] + 0.5f, 0.f, 255.f); fwrite(line.data(), 1, row, f); }
    return fclose(f) == 0;
}
