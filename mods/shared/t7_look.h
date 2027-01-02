// The look of all t7 mods: a dark panel with the slim t7 header, as on our Nexus pages (brand/make_header.py). This file is the one place where it is
// defined. It has the names and signatures of the loader's paper.h, so a window of ours changes over by another prefix:
//
//     #include "../../shared/t7_look.h"
//     paper::Begin(g);                                  // as before: fonts and scale are the loader's
//     dark::Look look;                                  // before our own ImGui::Begin. Takes its colors off again at the end of the block, whatever way it is left
//     ImGui::Begin(...); dark::Sheet(); if (dark::Title("MY MOD", "Close (Esc)")) ...; dark::Button(...); ImGui::End();
//
// Only for windows and pop-ups of our own. What sits in or beside a panel of the game or in the world keeps paper.h's brown. The mod Dark Mode turns that dark
// together with the game's, and can give our windows other colors while the game runs (t7_palette.h): so no color of dark:: may be kept in a static or constexpr.
#pragma once
#include "paper.h"
#include "t7_palette.h"
#include "t7_lang.h"

namespace dark {
// Dear ImGui learns what a blank is when a context is made. A DLL that draws in the game's context makes none: without this every wrapped text of the DLL, also
// paper.h's, breaks in the middle of a word (t7_look/wrap_test.cpp)
inline const bool g_words = (ImTextInitClassifiers(), true);
constexpr ImU32 Rgb(int r, int g, int b) { return IM_COL32(r, g, b, 255); }
constexpr ImU32 kPlate = Rgb(245, 165, 36), kOnPlate = Rgb(27, 29, 33);                       // the t7 plate and the hazard tape: always as on Nexus
struct Colors {                                           // without Dark Mode
    ImU32 panel = Rgb(27, 29, 33), panel2 = panel, bar = Rgb(18, 19, 22), raised = Rgb(40, 43, 49), hover = Rgb(56, 60, 68);
    ImU32 ink = Rgb(240, 241, 243), muted = Rgb(176, 180, 186), off = Rgb(146, 151, 159), line = Rgb(104, 110, 121), rule = Rgb(64, 68, 77);
    ImU32 accent = Rgb(245, 165, 36), lit = Rgb(248, 192, 64), on = Rgb(27, 29, 33);
    ImU32 red = Rgb(255, 116, 104), good = Rgb(122, 206, 112), warn = Rgb(255, 214, 92), blue = Rgb(110, 178, 255), teal = Rgb(84, 206, 198), violet = Rgb(198, 156, 255), tan = Rgb(216, 168, 122), gold = Rgb(248, 192, 64), silver = Rgb(196, 200, 206);
};
inline Colors g;
// Text has at least 4.5 to 1 on kPanel and kRaised, muted and disabled text too, with any palette (t7_look/test.cpp measures it)
inline const ImU32 &kPanel = g.panel, &kBar = g.bar, &kRaised = g.raised, &kHover = g.hover, &kInk = g.ink, &kMuted = g.muted, &kOff = g.off;
inline const ImU32 &kLine = g.line, &kRule = g.rule;      // the edge of what can be clicked; a quiet edge
inline const ImU32 &kOrange = g.accent, &kLit = g.lit, &kOnOrange = g.on;                     // chosen, filled, focus (Dark Mode can make it another color); under the mouse; the text on it
inline const ImU32& kRed = g.red;                         // close, warnings, due now
// Colors with a meaning, for graphs, ores, companies, states. kWarn is yellower than kOrange, which only means "chosen"
inline const ImU32 &kGood = g.good, &kWarn = g.warn, &kBlue = g.blue, &kTeal = g.teal, &kViolet = g.violet, &kTan = g.tan, &kGold = g.gold, &kSilver = g.silver;
inline const ImU32& kPaper = g.panel;                     // paper.h's name: what lies under the text, and the text on a filled kInk
inline float Light(ImU32 c) { float l = 0; const float w[3] = {0.2126f, 0.7152f, 0.0722f}; for (int i = 0; i < 3; i++) { const float v = (c >> (8 * i) & 255) / 255.f; l += w[i] * (v <= 0.04f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f)); } return l; }
inline float Contrast(ImU32 a, ImU32 b) { const float x = Light(a), y = Light(b); return ((x > y ? x : y) + 0.05f) / ((x > y ? y : x) + 0.05f); }
inline ImU32 Mix(ImU32 a, ImU32 b, float t) { ImU32 o = 0xFF000000u; for (int s = 0; s < 24; s += 8) { const float x = float(a >> s & 255), y = float(b >> s & 255); o |= ImU32(x + (y - x) * t + 0.5f) << s; } return o; }
inline ImU32 Fit(ImU32 c, ImU32 end) {                    // toward end, black or white, until it can be read on every ground
    const ImU32 on[] = {g.panel, g.panel2, g.raised, g.hover};
    for (int i = 0; i < 20; i++) { const ImU32 t = Mix(c, end, i / 20.f); bool good = true; for (ImU32 o : on) good &= Contrast(t, o) >= 4.55f; if (good) return t; }
    return end;
}
inline const t7::Palette* g_palette;                      // Dark Mode's, or null. t7keys::Frame sets it
inline uint32_t g_serial;
inline bool g_theirs;
// Once a frame before anything is drawn (t7keys::Frame does it). Works only after a change
inline void Follow() {
    const t7::Palette* const p = g_palette && g_palette->size >= sizeof(t7::Palette) && g_palette->on ? g_palette : nullptr;
    if (p ? g_theirs && p->serial == g_serial : !g_theirs) return;
    g_theirs = p != nullptr; g_serial = p ? p->serial : 0;
    g = {};
    if (!p) return;
    g.panel = p->top; g.panel2 = p->bottom; g.raised = p->raised; g.hover = p->hover; g.line = p->line; g.ink = p->text; g.muted = p->dim;
    g.accent = p->accent; g.on = p->on_accent; g.good = p->good; g.warn = p->warn; g.red = p->bad;
    const ImU32 mid = Mix(g.panel, g.panel2, 0.5f), end = Light(g.ink) > Light(mid) ? Rgb(255, 255, 255) : Rgb(0, 0, 0);      // end: the side the text is on
    g.bar = Mix(g.panel, end ^ 0x00FFFFFFu, 0.35f); g.rule = Mix(mid, g.line, 0.5f); g.lit = Mix(g.accent, g.on ^ 0x00FFFFFFu, 0.15f);
    g.off = Fit(Mix(g.muted, mid, 0.25f), end);
    ImU32* const graph[] = {&g.blue, &g.teal, &g.violet, &g.tan, &g.gold, &g.silver};
    for (ImU32* c : graph) *c = Fit(*c, end);
}

using paper::fBlack; using paper::fBold; using paper::fLabel; using paper::fMono; using paper::fMonoBold;
using paper::kTitle; using paper::kSection; using paper::kLabel; using paper::kCaps; using paper::kSmall; using paper::kMono;
using paper::S; using paper::Col; using paper::Px; using paper::RowH; using paper::Font; using t7lang::Upper; using paper::ButtonW;
constexpr float kBarH = 28, kTape = 3, kRound = 7;        // the header, its hazard tape, the corners. At scale 1

inline void Own() { ImGui::GetWindowDrawList()->Flags |= t7::kOwnColors; }      // right after the Begin of each window, popup or list of ours: Dark Mode leaves its colors alone
// A tooltip in our colors
inline void Tip(const char* t) {
    if (!ImGui::BeginTooltip()) return;
    Own();
    { Font f(fLabel, kSmall); ImGui::TextUnformatted(t); }
    ImGui::EndTooltip();
}
inline bool Disabled() { return (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0; }

// The colors and shapes of everything Dear ImGui draws by itself: text boxes, lists, popups, tooltips, scroll bars, tables. The loader's paper style and
// the game's own come back exactly when this goes out of scope, also after an early return or a fault, and whatever was left pushed on top of it
struct Look {
    int colors, vars;
    Look() {
        const ImGuiContext& c = *ImGui::GetCurrentContext();
        colors = c.ColorStack.Size; vars = c.StyleVarStack.Size;
        const ImU32 pick = Col(kOrange, 0.26f), glow = Col(kOrange, 0.38f), none = 0;
        const struct { ImGuiCol at; ImU32 c; } all[] = {
            {ImGuiCol_Text, kInk}, {ImGuiCol_TextDisabled, kOff}, {ImGuiCol_WindowBg, none}, {ImGuiCol_ChildBg, none}, {ImGuiCol_PopupBg, kRaised}, {ImGuiCol_Border, kLine}, {ImGuiCol_BorderShadow, none},
            {ImGuiCol_FrameBg, kRaised}, {ImGuiCol_FrameBgHovered, kHover}, {ImGuiCol_FrameBgActive, kHover}, {ImGuiCol_TitleBg, kBar}, {ImGuiCol_TitleBgActive, kBar}, {ImGuiCol_TitleBgCollapsed, kBar}, {ImGuiCol_MenuBarBg, kBar},
            {ImGuiCol_ScrollbarBg, none}, {ImGuiCol_ScrollbarGrab, kLine}, {ImGuiCol_ScrollbarGrabHovered, kMuted}, {ImGuiCol_ScrollbarGrabActive, kOrange},
            {ImGuiCol_CheckMark, kOrange}, {ImGuiCol_CheckboxSelectedBg, kRaised}, {ImGuiCol_SliderGrab, kOrange}, {ImGuiCol_SliderGrabActive, kLit}, {ImGuiCol_Button, kRaised}, {ImGuiCol_ButtonHovered, kHover}, {ImGuiCol_ButtonActive, glow},
            {ImGuiCol_Header, pick}, {ImGuiCol_HeaderHovered, kHover}, {ImGuiCol_HeaderActive, glow}, {ImGuiCol_Separator, kRule}, {ImGuiCol_SeparatorHovered, kOrange}, {ImGuiCol_SeparatorActive, kOrange},
            {ImGuiCol_ResizeGrip, kRule}, {ImGuiCol_ResizeGripHovered, kOrange}, {ImGuiCol_ResizeGripActive, kOrange}, {ImGuiCol_InputTextCursor, kOrange}, {ImGuiCol_Tab, kRaised}, {ImGuiCol_TabHovered, kHover}, {ImGuiCol_TabSelected, kHover}, {ImGuiCol_TabSelectedOverline, kOrange},
            {ImGuiCol_PlotLines, kBlue}, {ImGuiCol_PlotLinesHovered, kOrange}, {ImGuiCol_PlotHistogram, kBlue}, {ImGuiCol_PlotHistogramHovered, kOrange},
            {ImGuiCol_TableHeaderBg, kRaised}, {ImGuiCol_TableBorderStrong, kLine}, {ImGuiCol_TableBorderLight, kRule}, {ImGuiCol_TableRowBg, none}, {ImGuiCol_TableRowBgAlt, Col(kInk, 0.04f)},
            {ImGuiCol_TextLink, kBlue}, {ImGuiCol_TextSelectedBg, glow}, {ImGuiCol_DragDropTarget, kOrange}, {ImGuiCol_NavCursor, kOrange}, {ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 110)}};
        for (const auto& a : all) ImGui::PushStyleColor(a.at, a.c);
        const struct { ImGuiStyleVar at; float v; } shape[] = {{ImGuiStyleVar_DisabledAlpha, 0.8f}, {ImGuiStyleVar_ScrollbarSize, std::floor(12 * S())}, {ImGuiStyleVar_GrabMinSize, 10 * S()}, {ImGuiStyleVar_WindowRounding, 0}, {ImGuiStyleVar_WindowBorderSize, 0}, {ImGuiStyleVar_ChildRounding, 0}, {ImGuiStyleVar_FrameRounding, 4 * S()}, {ImGuiStyleVar_FrameBorderSize, 1},
            {ImGuiStyleVar_PopupRounding, 5 * S()}, {ImGuiStyleVar_PopupBorderSize, 1}, {ImGuiStyleVar_GrabRounding, 4 * S()}, {ImGuiStyleVar_ScrollbarRounding, 5 * S()}};      // Sheet draws the corners of a window
        for (const auto& s : shape) ImGui::PushStyleVar(s.at, s.v);
    }
    ~Look() {
        const ImGuiContext& c = *ImGui::GetCurrentContext();
        if (c.ColorStack.Size > colors) ImGui::PopStyleColor(c.ColorStack.Size - colors);
        if (c.StyleVarStack.Size > vars) ImGui::PopStyleVar(c.StyleVarStack.Size - vars);
    }
    Look(const Look&) = delete; Look& operator=(const Look&) = delete;
};

inline void Frame(ImDrawList* dl, ImVec2 a, ImVec2 b, float t, ImU32 c) { const float h = t * 0.5f; dl->AddRect(ImVec2(a.x + h, a.y + h), ImVec2(b.x - h, b.y - h), c, Px(3), 0, t); }
// a part of a window that stands out: a card, the row that counts now
inline void Card(ImDrawList* dl, ImVec2 a, ImVec2 b, bool now = false) { dl->AddRectFilled(a, b, kRaised, Px(4)); dl->AddRect(ImVec2(a.x + 0.5f, a.y + 0.5f), ImVec2(b.x - 0.5f, b.y - 0.5f), now ? kOrange : kRule, Px(4), 0, Px(1)); }
// the panel by itself, for pop-ups without a header
inline void Paper(ImDrawList* dl, ImVec2 a, ImVec2 b) {
    dl->Flags |= t7::kOwnColors;
    const float r = kRound * S();
    for (int i = 3; i >= 1; --i) dl->AddRectFilled(ImVec2(a.x - i, a.y - i + 2), ImVec2(b.x + i, b.y + i + 3), IM_COL32(0, 0, 0, 34), r + i);
    const int from = dl->VtxBuffer.Size;
    dl->AddRectFilled(a, b, kPanel, r);
    if (g.panel2 != g.panel) ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, from, dl->VtxBuffer.Size, a, ImVec2(a.x, b.y), g.panel, g.panel2);
    dl->AddRect(ImVec2(a.x + 0.5f, a.y + 0.5f), ImVec2(b.x - 0.5f, b.y - 0.5f), kRule, r, 0, Px(1));
}
inline void Leader(ImDrawList* dl, float x0, float x1, float y, float alpha = 0.55f) {
    const float step = 5.0f * S(), d = Px(1.2f);
    if (x1 - x0 < step * 3) return;
    const ImU32 c = Col(kMuted, alpha);
    y = std::floor(y);
    for (float x = std::ceil(x0 / step) * step; x + d <= x1; x += step) dl->AddRectFilled(ImVec2(std::floor(x), y), ImVec2(std::floor(x) + d, y + d), c);
}
// the panel behind the current window (call right after ImGui::Begin)
inline int g_front;                                       // until this frame a window opened from the window t7 mods stays in front of the game's pages
inline void Sheet() {
    if (g_front && ImGui::GetFrameCount() <= g_front) { g_front = ImGui::GetFrameCount() + 2; if (!ImGui::GetCurrentContext()->OpenPopupStack.Size) ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow()); }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
    dl->PushClipRectFullScreen();
    Paper(dl, wp, ImVec2(wp.x + ws.x, wp.y + ws.y));
    dl->PopClipRect();
    ImGuiWindow* const w = ImGui::GetCurrentWindow();
    if (!w->ScrollbarY || w->ScrollMax.y < 1) return;    // ImGui has drawn the window's own scroll bar already, under the panel: once more
    const ImRect r = ImGui::GetWindowScrollbarRect(w, ImGuiAxis_Y);
    const float in = Px(2.5f), all = r.GetHeight() - 2 * in, seen = w->InnerRect.GetHeight(), part = seen / (seen + w->ScrollMax.y);
    float h = all * part; const float least = ImGui::GetStyle().GrabMinSize; if (h < least) h = least;
    const float y = r.Min.y + in + (all - h) * w->Scroll.y / w->ScrollMax.y;
    dl->PushClipRect(r.Min, r.Max, false);
    dl->AddRectFilled(ImVec2(r.Min.x + in, y), ImVec2(r.Max.x - in, y + h), ImGui::GetActiveID() == ImGui::GetWindowScrollbarID(w, ImGuiAxis_Y) ? kOrange : kLine, (r.GetWidth() - 2 * in) * 0.5f);
    dl->PopClipRect();
}
// the orange plate with the lowercase t7, h high; gives its width
inline float Plate(ImDrawList* dl, ImVec2 a, float h) {
    Font f(fBlack, h / S() * 0.80f);
    const ImVec2 t = ImGui::CalcTextSize("t7");
    const float w = std::floor(t.x + h * 0.44f);
    dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), kPlate, h * 0.22f);
    dl->AddText(ImVec2(std::floor(a.x + (w - t.x) * 0.5f), std::floor(a.y + (h - t.y) * 0.5f)), kOnPlate, "t7");
    return w;
}
// a line of hazard tape
inline void Tape(ImDrawList* dl, ImVec2 a, ImVec2 b) {
    const float h = b.y - a.y, step = std::floor(11 * S()), w = step * 0.5f;
    dl->PushClipRect(a, b, true);
    for (float x = a.x - step; x < b.x + step; x += step) dl->AddQuadFilled(ImVec2(x, b.y), ImVec2(x + h, a.y), ImVec2(x + h + w, a.y), ImVec2(x + w, b.y), kPlate);
    dl->PopClipRect();
}
// The slim header at the top edge of the window, whatever its padding: t7 mods | the mod's name, the X (true when clicked), hazard tape. In place of paper's
// title and clip and lower than they were. Where the cursor stood before does not matter
inline bool Title(const char* title, const char* closeTip = nullptr) {
    ImGuiWindow* w = ImGui::GetCurrentWindow();
    if (w->SkipItems) return false;
    const float k = S(), h = std::floor(kBarH * k), tape = Px(kTape), pad = std::floor(9 * k), c = std::floor(20 * k);
    const ImVec2 a(w->Pos.x, w->Pos.y - w->Scroll.y);
    const bool bar = w->ScrollbarY && w->ScrollMax.y >= 1;      // an odd scale can leave an empty one
    const float right = bar ? w->InnerRect.Max.x : w->Pos.x + w->Size.x, left = ImGui::GetCursorScreenPos().x;
    const ImVec2 widest = w->DC.CursorMaxPos;             // the X stands in the padding: it must not make the window wider
    ImDrawList* dl = w->DrawList;
    ImGui::PushClipRect(w->Pos, ImVec2(right, w->Pos.y + w->Size.y), false);
    dl->AddRectFilled(ImVec2(a.x + 1, a.y + 1), ImVec2(right - 1, a.y + h), kBar, kRound * k - 1, bar ? ImDrawFlags_RoundCornersTopLeft : ImDrawFlags_RoundCornersTop);
    Tape(dl, ImVec2(a.x + 1, a.y + h), ImVec2(right - 1, a.y + h + tape));
    float x = a.x + pad;
    x += Plate(dl, ImVec2(x, a.y + std::floor(4 * k)), std::floor(20 * k)) + std::floor(5 * k);
    const auto word = [&](float size, ImU32 color, const char* t) { Font f(fBlack, size); const ImVec2 s = ImGui::CalcTextSize(t); dl->AddText(ImVec2(x, std::floor(a.y + (h - s.y) * 0.5f)), color, t); x += s.x; };
    word(14, kInk, "mods");
    float wide = 0;
    const float name = x + std::floor(17 * k) + Px(1), q0 = right - pad - c + 3 * k;
    if (title[0]) {
        x += std::floor(8 * k); dl->AddRectFilled(ImVec2(x, a.y + 8 * k), ImVec2(x + Px(1), a.y + h - 8 * k), kLine); x = name;
        const float room = q0 - 6 * k - x;
        float size = 16;
        for (;; size -= 0.5f) { Font f(fBlack, size); wide = ImGui::CalcTextSize(title).x; if (wide <= room || size <= 11) break; }      // a long name in a narrow window
        ImGui::PushClipRect(ImVec2(x, w->Pos.y), ImVec2(x + room, w->Pos.y + w->Size.y), true);
        word(size, kInk, title);
        ImGui::PopClipRect();
    }
    const ImVec2 q(q0, a.y + std::floor((h - c) * 0.5f));
    ImGui::SetCursorScreenPos(q);
    const bool closed = ImGui::InvisibleButton("##close", ImVec2(c, c)), over = ImGui::IsItemHovered();
    if (over) dl->AddRectFilled(q, ImVec2(q.x + c, q.y + c), Rgb(200, 48, 40), 4 * k);
    const float in = 5.5f * k;
    const ImU32 cross = over ? Rgb(255, 255, 255) : kRed;
    dl->AddLine(ImVec2(q.x + in, q.y + in), ImVec2(q.x + c - in, q.y + c - in), cross, 2.4f * k);
    dl->AddLine(ImVec2(q.x + c - in, q.y + in), ImVec2(q.x + in, q.y + c - in), cross, 2.4f * k);
    ImGui::PopClipRect();
    if (over && closeTip) Tip(closeTip);
    w->DC.CursorMaxPos = widest;
    ImGui::SetCursorScreenPos(ImVec2(left, a.y));
    ImGui::Dummy(ImVec2(name + wide + 6 * k + c + pad - left - ImGui::GetStyle().WindowPadding.x, h + tape + std::floor(3 * k)));      // so wide a window of free width must be
    return closed;
}
inline void Rule() {
    const float k = S();
    const ImVec2 p = ImGui::GetCursorScreenPos(); const float full = ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + std::floor(2 * k)), ImVec2(p.x + full, p.y + std::floor(2 * k) + Px(1)), kRule);
    ImGui::Dummy(ImVec2(full, 6 * k));
}
inline bool Button(const char* text, ImVec2 size, bool selected, float fontSize = kCaps, float height = 0) {
    ImGuiWindow* w = ImGui::GetCurrentWindow();
    if (w->SkipItems) return false;
    char up[192]; Upper(text, up, sizeof up);
    ImVec2 ts; for (;; fontSize -= 0.5f) { Font f(fBold, fontSize); ts = ImGui::CalcTextSize(up); if (size.x <= 0 || ts.x <= size.x - 6 * S() || fontSize <= 9) break; }      // a longer word of another language is smaller
    const float bw = size.x > 0 ? size.x : ts.x + 26 * S(), bh = height > 0 ? height : RowH(), r = 4 * S();
    const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + bw, a.y + bh);
    const bool clicked = ImGui::InvisibleButton(text, ImVec2(bw, bh)), off = Disabled(), hov = ImGui::IsItemHovered(), lit = !off && (selected || ImGui::IsItemActive());
    ImDrawList* dl = w->DrawList;
    dl->AddRectFilled(a, b, lit ? hov && selected ? kLit : kOrange : off ? selected ? kHover : kPanel : hov ? kHover : kRaised, r);
    if (!lit) dl->AddRect(ImVec2(a.x + 0.5f, a.y + 0.5f), ImVec2(b.x - 0.5f, b.y - 0.5f), off ? selected ? kLine : kRule : hov ? kOrange : kLine, r, 0, Px(1));
    Font f(fBold, fontSize);
    dl->PushClipRect(a, b, true);
    dl->AddText(ImVec2(a.x + std::floor((bw - ts.x) * 0.5f), a.y + std::floor((bh - ts.y) * 0.5f)), lit ? kOnOrange : off ? selected ? kMuted : kOff : kInk, up);
    dl->PopClipRect();
    return clicked;
}
inline void Dim(const char* t, ImU32 c = kMuted) {
    Font f(fLabel, kSmall);
    ImGui::PushStyleColor(ImGuiCol_Text, c); ImGui::TextUnformatted(t); ImGui::PopStyleColor();
}
inline void Note(const char* t) {
    Font f(fLabel, kSmall);
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(t); ImGui::PopTextWrapPos(); ImGui::PopStyleColor();
}
inline void Sub(const char* title) {                      // a section: a short orange mark, small capitals, a fine line
    ImGui::Dummy(ImVec2(0, 3 * S()));
    const float k = S(), full = ImGui::GetContentRegionAvail().x;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    char up[160]; Upper(title, up, sizeof up);
    Font f(fBold, kSmall); const ImVec2 ts = ImGui::CalcTextSize(up);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(p.x, p.y + 2 * k), ImVec2(p.x + Px(3), p.y + ts.y - 2 * k), kOrange, k);
    dl->AddText(ImVec2(p.x + 8 * k, p.y), kInk, up);
    const float x = p.x + ts.x + 16 * k, y = std::floor(p.y + ts.y * 0.55f);
    if (x < p.x + full) dl->AddRectFilled(ImVec2(x, y), ImVec2(p.x + full, y + Px(1)), kRule);
    ImGui::Dummy(ImVec2(full, ts.y + 2 * k));
}
// a bar in its groove: part 0 to 1, for progress and gauges
inline void Bar(ImDrawList* dl, ImVec2 a, ImVec2 b, float part, ImU32 fill) {
    const float t = part > 1 ? 1 : part > 0 ? part : 0, r = (b.y - a.y) * 0.3f, in = Px(1.5f);      // no number (NaN) is an empty bar
    dl->AddRectFilled(a, b, kBar, r);
    if (t > 0) dl->AddRectFilled(ImVec2(a.x + in, a.y + in), ImVec2(a.x + in + (b.x - a.x - 2 * in) * t, b.y - in), fill, r > in ? r - in : 0);
    dl->AddRect(ImVec2(a.x + 0.5f, a.y + 0.5f), ImVec2(b.x - 0.5f, b.y - 0.5f), kLine, r, 0, Px(1));
}
inline void Gauge(const char* label, float frac, const char* val, ImU32 fill, float valueW = 84) {
    const float k = S(), full = ImGui::GetContentRegionAvail().x, rh = std::floor(23 * k), lw = std::floor(92 * k), vw = std::floor(valueW * k);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    { Font f(fLabel, kLabel * 0.95f); const ImVec2 ts = ImGui::CalcTextSize(label); dl->AddText(ImVec2(p.x, p.y + std::floor((rh - ts.y) * 0.5f)), kInk, label); }
    { Font f(fMonoBold, kMono * 0.95f); const ImVec2 ts = ImGui::CalcTextSize(val); dl->AddText(ImVec2(p.x + full - ts.x, p.y + std::floor((rh - ts.y) * 0.5f)), kInk, val); }
    Bar(dl, ImVec2(p.x + lw, p.y + std::floor(6 * k)), ImVec2(p.x + full - vw, p.y + rh - std::floor(6 * k)), frac, fill);
    ImGui::Dummy(ImVec2(full, rh));
}
inline bool Slider(const char* id, const char* label, float* v, float lo, float hi, const char* fmt) {
    ImGuiWindow* w = ImGui::GetCurrentWindow();
    if (w->SkipItems) return false;
    const float k = S(), full = ImGui::GetContentRegionAvail().x, lineH = std::floor(21 * k), trackH = std::floor(18 * k);
    const bool off = Disabled();
    ImDrawList* dl = w->DrawList;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    char val[32]; snprintf(val, sizeof val, fmt, *v);
    { Font f(fMonoBold, kMono * 0.95f); const ImVec2 ts = ImGui::CalcTextSize(val); dl->AddText(ImVec2(p.x + full - ts.x, p.y + std::floor((lineH - ts.y) * 0.5f)), off ? kOff : kInk, val); }
    { Font f(fLabel, kLabel * 0.95f); const ImVec2 ts = ImGui::CalcTextSize(label); dl->AddText(ImVec2(p.x, p.y + std::floor((lineH - ts.y) * 0.5f)), off ? kOff : kInk, label); }
    const float kn = std::floor(7 * k), x0 = p.x + kn, x1 = p.x + full - kn, ty = std::floor(p.y + lineH + trackH * 0.5f), th = Px(2);
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + lineH));
    ImGui::InvisibleButton(id, ImVec2(full, trackH));
    const bool act = ImGui::IsItemActive(), hov = ImGui::IsItemHovered();
    bool changed = false;
    if (act && x1 > x0) {
        float t = (ImGui::GetIO().MousePos.x - x0) / (x1 - x0); t = t < 0 ? 0 : t > 1 ? 1 : t;
        const float nv = lo + t * (hi - lo);
        if (nv != *v) { *v = nv; changed = true; }
    }
    float t = hi > lo ? (*v - lo) / (hi - lo) : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
    const float kx = std::floor(x0 + (x1 - x0) * t);
    for (int i = 0; i <= 4; i++) { const float x = std::floor(x0 + (x1 - x0) * i / 4); dl->AddRectFilled(ImVec2(x, ty - std::floor(5 * k)), ImVec2(x + Px(1), ty + std::floor(5 * k)), kRule); }
    dl->AddRectFilled(ImVec2(x0, ty - th), ImVec2(x1, ty + th), kLine, th);
    dl->AddRectFilled(ImVec2(x0, ty - th), ImVec2(kx, ty + th), off ? kOff : kOrange, th);
    if (act || hov) dl->AddCircleFilled(ImVec2(kx, ty), 9 * k, Col(kOrange, 0.35f));
    dl->AddCircleFilled(ImVec2(kx, ty), 6.5f * k, off ? kOff : kInk);
    if (!off) dl->AddCircleFilled(ImVec2(kx, ty), 3 * k, kOrange);
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + lineH + trackH));
    ImGui::Dummy(ImVec2(full, std::floor(3 * k)));
    return changed;
}
template <int N> int ButtonRow(const char* const (&labels)[N], int selected, int idBase, float fontSize = kCaps * 0.88f, const bool* sel = nullptr) {
    const float k = S(), gap = std::floor(4 * k), full = ImGui::GetContentRegionAvail().x, bw = std::floor((full - gap * (N - 1)) / N);
    int hit = -1;
    for (int i = 0; i < N; i++) {
        if (i) ImGui::SameLine(0, gap);
        ImGui::PushID(idBase + i);
        if (Button(labels[i], ImVec2(i == N - 1 ? full - (bw + gap) * (N - 1) : bw, 0), sel ? sel[i] : selected == i, fontSize, std::floor(26 * k))) hit = i;
        ImGui::PopID();
    }
    return hit;
}
// A key as a cap, its text at y; gives the width. dl null: only measure
inline float Cap(ImDrawList* dl, float x, float y, const char* key, float size = kSmall) {
    Font f(fBold, size);
    const float k = S(), pad = std::floor(6 * k);
    const ImVec2 t = ImGui::CalcTextSize(key), a(x, y - std::floor(2 * k)), b(x + t.x + 2 * pad, y + t.y + std::floor(2 * k));
    if (dl) {
        dl->AddRectFilled(ImVec2(a.x, a.y), ImVec2(b.x, b.y + Px(1.5f)), kLine, 3.5f * k);      // its lower edge, as on a keyboard
        dl->AddRectFilled(a, b, kHover, 3.5f * k);
        dl->AddRect(ImVec2(a.x + 0.5f, a.y + 0.5f), ImVec2(b.x - 0.5f, b.y - 0.5f), kLine, 3.5f * k, 0, Px(1));
        dl->AddText(ImVec2(x + pad, y), kInk, key);
    }
    return b.x - a.x;
}
// no clip stands above the window any more: only a little room
inline ImVec2 KeepOnScreen(float room = 4.0f) { return paper::KeepOnScreen(room); }
}  // namespace dark
