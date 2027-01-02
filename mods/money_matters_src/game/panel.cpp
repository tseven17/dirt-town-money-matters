// Money Matters: the panel at the left of the screen, in the dark look of all t7 mods. Small: your place, your money, the key.
// Clicked (or with the key) it opens: this game, contests, overall, earlier games, and a player's card.
#include "t7_window.h"
#include "mm.h"
#include "lock.h"
#include "respawn.h"
#include "pay.h"
#include "upgrades.h"
#include "upgrade_rules.h"
#include "awards.h"
#include "machine_types.h"
#include "plain.h"
#include "say.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <ctime>
#include <cstring>
#include <deque>

namespace mm {
namespace {
enum class Page { Now, Contest, Records, Upgrades };
bool g_open;
Page g_page;
int g_card;                                              // the open side of a player's card
int g_badge = -1;                                        // the badge that is looked at on it, -1: the first
std::string g_board, g_who;                              // an earlier game, a player: open on top of the page
View g_view;
ULONGLONG g_view_at;
ImGuiErrorRecoveryState g_recover;

// ---- movement: a value that glides to where it should be; what is new starts at from
std::map<std::string, double> g_moves;
bool g_moving = true;                                    // the setting "animations"
double glide(const std::string& key, double to, double from, double speed = 9) {
    auto [it, fresh] = g_moves.try_emplace(key, from);
    double& v = it->second;
    if (!g_moving) return v = to;
    v += (to - v) * (1 - std::exp(-speed * std::min(0.1f, ImGui::GetIO().DeltaTime)));
    if (std::fabs(to - v) < 0.002 * std::max(1.0, std::fabs(to))) v = to;
    return v;
}
double g_turned;                                         // when the page was turned: its bars and figures start again
void turn() { g_moves.clear(); g_turned = ImGui::GetTime(); }
struct Gain { double money = 0, at = -100; std::string ore; };
std::map<std::string, Gain> g_gains;                     // fresh deliveries, to light up
float glow(const std::string& id) {
    auto it = g_gains.find(id);
    return it == g_gains.end() ? 0 : (float)std::max(0.0, 1 - (ImGui::GetTime() - it->second.at) / 5);
}

std::string day(long long t) {
    tm d = {};
    time_t v = (time_t)t;
    char s[24] = "";
    const char *const c = t7lang::g_code, *const way = !strncmp(c, "en", 2) ? "%d %b %Y" : !strncmp(c, "fr", 2) ? "%d/%m/%Y" : "%d.%m.%Y";       // the names of the months are only there in English
    if (t > 0 && !localtime_s(&d, &v)) print_date(s, sizeof s, way, d);
    return s;
}
std::string cut(const std::string& s, float width) {     // to a width, with dots, never inside a UTF-8 letter
    if (ImGui::CalcTextSize(s.c_str()).x <= width) return s;
    std::string o = s;
    while (!o.empty() && ImGui::CalcTextSize((o + "...").c_str()).x > width) {
        while (!o.empty() && ((unsigned char)o.back() & 0xC0) == 0x80) o.pop_back();
        if (!o.empty()) o.pop_back();
    }
    return o + "...";
}
using dark::Tip;
// how large a text can be so that it is not wider than room; as large as size, never below least
float fits(ImFont* font, float size, float least, float room, const char* text) {
    for (; size > least; size -= 0.5f) { dark::Font f(font, size); if (ImGui::CalcTextSize(text).x <= room) break; }
    return size;
}
std::string dots(const std::string& s, size_t most) { return s.size() <= most ? s : clip(s, most - 3) + "..."; }       // a name for a sentence
std::string capitals(const std::string& s) { std::string o; for (const char* p = s.c_str(); *p;) { char c[4]; o.append(c, (size_t)t7lang::Put(t7lang::Capital(t7lang::Next(p)), c)); } return o; }
std::string lower(const std::string& s) {                // the other way: for a name in the middle of a sentence
    std::string o;
    for (const char* p = s.c_str(); *p;) { unsigned u = t7lang::Next(p); if ((u >= 'A' && u <= 'Z') || (u >= 0xC0 && u <= 0xDE && u != 0xD7) || (u >= 0x410 && u < 0x430)) u += 32; else if (u >= 0x400 && u < 0x410) u += 80; char c[4]; o.append(c, (size_t)t7lang::Put(u, c)); }
    return o;
}
std::string ore_word(const std::string& name) { return TrOf(name.c_str()); }                 // ores are English wherever they are kept, compared or sent
std::string map_word(const std::string& map) {           // "Stonefall Canyon (save 3)", as the scores file has it
    const size_t i = map.rfind(" (save ");
    return i == std::string::npos || map.back() != ')' ? map : form(Tr("%s (save %s)"), map.substr(0, i).c_str(), map.substr(i + 7, map.size() - i - 8).c_str());
}
float wide(const std::string& t) { return ImGui::CalcTextSize(t.c_str()).x; }       // in the font that is on
float wide(ImFont* font, float size, const std::string& t) { dark::Font f(font, size); return wide(t); }
// a button over the whole width or w: its words get smaller until they fit, then dots
bool button(const std::string& text, float w, bool selected, float size, float height = 0) {
    const float room = w - 8 * dark::S();
    size = fits(dark::fBold, size, 9, room, capitals(text).c_str());
    std::string t;
    { dark::Font f(dark::fBold, size); t = cut(capitals(text), room); }
    return dark::Button(t.c_str(), ImVec2(w, 0), selected, size, height);
}
// a heading that may hold a name of any length
void heading(const std::string& text) {
    std::string t;
    { dark::Font f(dark::fBold, dark::kSmall); t = cut(capitals(dots(text, 120)), ImGui::GetContentRegionAvail().x - 10 * dark::S()); }
    dark::Sub(t.c_str());
}
// one line: text left, value right, dots between; true when clicked
bool line(int id, const std::string& left, const std::string& right, bool strong, bool click, const char* hint = nullptr) {
    const float k = dark::S(), h = std::floor(25 * k);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float full = ImGui::GetContentRegionAvail().x;
    bool hit = false;
    if (click) {
        ImGui::PushID(id);
        hit = ImGui::InvisibleButton("##line", ImVec2(full, h));
        ImGui::PopID();
        if (ImGui::IsItemHovered()) {
            dl->AddRectFilled(p, ImVec2(p.x + full, p.y + h), dark::Col(dark::kInk, 0.11f));
            if (hint) Tip(hint);
        }
    } else ImGui::Dummy(ImVec2(full, h));
    float rw;
    const float lw = wide(strong ? dark::fBold : dark::fLabel, dark::kLabel, left);       // the value gets smaller before the words on the left lose letters
    { dark::Font f(dark::fMonoBold, fits(dark::fMonoBold, dark::kMono, 10, full - 30 * k - std::min(lw + 1, full * 0.5f), right.c_str())); const ImVec2 t = ImGui::CalcTextSize(right.c_str()); rw = t.x;
      dl->AddText(ImVec2(p.x + full - t.x - 4 * k, p.y + (h - t.y) * 0.5f), dark::kInk, right.c_str()); }
    dark::Font f(strong ? dark::fBold : dark::fLabel, dark::kLabel);
    const std::string l = cut(left, full - rw - 30 * k);
    const ImVec2 t = ImGui::CalcTextSize(l.c_str());
    dl->AddText(ImVec2(p.x + 4 * k, p.y + (h - t.y) * 0.5f), strong ? dark::kOrange : dark::kInk, l.c_str());
    dark::Leader(dl, p.x + t.x + 12 * k, p.x + full - rw - 12 * k, p.y + h * 0.66f, 0.35f);
    return hit;
}
std::string fmt(const char* f, double v) { char t[160]; print(t, sizeof t, f, v); return t; }

ImU32 bronze() { return dark::Mix(dark::Mix(dark::Mix(dark::kTan, dark::kRed, 0.3f), dark::kGold, 0.2f), dark::kPanel, 0.12f); }

// a rank as a medal: gold, silver, bronze, then a plain ring
void medal(ImDrawList* dl, ImVec2 c, float r, int rank) {
    const float k = dark::S();
    char t[8];
    print(t, sizeof t, rank > 0 ? "%d" : "-", rank);  // no place before the first sale
    if (rank > 0 && rank <= 3) {
        const ImU32 m = rank == 1 ? dark::kGold : rank == 2 ? dark::kSilver : bronze();
        dl->AddCircleFilled(ImVec2(c.x + 1 * k, c.y + 1.5f * k), r, IM_COL32(0, 0, 0, 45), 32);
        dl->AddCircleFilled(c, r, m, 32);
        dl->AddCircle(c, r - 2.5f * k, IM_COL32(255, 255, 255, 110), 32, 1.2f * k);
    } else dl->AddCircle(c, r - 1 * k, dark::Col(dark::kInk, 0.6f), 32, 1.5f * k);
    dark::Font f(dark::fBlack, 14);
    const ImVec2 s = ImGui::CalcTextSize(t);
    dl->AddText(ImVec2(c.x - s.x * 0.5f, c.y - s.y * 0.5f), rank > 0 && rank <= 3 ? dark::kPaper : dark::kInk, t);
}
// a filled tag with cut-out capitals
float tag(ImDrawList* dl, ImVec2 p, const char* t) {
    const float k = dark::S();
    dark::Font f(dark::fBlack, 11);
    const ImVec2 s = ImGui::CalcTextSize(t);
    dl->AddRectFilled(p, ImVec2(p.x + s.x + 8 * k, p.y + s.y + 3 * k), dark::kOrange, 3 * k);
    dl->AddText(ImVec2(p.x + 4 * k, p.y + 1.5f * k), dark::kOnOrange, t);
    return s.x + 8 * k;
}

void rows(const std::vector<Row>& v) {
    if (v.empty()) { dark::Note(Tr("Nothing delivered yet. Drive a load onto a selling point or fill the load-out.")); return; }
    const float k = dark::S(), h = std::floor(41 * k);
    const bool many = v.size() > 8;
    float tw = 56 * k;                                   // the room for the tonnes at the end of the bars: as wide as the widest
    double most = 0;                                     // the longest bar
    { dark::Font f(dark::fMono, 12.5f); for (auto& r : v) { tw = std::max(tw, wide(fmt(Tr("%.0f t"), r.tonnes))); most = std::max(most, r.money); } tw += 6 * k; }
    if (many) { ImGui::BeginChild("##rows", ImVec2(0, std::ceil((h + ImGui::GetStyle().ItemSpacing.y) * 8))); dark::Own(); }
    for (int i = 0; i < (int)v.size(); i++) {
        const Row& r = v[i];
        const bool me = r.id == g_view.me;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 p = ImGui::GetCursorScreenPos();
        const float full = ImGui::GetContentRegionAvail().x;
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##row", ImVec2(full, h))) { g_who = r.id; turn(); }
        ImGui::PopID();
        const bool over = ImGui::IsItemHovered();
        p.y += std::floor((float)(glide("y" + r.id, i, i + 0.4 * i) - i) * h);         // whoever overtakes slides past
        if (const float g = glow(r.id); g > 0) dl->AddRectFilled(p, ImVec2(p.x + full, p.y + h - 2 * k), dark::Col(dark::kGold, 0.25f * g));
        if (over) {
            dl->AddRectFilled(p, ImVec2(p.x + full, p.y + h - 2 * k), dark::Col(dark::kInk, 0.10f));
            std::string s = form(Trn(r.loads, "%d load", "%d loads"), r.loads) + (r.best > 0 ? form(Tr(", the biggest %s"), money_text(r.best).c_str()) : "");
            const auto o = ore_lines(r.ores);
            if (!o.empty()) s += form(Tr(", mostly %s"), TrOf(o[0].name.c_str()));
            Tip((s + Tr(". Click for the operator's card")).c_str());
        }
        medal(dl, ImVec2(p.x + 16 * k, p.y + 18 * k), (13 + 2 * (float)glide("o" + r.id, over, 0, 16)) * k, r.money > 0.5 ? i + 1 : 0);
        const float x = p.x + (38 + 4 * (float)glide("o" + r.id, over, 0, 0)) * k, right = p.x + full - 4 * k;
        float mw;
        { dark::Font f(dark::fMonoBold, 17); const std::string m = money_text(glide("m" + r.id, r.money, 0, 6)); const ImVec2 s = ImGui::CalcTextSize(m.c_str()); mw = s.x;
          dl->AddText(ImVec2(right - s.x, p.y + 4 * k), dark::kInk, m.c_str()); }
        float nw;
        { dark::Font f(dark::fBold, 17); const float you = me ? std::max(50 * k, wide(dark::fBlack, 11, Tr("YOU")) + 24 * k) : 22 * k; const std::string n = cut(r.name, right - x - mw - you); nw = ImGui::CalcTextSize(n.c_str()).x;
          dl->AddText(ImVec2(x, p.y + 3 * k), dark::kInk, n.c_str()); }
        if (me) tag(dl, ImVec2(x + nw + 7 * k, p.y + 5 * k), Tr("YOU"));
        else if (g_view.online.count(r.id)) dl->AddCircleFilled(ImVec2(x + nw + 9 * k, p.y + 13 * k), 3.5f * k, dark::kGood, 12);
        const float y = p.y + 25 * k, bar = right - tw - x;                // earnings next to the leader's
        { dark::Font f(dark::fMono, 12.5f); const std::string t = fmt(Tr("%.0f t"), r.tonnes); const ImVec2 s = ImGui::CalcTextSize(t.c_str());
          dl->AddText(ImVec2(right - s.x, y - 3 * k), dark::kMuted, t.c_str()); }
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + bar, y + 7 * k), dark::Col(dark::kInk, 0.10f));
        const float part = (float)glide("b" + r.id, most > 0 ? r.money / most : 0, 0, 7);
        if (part > 0) dl->AddRectFilled(ImVec2(x, y), ImVec2(x + std::max(2 * k, bar * part), y + 7 * k), me ? dark::kOrange : dark::Col(dark::kInk, 0.72f));
    }
    if (many) ImGui::EndChild();
}
void crew(double money, const char* why) {
    if (money <= 0.5) return;
    line(1000, Tr("Made as a crew"), money_text(money), false, false);
    dark::Note(why);
}
ImU32 ore_ink(const std::string& n) {                  // mixed from the look's own, which can change while the game runs
    using namespace dark;
    if (n == "Azurite") return kBlue;
    if (n == "Ironstone") return Mix(kRed, kTan, 0.4f);
    if (n == "Quartz") return Mix(kViolet, kInk, 0.6f);
    if (n == "Quartz gravel") return Mix(kViolet, kOff, 0.6f);
    if (n == "Dirt") return Mix(kTan, kPanel, 0.35f);
    if (n == "Gravel") return kOff;
    if (n == "Rock") return kLine;
    if (n == "Sand") return Mix(kWarn, kInk, 0.4f);
    return Mix(kTan, kOff, 0.5f);
}
// what went out: one bar by worth, then a line an ore. of: the board, to tell who brought what
void ores(const Ores& all, const Board* of) {
    std::vector<OreLine> v = ore_lines(all);
    double sum = 0;
    for (auto& o : v) sum += o.value;
    if (sum <= 0) { dark::Note(Tr("Which ores these were is not known. New deliveries will show theirs.")); return; }
    const size_t most = 6;
    if (v.size() > most) {
        OreLine rest{TrMark("Everything else"), 0, 0};
        while (v.size() >= most) { rest.value += v.back().value; rest.tonnes += v.back().tonnes; v.pop_back(); }
        v.push_back(rest);
    }
    const float k = dark::S(), full = ImGui::GetContentRegionAvail().x, h = std::floor(21 * k), out = (float)glide("ores", 1, 0, 5);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    double at = 0;
    for (auto& o : v) {
        const float a = (float)(at / sum), b = (float)((at += o.value) / sum);
        dl->AddRectFilled(ImVec2(p.x + full * a * out, p.y + 2 * k), ImVec2(p.x + full * b * out, p.y + 14 * k), ore_ink(o.name));
    }
    ImGui::Dummy(ImVec2(full, 15 * k));
    float tw = 0, mw = 0;                                // the columns are as wide as the widest in them, and the name gets the rest
    { dark::Font f(dark::fMonoBold, 14.5f); for (auto& o : v) { tw = std::max(tw, wide(fmt(Tr("%.1f t"), o.tonnes))); mw = std::max(mw, wide(money_text(o.value))); } }
    const float tons = full - mw - 18 * k;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    for (auto& o : v) {
        p = ImGui::GetCursorScreenPos();
        ImGui::Dummy(ImVec2(full, h));
        if (of && ImGui::IsItemHovered()) {
            std::string who;
            for (auto& r : ranked(*of)) for (auto& l : ore_lines(r.ores)) if (l.name == o.name) who += (who.empty() ? "" : "\n") + r.name + fmt(Tr(": %.1f t"), l.tonnes);
            if (!who.empty()) Tip(who.c_str());
        }
        dl->AddRectFilled(ImVec2(p.x + 1 * k, p.y + 5 * k), ImVec2(p.x + 11 * k, p.y + 15 * k), ore_ink(o.name));
        { const std::string name = ore_word(o.name); const float room = tons - tw - 26 * k, size = fits(dark::fLabel, 15.5f, 12.5f, room, name.c_str()); dark::Font f(dark::fLabel, size); dl->AddText(ImVec2(p.x + 18 * k, p.y + (16.5f - size) * k), dark::kInk, cut(name, room).c_str()); }
        dark::Font f(dark::fMonoBold, 14.5f);
        const std::string t = fmt(Tr("%.1f t"), o.tonnes), m = money_text(o.value);
        dl->AddText(ImVec2(p.x + tons - wide(t), p.y + 3 * k), dark::kMuted, t.c_str());
        dl->AddText(ImVec2(p.x + full - 4 * k - ImGui::CalcTextSize(m.c_str()).x, p.y + 3 * k), dark::kInk, m.c_str());
    }
    ImGui::PopStyleVar();
}
// this game's list with everyone who plays, also who has not sold anything here yet
std::vector<Row> playing() {
    std::vector<Row> v = ranked(g_view.now);
    std::set<std::string> ids = g_view.online;
    if (!g_view.me.empty()) ids.insert(g_view.me);
    for (auto& id : ids) {
        if (std::any_of(v.begin(), v.end(), [&](const Row& r) { return r.id == id || (id.starts_with("n:") && r.name == id.substr(2)); })) continue;
        Row r;
        r.id = id;
        for (auto& o : g_view.overall) if (o.id == id) r.name = o.name;
        if (auto p = g_view.profiles.find(id); r.name.empty() && p != g_view.profiles.end()) r.name = p->second.name;
        if (r.name.empty()) r.name = id == g_view.me ? Tr("You") : Tr("Operator");
        v.push_back(r);
    }
    return v;
}
void board(const Board& b, bool live = false) {
    if (live) {
        rows(playing());
        if (b.loose_money <= 0.5 && std::none_of(b.rows.begin(), b.rows.end(), [](const Row& r) { return r.money > 0.5; })) dark::Note(Tr("Nothing sold in this game yet. Drive a load onto a selling point or fill the load-out."));
    } else if (!b.rows.empty() || b.loose_money <= 0.5) rows(ranked(b));
    crew(b.loose_money, Tr("Load-out trucks sold it and nobody was seen filling them, or it is from an earlier version."));
    if (b.loose_money > 0.5 || std::any_of(b.rows.begin(), b.rows.end(), [](const Row& r) { return r.money > 0.5; })) {
        dark::Sub(Tr("What was delivered"));
        ores(ores_of(b), &b);
    }
}
// from the top of a line in the font that is on to the top and to the end of its figures and capitals
ImVec2 figures() {
    const ImFontGlyph *a = ImGui::GetFontBaked()->FindGlyph('$'), *b = ImGui::GetFontBaked()->FindGlyph('0');
    const float to = ImGui::GetFontSize() / ImGui::GetFontBaked()->Size;
    return a && b ? ImVec2(std::min(a->Y0, b->Y0) * to, std::max(a->Y1, b->Y1) * to) : ImVec2(0, ImGui::GetFontSize());
}
// alone there is still someone to beat: yourself
void best_game(double mine) {
    const double best = g_view.best_before;
    if (best <= 0.5) return;
    const float k = dark::S(), full = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool beaten = mine > best;
    ImGui::Dummy(ImVec2(full, 27 * k));
    { const char* const what = beaten ? Tr("THIS IS YOUR BEST GAME YET") : Tr("TO BEAT: YOUR BEST OTHER GAME");
      const std::string t = beaten ? "+" + money_text(mine - best) : money_text(best);
      dark::Font f(dark::fBold, fits(dark::fBold, 12.5f, 6, full - 10 * k, (what + t).c_str()));
      dl->AddText(p, beaten ? dark::kGold : dark::kMuted, what);
      dl->AddText(ImVec2(p.x + full - ImGui::CalcTextSize(t.c_str()).x, p.y), beaten ? dark::kGold : dark::kMuted, t.c_str()); }
    const float part = (float)glide("best", std::min(1.0, mine / best), 0, 5);
    dl->AddRectFilled(ImVec2(p.x, p.y + 17 * k), ImVec2(p.x + full, p.y + 23 * k), dark::Col(dark::kInk, 0.12f));
    dl->AddRectFilled(ImVec2(p.x, p.y + 17 * k), ImVec2(p.x + full * part, p.y + 23 * k), beaten ? dark::kGold : dark::kOrange);
}
double my_money() { for (auto& r : g_view.now.rows) if (r.id == g_view.me) return r.money; return 0; }

// a framed box: small capitals over a big figure. Both get smaller until they fit, and the figure stays clear of the capitals
void box(ImVec2 a, float w, float h, const char* what, const std::string& figure) {
    const float k = dark::S(), room = w - 12 * k;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dark::Card(dl, a, ImVec2(a.x + w, a.y + h));
    float under;                                         // where the capitals end
    { dark::Font f(dark::fBold, fits(dark::fBold, 11, 6, room, what)); dl->AddText(ImVec2(a.x + 7 * k, a.y + 5 * k), dark::kMuted, what); under = a.y + 5 * k + figures().y; }
    for (float size = fits(dark::fMonoBold, 19, 6, room, figure.c_str());; size -= 0.5f) {
        dark::Font f(dark::fMonoBold, size);
        const float y = a.y + h - ImGui::GetTextLineHeight() - 4 * k;
        if (y + figures().x < under + 1.5f * k && size > 6) continue;
        dl->AddText(ImVec2(a.x + 7 * k, y), dark::kInk, figure.c_str());
        break;
    }
}
// a rubber stamp, a little askew
void stamp(const char* over, const std::string& text, const std::string& under) {
    const float k = dark::S(), full = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const ImU32 ink = dark::Col(dark::kOrange, 0.9f);
    std::string up = capitals(text), below = under;
    const float room = full - 60 * k;
    const int first = dl->VtxBuffer.Size;
    float w, size = 24;
    ImVec2 s;
    size = fits(dark::fBlack, size, 12, room, up.c_str());
    { dark::Font f(dark::fBlack, size); up = cut(up, room); s = ImGui::CalcTextSize(up.c_str()); }
    { dark::Font f(dark::fBlack, 11.5f); below = cut(below, room); w = std::max({s.x, ImGui::CalcTextSize(over).x, wide(below)}) + 30 * k; }
    const float x = p.x + (full - w) * 0.5f, y = p.y + 9 * k, h = 65 * k;
    dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), ink, 5 * k, 0, 2.6f * k);
    dl->AddRect(ImVec2(x + 4 * k, y + 4 * k), ImVec2(x + w - 4 * k, y + h - 4 * k), ink, 3 * k, 0, 1.1f * k);
    { dark::Font f(dark::fBlack, 11); const float t = ImGui::CalcTextSize(over).x; dl->AddText(ImVec2(x + (w - t) * 0.5f, y + 7 * k), ink, over); }
    { dark::Font f(dark::fBlack, size); dl->AddText(ImVec2(x + (w - s.x) * 0.5f, y + 18 * k + (26 * k - s.y) * 0.5f), ink, up.c_str()); }
    { dark::Font f(dark::fBlack, 11.5f); dl->AddText(ImVec2(x + (w - wide(below)) * 0.5f, y + 45 * k), ink, below.c_str()); }
    // it comes down on the card a moment after the card is there
    const float t = g_moving ? std::min(1.0f, std::max(0.0f, (float)(ImGui::GetTime() - g_turned - 0.35) / 0.16f)) : 1;
    const float grow = 1 + 0.9f * (1 - t) * (1 - t), lean = -0.035f - 0.12f * (1 - t), co = grow * std::cos(lean), si = grow * std::sin(lean);
    const ImVec2 c(x + w * 0.5f, y + h * 0.5f);
    for (int i = first; i < dl->VtxBuffer.Size; i++) {
        ImVec2& v = dl->VtxBuffer[i].pos;
        const float dx = v.x - c.x, dy = v.y - c.y;
        v = ImVec2(c.x + dx * co - dy * si, c.y + dx * si + dy * co);
        dl->VtxBuffer[i].col = dark::Col(dl->VtxBuffer[i].col, t * t);
    }
    ImGui::Dummy(ImVec2(full, 83 * k));
}

#include "panel_card.inc"      // badges and hours on a player's card; the note that a badge was earned

// theirs against yours: a bar that leans to who has more
void versus(const char* what, double mine, double theirs, const std::string& m, const std::string& t) {
    const float k = dark::S(), full = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(full, 29 * k));
    const float room = (full - wide(dark::fBold, 11, what)) * 0.5f - 6 * k;       // beside the words in the middle
    { dark::Font f(dark::fMonoBold, std::min(fits(dark::fMonoBold, 14.5f, 8, room, m.c_str()), fits(dark::fMonoBold, 14.5f, 8, room, t.c_str())));
      dl->AddText(p, mine >= theirs ? dark::kOrange : dark::kInk, m.c_str());
      dl->AddText(ImVec2(p.x + full - ImGui::CalcTextSize(t.c_str()).x, p.y), dark::kInk, t.c_str()); }
    { dark::Font f(dark::fBold, 11); dl->AddText(ImVec2(p.x + (full - ImGui::CalcTextSize(what).x) * 0.5f, p.y + 2 * k), dark::kMuted, what); }
    const float mid = full * (float)glide(std::string("v") + what, mine + theirs > 0 ? mine / (mine + theirs) : 0.5, 0.5, 5), y = p.y + 18 * k;
    dl->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + mid, y + 7 * k), dark::kOrange);
    dl->AddRectFilled(ImVec2(p.x + mid, y), ImVec2(p.x + full, y + 7 * k), dark::Col(dark::kInk, 0.72f));
    dl->AddRectFilled(ImVec2(p.x + full * 0.5f - 1 * k, y - 2 * k), ImVec2(p.x + full * 0.5f + 1 * k, y + 9 * k), dark::kPaper);
}
void cheers(const std::string& id, const std::string& name) {
    if (id == g_view.me || !g_view.online.count(id)) return;
    if (!g_view.modded.count(id) || g_view.no_host_mod) { dark::Note(Tr("To cheer them on, they and the host need Money Matters too.")); return; }
    const char* says[std::size(kPhrases)];               // their number is sent: each game says it in its own language
    for (size_t i = 0; i < std::size(kPhrases); i++) says[i] = TrOf(kPhrases[i]);
    const int hit = dark::ButtonRow(says, -1, 40, 11.5f);
    if (hit < 0) return;
    Act a;
    a.kind = 'c'; a.to = id; a.to_name = name; a.n = hit;
    act(a);
}

void profile(const std::string& id) {
    Row all, mine;
    int place = 0;
    for (int i = 0; i < (int)g_view.overall.size(); i++) if (g_view.overall[i].id == id) { all = g_view.overall[i]; place = i + 1; }
    for (auto& r : g_view.overall) if (r.id == g_view.me) mine = r;
    static const Profile none;
    auto it = g_view.profiles.find(id);
    Profile p = it == g_view.profiles.end() ? none : it->second;
    p.money = std::max(p.money, all.money);
    const float k = dark::S(), full = ImGui::GetContentRegionAvail().x, gap = 6 * k;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const std::string trade = trade_word(p);
    ImVec2 a = ImGui::GetCursorScreenPos();
    // name, title and trade, and how far the next title is
    if (place) medal(dl, ImVec2(a.x + 21 * k, a.y + 25 * k), 19 * k, place);
    const float x = a.x + (place ? 50 : 0) * k;
    { dark::Font f(dark::fBlack, 25); dl->AddText(ImVec2(x, a.y + 2 * k), dark::kInk, cut(all.name.empty() ? p.name : all.name, a.x + full - x).c_str()); }
    ImGui::Dummy(ImVec2(full, 50 * k));
    if (p.hours > 0) {
        const Title t = title_of(p.hours);
        std::string s = TrOf(t.name);
        if (!trade.empty()) s += ", " + trade;
        s = capitals(s);
        { dark::Font f(dark::fBold, 14); dl->AddText(ImVec2(x, a.y + 31 * k), dark::kOrange, cut(s, a.x + full - x).c_str()); }
        const ImVec2 b = ImGui::GetCursorScreenPos();
        const float part = t.next ? (float)((p.hours - t.from) / (t.to - t.from)) : 1;
        dl->AddRectFilled(b, ImVec2(b.x + full, b.y + 8 * k), dark::Col(dark::kInk, 0.12f));
        dl->AddRectFilled(b, ImVec2(b.x + full * (float)glide("rank", part, 0, 4), b.y + 8 * k), dark::kOrange);
        ImGui::Dummy(ImVec2(full, 9 * k));
        dark::Note((t.next ? form(Tr("%.1f hours in machines, %.0f more to %s"), p.hours, std::ceil(t.to - p.hours), TrOf(t.next)) : form(Tr("%.1f hours in machines, nothing left to prove"), p.hours)).c_str());
    }
    {
        std::string s = !g_view.online.count(id) ? Tr("Not in this game") : p.driving.empty() ? (g_view.modded.count(id) && !p.machines.empty() ? Tr("On foot now") : Tr("Playing now")) : form(Tr("Now in: %s"), p.driving.c_str());
        if (p.ping && g_view.online.count(id)) s += form(Tr(", ping %d ms"), p.ping);
        dark::Note(s.c_str());
    }
    const std::string name = all.name.empty() ? p.name : all.name;
    cheers(id, name);
    const char* const sides[] = {Tr("Operator"), Tr("Badges"), Tr("Loads"), Tr("Hours"), Tr("Machines")};
    if (const int hit = dark::ButtonRow(sides, g_card, 30, 11.8f); hit >= 0 && hit != g_card) { g_card = hit; g_badge = -1; turn(); }
    ImGui::Dummy(ImVec2(0, 1 * k));
    double here = 0, my_here = 0;
    for (auto& r : g_view.now.rows) { if (r.id == id) here = r.money; if (r.id == g_view.me) my_here = r.money; }
    if (g_card == 1) { badge_page(p, id == g_view.me); return; }
    if (g_card == 2) {
        a = ImGui::GetCursorScreenPos();
        const float w = std::floor((full - 2 * gap) / 3), h = 44 * k;
        const int loads = std::max(all.loads, p.loads);
        box(a, w, h, Tr("LOADS"), std::to_string((int)glide("p1", loads, 0, 6)));
        box(ImVec2(a.x + w + gap, a.y), w, h, Tr("AVERAGE LOAD"), loads ? money_text(p.money / loads) : "-");
        box(ImVec2(a.x + 2 * (w + gap), a.y), w, h, Tr("BIGGEST LOAD"), std::max(all.best, p.best_sale) > 0 ? money_text(std::max(all.best, p.best_sale)) : "-");
        ImGui::Dummy(ImVec2(full, h + 2 * k));
        dark::Sub(Tr("Delivered in all games"));
        ores(all.ores, nullptr);
        if (id == g_view.me) return;
        static const Profile nobody;
        auto m = g_view.profiles.find(g_view.me);
        const Profile& me = m == g_view.profiles.end() ? nobody : m->second;
        heading(form(Tr("You against %s"), dots(name, 40).c_str()));
        versus(Tr("THIS GAME"), my_here, here, money_text(my_here), money_text(here));
        versus(Tr("ALL GAMES"), mine.money, p.money, money_text(mine.money), money_text(p.money));
        versus(Tr("BIGGEST LOAD"), std::max(mine.best, me.best_sale), std::max(all.best, p.best_sale), money_text(std::max(mine.best, me.best_sale)), money_text(std::max(all.best, p.best_sale)));
        versus(Tr("HOURS"), me.hours, p.hours, fmt(Tr("%.0f h"), me.hours), fmt(Tr("%.0f h"), p.hours));
        versus(Tr("CONTESTS WON"), me.wins, p.wins, std::to_string(me.wins), std::to_string(p.wins));
        return;
    }
    if (g_card == 0) {
        badge_row(p, id == g_view.me);
        if (!p.machines.empty()) {
            const Machine& m = p.machines[0];
            stamp(Tr("FAVORITE MACHINE"), machine_name(m), m.tonnes >= 1 ? form(Tr("%.1f HOURS, %s T MOVED"), m.hours, money_text(m.tonnes).c_str() + 1) : form(Tr("%.1f HOURS"), m.hours));
        }
        a = ImGui::GetCursorScreenPos();
        const float w = std::floor((full - 2 * gap) / 3), h = 41 * k;
        auto dash = [](double v) { return v > 0 ? money_text(v) : std::string("-"); };
        const std::pair<const char*, std::string> cells[] = {
            {Tr("EARNED"), money_text(glide("p1", p.money, 0, 6))}, {Tr("THIS GAME"), money_text(glide("p2", here, 0, 6))}, id == g_view.me ? std::pair<const char*, std::string>{Tr("IN THE BANK"), p.account > 0 ? money_text(glide("p3", p.account, 0, 6)) : "-"} : std::pair<const char*, std::string>{Tr("DELIVERIES"), std::to_string(std::max(all.loads, p.loads))},
            {Tr("BEST GAME"), dash(p.best_game)}, {Tr("BEST DELIVERY"), dash(p.best_sale)}, {Tr("DELIVERED"), fmt(Tr("%.0f t"), glide("p4", all.tonnes, 0, 6))},
            {Tr("CONTESTS WON"), std::to_string(p.wins)}, {Tr("CHEERS RECEIVED"), std::to_string(p.cheers)}, {Tr("GAMES WITH SALES"), p.games ? std::to_string(p.games) : "-"}};
        for (int i = 0; i < 9; i++) box(ImVec2(a.x + (i % 3) * (w + gap), a.y + (i / 3) * (h + gap)), w, h, cells[i].first, cells[i].second);
        ImGui::Dummy(ImVec2(full, 3 * h + 2 * gap + 2 * k));
        upgrade_card(p);
        if (p.machines.empty() && id != g_view.me) dark::Note(Tr("Hours, machines and badges come from this player's own Money Matters, when they share them."));
        else if (id != g_view.me && !g_view.online.count(id)) dark::Note(form(Tr("As of %s"), day(p.seen).c_str()).c_str());
        return;
    }
    if (p.machines.empty()) {
        dark::Note(id == g_view.me ? Tr("Your hours show here after your first minute in a machine.") :
                                      Tr("No hours yet: they come from this player's own Money Matters, when they share them."));
        return;
    }
    if (g_card == 3) { hours_page(p, id == g_view.me); return; }
    dark::Sub(form(Trn((long long)p.machines.size(), "Timesheet: %d machine", "Timesheet: %d machines"), (int)p.machines.size()).c_str());
    ImGui::BeginChild("##hours", ImVec2(0, std::ceil(std::min<size_t>(14, p.machines.size()) * (28 * k + ImGui::GetStyle().ItemSpacing.y))));
    dark::Own();
    dl = ImGui::GetWindowDrawList();
    for (int i = 0; i < (int)p.machines.size(); i++) {
        const Machine& m = p.machines[i];
        const ImVec2 q = ImGui::GetCursorScreenPos();
        const float wide = ImGui::GetContentRegionAvail().x - 4 * k;
        ImGui::Dummy(ImVec2(wide, 28 * k));
        if (ImGui::IsItemHovered()) Tip(form(Trn(m.recoveries, "%s: %s\n%s t moved, recovered %d time", "%s: %s\n%s t moved, recovered %d times"), machine_name(m).c_str(), TrOf(class_name(m.type < 0 ? class_of(m.name, machine_name(m)) : m.type)), money_text(m.tonnes).c_str() + 1, m.recoveries).c_str());
        float hw;
        { dark::Font f(dark::fMonoBold, dark::kMono); const std::string t = fmt(Tr("%.1f h"), m.hours); const ImVec2 s = ImGui::CalcTextSize(t.c_str()); hw = s.x;
          dl->AddText(ImVec2(q.x + wide - s.x, q.y + 2 * k), dark::kInk, t.c_str()); }
        { dark::Font f(dark::fLabel, 16); dl->AddText(ImVec2(q.x, q.y + 1 * k), dark::kInk, cut(machine_name(m), wide - hw - 14 * k).c_str()); }
        const float part = (float)glide("h" + m.name, m.hours / std::max(0.01, p.machines[0].hours), 0, 5);
        dl->AddRectFilled(ImVec2(q.x, q.y + 20 * k), ImVec2(q.x + wide, q.y + 24 * k), dark::Col(dark::kInk, 0.10f));
        dl->AddRectFilled(ImVec2(q.x, q.y + 20 * k), ImVec2(q.x + std::max(2 * k, wide * part), q.y + 24 * k), i ? dark::Col(dark::kInk, 0.72f) : dark::kOrange);
    }
    ImGui::EndChild();
    if (p.moved >= 450) dark::Note(form(Tr("%s t of dirt moved: %.0f loads for a BelAZ 75710, the biggest dump truck there is."), money_text(p.moved).c_str() + 1, p.moved / 450).c_str());
}

std::string goal_name(const Contest& c) {
    return c.goal == Goal::Money ? Tr("Most money") : c.goal == Goal::Tonnes ? Tr("Most tonnes") : c.goal == Goal::Load ? Tr("Biggest load") : form(Tr("Most %s"), TrOf(c.ore.c_str()));
}
std::string goal_figure(const Contest& c, double v) { return c.goal == Goal::Money || c.goal == Goal::Load ? money_text(v) : fmt(Tr("%.1f t"), v); }
std::string clock_text(double s) { char t[16]; const int v = (int)std::ceil(s); print(t, sizeof t, "%d:%02d", v / 60, v % 60); return t; }
// a race over a few minutes
void contest_page() {
    static int goal = 0, minutes = 1;
    const Contest& c = g_view.contest;
    const float k = dark::S(), full = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const bool runs = c.id && c.left > 0;
    if (c.id) {
        dark::Sub(runs ? Tr("Contest running") : Tr("The last contest"));
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::Dummy(ImVec2(full, 40 * k));
        const std::string t = runs ? clock_text(c.left) : Tr("OVER");
        float w;
        { dark::Font f(dark::fMonoBold, fits(dark::fMonoBold, 32, 16, full * 0.4f, t.c_str())); w = ImGui::CalcTextSize(t.c_str()).x; dl->AddText(ImVec2(p.x + full - w - 4 * k, p.y + 2 * k), runs && c.left < 60 ? dark::kRed : dark::kInk, t.c_str()); }
        { const std::string goal = goal_name(c); const float room = full - w - 20 * k, size = fits(dark::fBlack, 24, 15, room, goal.c_str()); dark::Font f(dark::fBlack, size); dl->AddText(ImVec2(p.x + 4 * k, p.y + (5 + (24 - size) * 0.5f) * k), dark::kInk, cut(goal, room).c_str()); }
        const ImVec2 b = ImGui::GetCursorScreenPos();
        dl->AddRectFilled(b, ImVec2(b.x + full, b.y + 6 * k), dark::Col(dark::kInk, 0.12f));
        dl->AddRectFilled(b, ImVec2(b.x + full * (float)std::min(1.0, c.left / std::max(1.0, c.minutes * 60.0)), b.y + 6 * k), dark::kOrange);
        ImGui::Dummy(ImVec2(full, 8 * k));
        const auto v = standings(c);
        for (int i = 0; i < (int)v.size() && i < 8; i++) {
            const ImVec2 q = ImGui::GetCursorScreenPos();
            const float h = 30 * k;
            ImGui::Dummy(ImVec2(full, h - ImGui::GetStyle().ItemSpacing.y));
            const float y = q.y + (float)(glide("c" + v[i].id, i, i) - i) * h;
            medal(dl, ImVec2(q.x + 14 * k, y + 13 * k), 11 * k, i + 1);
            const std::string m = goal_figure(c, glide("cm" + v[i].id, v[i].money, 0, 6));
            float mw;
            { dark::Font f(dark::fMonoBold, 16); const ImVec2 s = ImGui::CalcTextSize(m.c_str()); mw = s.x; dl->AddText(ImVec2(q.x + full - s.x - 4 * k, y + 5 * k), dark::kInk, m.c_str()); }
            dark::Font f(dark::fBold, 16);
            dl->AddText(ImVec2(q.x + 33 * k, y + 4 * k), v[i].id == g_view.me ? dark::kOrange : dark::kInk, cut(v[i].name, full - mw - 48 * k).c_str());
        }
        if (runs) {
            if ((c.by == g_view.me || !is_guest()) && dark::Button(Tr("Call it off"), ImVec2(0, 0), false)) { Act a; a.kind = 'e'; act(a); }
            return;
        }
    }
    dark::Sub(Tr("Start a contest"));
    if (g_view.no_host_mod) { dark::Note(Tr("The host runs the contests, and this host has no Money Matters.")); return; }
    const char* const goals[] = {Tr("Most money"), Tr("Most tonnes"), Tr("Biggest load")};
    if (const int hit = dark::ButtonRow(goals, goal, 50); hit >= 0) goal = hit;
    const int n = (int)g_view.ores.size();
    const float third = std::floor((full - 5 * k * (n - 1)) / std::max(1, n));
    bool beside = true;                                  // one beside the other, or with long names one below the other
    for (auto& o : g_view.ores) beside &= wide(dark::fBold, 10, capitals(form(Tr("Most %s"), TrOf(o.c_str())))) <= third - 8 * k;
    for (int i = 0; i < n; i++) {
        if (i && beside) ImGui::SameLine(0, 5 * k);
        ImGui::PushID(70 + i);
        if (button(form(Tr("Most %s"), TrOf(g_view.ores[i].c_str())), beside ? third : full, goal == 3 + i, dark::kCaps * 0.88f, std::floor(26 * k))) goal = 3 + i;
        ImGui::PopID();
    }
    const char* const times[] = {Tr("10 minutes"), Tr("20 minutes"), Tr("30 minutes")};
    if (const int hit = dark::ButtonRow(times, minutes, 60); hit >= 0) minutes = hit;
    ImGui::Dummy(ImVec2(0, 2 * k));
    if (dark::Button(Tr("Go!"), ImVec2(full, 0), false)) {
        Act a;
        a.kind = 's'; a.n = std::min(goal, 3); a.minutes = 10 * (minutes + 1);
        if (goal >= 3 && goal - 3 < (int)g_view.ores.size()) a.ore = g_view.ores[goal - 3];
        act(a);
        turn();
    }
    dark::Note(Tr("Everyone in the game takes part, and what they deliver from now on counts. The winner gets it on their card. Alone it is you against the clock."));
}

void lock_lines() {                                       // the host's rule: modded vehicles are bought in the station's SHOP
    const char* why = nullptr;
    if (!lock_available(&why)) { if (g_view.lock) dark::Note(form(Tr("Modded vehicles are free for now: %s."), TrOf(why)).c_str()); return; }
    if (!is_guest() && dark::Button(g_view.lock ? Tr("Modded vehicles: buy first") : Tr("Modded vehicles: free"), ImVec2(0, 0), g_view.lock)) {
        if (!ml->SetSetting(MOD, "buy modded vehicles", g_view.lock ? "false" : "true")) t7lang::Toast(ml, Tr("Money Matters: your settings could not be saved"));
        g_view_at = 0;
    }
    if (!g_view.lock) return;
    auto price = [](int p) { return p > 0 ? money_text(p) : std::string(Tr("free")); };
    const Prices& p = g_view.prices;
    dark::Note(form(Tr("Buy modded ones in the station's SHOP tab, once each. Vehicles: %s, trailers: %s, attachments: %s."), price(p.vehicle).c_str(), price(p.trailer).c_str(), price(p.attachment).c_str()).c_str());
}
void pay_lines() {                                        // the host's rule: who gets the money
    const char* why = nullptr;
    if (!pay_available(&why)) { if (g_view.pay) dark::Note(form(Tr("Everyone is paid for every delivery: %s."), TrOf(why ? why : TrMark("the rule is off"))).c_str()); return; }
    if (is_guest()) { if (g_view.pay) dark::Note(Tr("Only who delivers is paid. A load-out truck pays whoever filled it.")); return; }
    if (dark::Button(g_view.pay ? Tr("Pay: who delivers") : Tr("Pay: the whole crew"), ImVec2(0, 0), g_view.pay)) {
        if (!ml->SetSetting(MOD, "only who delivers is paid", g_view.pay ? "false" : "true")) t7lang::Toast(ml, Tr("Money Matters: your settings could not be saved"));
        g_view_at = 0;
    }
    if (!g_view.pay || g_view.shared.empty()) return;
    std::string t = Tr("Still paid a share of everything, until they have Money Matters 1.2 or newer: ");
    for (size_t i = 0; i < g_view.shared.size(); i++) t += (i ? ", " : "") + dots(g_view.shared[i], 40);
    dark::Note((t + ".").c_str());
}
void respawn_lines() {                                   // the host's rule for Backspace and the station's RESPAWN
    const RespawnRule& r = g_view.respawn;
    const char* why = nullptr;
    const bool works = respawn_available(&why);
    if (!works) { if (r.mode) dark::Note(form(Tr("Teleporting is as the game has it: %s."), TrOf(why ? why : TrMark("the rule is off"))).c_str()); return; }
    const char* const says[] = {Tr("Teleporting: allowed"), Tr("Teleporting: at a cost"), Tr("Teleporting: no vehicles"), Tr("Teleporting: off")};
    if (!is_guest() && dark::Button(says[r.mode], ImVec2(0, 0), r.mode != 0)) {
        if (!ml->SetSetting(MOD, "teleporting", tele_word((r.mode + 1) % 4))) t7lang::Toast(ml, Tr("Money Matters: your settings could not be saved"));
        g_view_at = 0;
    }
    std::string t;
    if (r.mode == kTeleNoVehicles) t = Tr("Vehicles cannot be respawned with Backspace or from the station while they stand away from it. On foot you can.");
    else if (r.mode == kTeleOff) t = Tr("Nobody can respawn with Backspace, and the station cannot fetch or send back what stands away from it. Falling off the map still brings you back.");
    else if (r.mode == kTelePaid) t = Tr("Respawning a vehicle from away costs money, and it is sent back only from near the station.");
    if (r.mode == kTelePaid && r.cost > 0) t += " " + form(r.climb > 0 ? Tr("Your next one: %s, and more each time.") : Tr("Your next one: %s."), money_text(respawn_next()).c_str());
    if (!t.empty()) dark::Note(t.c_str());
}
void upgrades_page() {
    dark::Sub(Tr("Better machines"));
    const char* why = nullptr;
    const bool work = upgrades_available(&why);
    if (!work) dark::Note(form(Tr("Not at work: %s."), TrOf(why)).c_str());
    if (!is_guest()) {
        const bool on = yes("upgrades", false);
        if (dark::Button(on ? Tr("Upgrades: on for everyone") : Tr("Upgrades: off"), ImVec2(0, 0), on) && !ml->SetSetting(MOD, "upgrades", on ? "false" : "true")) t7lang::Toast(ml, Tr("Money Matters: your settings could not be saved"));
    }
    const auto list = upgrades_list();
    if (list.empty()) return;
    const float k = dark::S(), full = ImGui::GetContentRegionAvail().x;
    int have = 0;
    double left = 0;
    for (auto& u : list) { have += u.level; left += u.left; }
    line(1999, Tr("Levels bought"), form(Tr("%d of %d"), have, (int)list.size() * kUpLevels), true, false);
    dark::Note(left > 0 ? form(Tr("Paid once from your own account, for whatever machine you drive, in every save. Everything still to buy: %s."), money_text(left).c_str()).c_str() : Tr("Every machine you drive is at its best. Nothing left to buy."));
    const bool open = std::any_of(list.begin(), list.end(), [](const UpgradeLine& u) { return u.can_buy; });
    std::string told;                                    // a reason that holds for all is said once
    for (int i = 0; i < (int)list.size(); i++) {
        const UpgradeLine& u = list[i];
        ImGui::PushID(i);
        ImGui::Dummy(ImVec2(0, 3 * k));
        line(2000 + i, u.name, u.effect.empty() ? "-" : u.effect.substr(0, u.effect.find(' ')), false, false);
        const ImVec2 b = ImGui::GetCursorScreenPos();
        pips(ImVec2(b.x + 4 * k, b.y), full - 8 * k, 8 * k, 3 * k, u.level, u.used);
        ImGui::Dummy(ImVec2(full, 9 * k));
        if (!u.fits) dark::Note(Tr("Does nothing on the machine you are in."));
        else if (!u.here.empty() && u.used) dark::Note(form(Tr("In this machine now: %s."), u.here.c_str()).c_str());
        const std::string offer = u.price > 0 ? form(Tr("Level %d, %s: %s"), u.level + 1, u.next.c_str(), money_text(u.price).c_str()) : "";
        static ULONGLONG calm;                           // a double click is one purchase
        if (u.can_buy) { if (button(offer, full, false, dark::kCaps * 0.88f) && GetTickCount64() >= calm) { calm = GetTickCount64() + 1000; upgrades_buy(i); } }
        else if (!offer.empty()) {
            dark::Note((offer + (work && u.why != told && !u.why.empty() ? ". " + u.why + "." : "")).c_str());
            if (!open) told = u.why;
        }
        ImGui::PopID();
    }
}
bool g_earlier;                                          // the Records page shows earlier games, else everyone over all games
void earlier() {
    const Board* b = nullptr;
    for (auto& o : g_view.past) if (o.uid == g_board) b = &o;
    if (b) {
        static std::string sure;                     // the board the first click was for
        heading(dots(map_word(b->map), 44) + ", " + day(b->last));
        board(*b);
        if (dark::Button(Tr("Back"), ImVec2(0, 0), false)) { g_board.clear(); sure.clear(); turn(); return; }
        ImGui::SameLine();
        if (dark::Button(sure == b->uid ? Tr("Remove for good?") : Tr("Remove"), ImVec2(0, 0), false)) {
            if (sure != b->uid) sure = b->uid;
            else { forget_board(b->uid); g_board.clear(); sure.clear(); g_view_at = 0; turn(); return; }
        }
        if (sure == b->uid) dark::Note(Tr("It goes from this list and from your totals."));
        return;
    }
    dark::Sub(Tr("Other saves and sessions"));
    if (g_view.past.empty()) dark::Note(Tr("Your other games show here once something was sold in them."));
    const float each = std::floor(25 * dark::S()) + ImGui::GetStyle().ItemSpacing.y;
    ImGui::BeginChild("##past", ImVec2(0, std::ceil(each * std::min<size_t>(9, std::max<size_t>(1, g_view.past.size())))));
    dark::Own();
    for (int i = 0; i < (int)g_view.past.size(); i++) {
        const Board& o = g_view.past[i];
        if (line(i, o.host.empty() ? map_word(o.map) : form(Tr("%s, with %s"), map_word(o.map).c_str(), o.host == "the host" ? Tr("the host") : o.host.c_str()), day(o.last), false, true, Tr("Show this board"))) { g_board = o.uid; turn(); }
    }
    ImGui::EndChild();
    dark::Note(Tr("Load a save again and its board goes on where it stopped."));
}
void opened() {
    if (dark::Title("MONEY MATTERS", Tr("Make it small"))) g_open = false;
    const char* const tabs[] = {Tr("This game"), Tr("Contest"), Tr("Records"), Tr("Upgrades")};
    const int hit = dark::ButtonRow(tabs, g_who.empty() ? (int)g_page : -1, 10);
    if (hit >= 0) { g_page = (Page)hit; g_board.clear(); g_who.clear(); turn(); }
    ImGui::Dummy(ImVec2(0, 3 * dark::S()));
    if (!g_who.empty()) {
        profile(g_who);
        if (dark::Button(Tr("Back"), ImVec2(0, 0), false)) { g_who.clear(); turn(); }
        return;
    }
    if (g_page == Page::Now) {
        badge_strip();
        heading(map_word(g_view.now.map));
        board(g_view.now, true);
        if (g_view.now.rows.size() <= 1 && my_money() > 0.5) best_game(my_money());   // nothing earned here yet: only this game's $0
        if (g_view.no_host_mod) dark::Note(Tr("The host has no Money Matters: this board starts when you join, and nobody is named for the load-out's trucks."));
        lock_lines();
        pay_lines();
        respawn_lines();
    } else if (g_page == Page::Contest) contest_page();
    else if (g_page == Page::Upgrades) upgrades_page();
    else {
        const char* const sides[] = {Tr("All games"), Tr("Earlier games")};
        if (const int hit = dark::ButtonRow(sides, g_earlier, 320, 11.8f); hit >= 0 && hit != (int)g_earlier) { g_earlier = hit == 1; g_board.clear(); turn(); }
        if (g_earlier) { earlier(); return; }
        dark::Sub(Tr("All maps, solo too"));
        rows(g_view.overall);
        crew(g_view.crew, Tr("Sales in crews where nobody was seen filling the trucks. They count for no one."));
        Ores all;
        for (auto& r : g_view.overall) if (r.id == g_view.me) all = r.ores;
        if (!all.empty()) { dark::Sub(Tr("Your own deliveries")); ores(all, nullptr); }
        dark::Note(Tr("You and everyone you have played with. Friends who have the mod bring their own total."));
    }
}
void made_by() {
    const float full = ImGui::GetContentRegionAvail().x, k = dark::S();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    dark::Font f(dark::fLabel, 11.5f);
    const char* t = Tr("Created by T7");
    const ImVec2 s = ImGui::CalcTextSize(t);
    ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + full - s.x - 2 * k, p.y), dark::Col(dark::kInk, 0.55f), t);
    ImGui::Dummy(ImVec2(full, s.y));
}
// minimised: one slip with your place, your money and the key that opens the big one
std::string g_key;                                       // the "open key" as it is set now, "" when it is off
float g_small_w = 150;                                   // what the slip needs, at scale 1
void small_sheet() {
    const std::vector<Row> v = ranked(g_view.now);
    int mine = -1;
    for (int i = 0; i < (int)v.size(); i++) if (v[i].id == g_view.me) mine = i;
    const float k = dark::S(), h = 26 * k;
    const ImVec2 a = ImGui::GetWindowPos(), s = ImGui::GetWindowSize();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const bool over = ImGui::IsWindowHovered();
    const Row* who = nullptr;                             // the latest delivery, for a few seconds
    for (auto& r : v) if (glow(r.id) > 0 && (!who || g_gains[r.id].at > g_gains[who->id].at)) who = &r;
    static bool more;                                    // something hangs under it
    float x = a.x + 8 * k, need = 0;                     // need: how wide the slip and what hangs under it want to be
    if (mine >= 0) {
        if (const float g = glow(v[mine].id); g > 0) dl->AddRectFilled(a, ImVec2(a.x + s.x, a.y + h), dark::Col(dark::kGold, 0.22f * g), dark::kRound * k, more ? ImDrawFlags_RoundCornersTop : 0);
        medal(dl, ImVec2(x + 8.5f * k, a.y + h * 0.5f), 8.5f * k, v[mine].money > 0.5 ? mine + 1 : 0);
        x += 23 * k;
    }
    {
        dark::Font f(dark::fMonoBold, 15);
        const std::string m = money_text(mine < 0 ? 0 : glide("s" + v[mine].id, v[mine].money, v[mine].money, 4));
        const ImVec2 t = ImGui::CalcTextSize(m.c_str());
        dl->AddText(ImVec2(x, a.y + (h - t.y) * 0.5f + 1 * k), dark::kOrange, m.c_str());
        x += t.x + 9 * k;
    }
    {   // the orange end: the key, and an arrow for the mouse
        dark::Font f(dark::fBlack, 12);
        const ImVec2 t = ImGui::CalcTextSize(g_key.c_str());
        const float w = (g_key.empty() ? 0 : t.x + 7 * k) + 21 * k, b = a.x + s.x - w, y = a.y + h * 0.5f;
        dl->AddRectFilled(ImVec2(b, a.y), ImVec2(a.x + s.x, a.y + h), over ? dark::kLit : dark::kOrange, dark::kRound * k, more ? ImDrawFlags_RoundCornersTopRight : ImDrawFlags_RoundCornersRight);
        dl->AddText(ImVec2(b + 8 * k, y - t.y * 0.5f), dark::kOnOrange, g_key.c_str());
        const float r = a.x + s.x - 11 * k;
        dl->AddTriangleFilled(ImVec2(r - 3 * k, y - 4.5f * k), ImVec2(r + 3.5f * k, y), ImVec2(r - 3 * k, y + 4.5f * k), dark::kOnOrange);
        need = x - a.x + w;
    }
    ImGui::Dummy(ImVec2(1, h - 16 * k));                   // the window adds 8 above and below
    const float up = (float)glide("gain", who != nullptr, 0, 12);
    float strips = up > 0.01f ? 20 * k * up : 0;           // what hangs under the slip
    const Contest& c = g_view.contest;
    const bool race = c.id && c.left > 0;
    if (up > 0.01f) {
        static std::string said;
        if (who) said = "+" + money_text(g_gains[who->id].money) + "  " + (who->id == g_view.me ? Tr("You") : who->name) + (g_gains[who->id].ore.empty() ? "" : ", " + ore_word(g_gains[who->id].ore));
        const float drop = 20 * k * up, y = a.y + h;
        dl->PushClipRect(ImVec2(a.x, y), ImVec2(a.x + s.x, y + drop));
        dl->AddRectFilled(ImVec2(a.x, y), ImVec2(a.x + s.x, y + drop), dark::kGold, 5 * k, race ? ImDrawFlags_RoundCornersNone : ImDrawFlags_RoundCornersBottom);
        { dark::Font f(dark::fBlack, 12.5f); if (who) need = std::max(need, wide(said) + 17 * k); dl->AddText(ImVec2(a.x + 8 * k, y + 3 * k), dark::kPaper, cut(said, s.x - 16 * k).c_str()); }
        dl->PopClipRect();
    }
    if (race) {      // a running contest: your place and the clock
        const auto stand = standings(c);
        int at = 0;
        for (int i = 0; i < (int)stand.size(); i++) if (stand[i].id == g_view.me) at = i + 1;
        const ImVec2 p(a.x, a.y + h + strips);
        strips += 20 * k;
        dl->AddRectFilled(ImVec2(p.x + 1, p.y), ImVec2(a.x + s.x - 1, p.y + 20 * k), dark::kRaised, 5 * k, ImDrawFlags_RoundCornersBottom);
        const std::string left = clock_text(c.left), t = at ? "#" + std::to_string(at) + " " + goal_name(c) : goal_name(c);
        float w;
        { dark::Font f(dark::fMonoBold, 13); w = ImGui::CalcTextSize(left.c_str()).x; dl->AddText(ImVec2(a.x + s.x - w - 6 * k, p.y + 3.5f * k), c.left < 60 ? dark::kRed : dark::kInk, left.c_str()); }
        { dark::Font f(dark::fBlack, 12); need = std::max(need, wide(t) + w + 21 * k); dl->AddText(ImVec2(a.x + 8 * k, p.y + 3 * k), dark::kInk, cut(t, s.x - w - 20 * k).c_str()); }
    }
    g_small_w = std::ceil(std::min(need, std::max(x - a.x, 360 * k)) / k);      // a very long name gets dots
    more = strips > 0;
    if (more) ImGui::Dummy(ImVec2(1, std::max(1.0f, strips - ImGui::GetStyle().ItemSpacing.y)));
    CURSORINFO mouse = {sizeof mouse};                   // while the game has the mouse, a click digs and does not mean this
    if (over && ImGui::IsMouseClicked(0) && GetCursorInfo(&mouse) && (mouse.flags & CURSOR_SHOWING)) { g_open = true; g_view_at = 0; turn(); }
}

void draw() {
    // the sheet that is out slides away to the left, then the other one slides in
    static bool big;
    static float in = 0;
    const float dt = std::min(0.05f, ImGui::GetIO().DeltaTime);
    if (!g_moving) { big = g_open; in = 1; }
    else if (big != g_open) { in -= dt * 9; if (in <= 0) { in = 0; big = g_open; g_turned = ImGui::GetTime(); } }
    else in = std::min(1.0f, in + dt * 5);
    const float k = dark::S(), w = std::floor((big ? 400 : g_small_w) * k), slide = 1 - (1 - in) * (1 - in) * (1 - in);
    char t[16] = "";
    ml->Setting(MOD, "panel height", t, sizeof t);
    for (char& c : t) if (c == ',') c = '.';
    char* end;
    const float said = (float)to_double(t, &end), pct = end == t || !std::isfinite(said) ? 40.0f : std::min(90.0f, std::max(5.0f, said));
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    static float last_h;
    float y = screen.y * pct / 100;
    if (big) y = std::max(30 * k, std::min(y, screen.y - last_h - 12 * k));
    ImGui::SetNextWindowPos(ImVec2(std::floor(14 * k - (1 - slide) * (w + 30 * k)), std::floor(y)));
    ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0), ImVec2(w, screen.y - 40 * k));
    dark::Look look;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12 * k, 8 * k));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1));
    const bool on = ImGui::Begin(big ? "##mm_open" : "##mm_small", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | (big ? 0 : ImGuiWindowFlags_NoScrollbar) | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize |
                                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking);
    if (on) {
        const ImVec2 a = ImGui::GetWindowPos(), s = ImGui::GetWindowSize();
        last_h = s.y;
        if (big) { dark::Sheet(); opened(); made_by(); } else { ImDrawList* dl = ImGui::GetWindowDrawList(); dl->PushClipRectFullScreen(); dark::Paper(dl, a, ImVec2(a.x + s.x, a.y + s.y)); dl->PopClipRect(); small_sheet(); }
    }
    ImGui::End();
}
bool guarded_draw(bool panel) {
    __try { if (panel) draw(); draw_pop(); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
}  // namespace

void badge_pop(const std::vector<Earned>& made, bool first) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    if (first || made.size() > 3) g_pops.push_back({-1, (int)made.size(), first});
    else for (auto& e : made) g_pops.push_back({e.kind, e.step, false});
}
static ULONGLONG g_frame_at;
static bool g_freed;
void panel_rest() {
    if (!g_freed || GetTickCount64() - g_frame_at < 1500) return;
    g_open = g_freed = false;
    ml->FreeMouse(MOD, 0);
}
static bool g_ask;
void panel_ask() { g_ask = true; }
void panel_close() {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    if (g_freed) ml->FreeMouse(MOD, 0);
    g_open = g_freed = g_ask = false;
    g_pops.clear(); g_gains.clear(); g_view = {}; g_view_at = 0;      // on again nothing glides on from here
}
void panel_frame(uintptr_t site) {
    static t7keys::Press press{"open key"};
    MLImGui g = {};
    const bool ui = ml->ImGui(&g) && g.context;
    if (ui) ImGui::SetCurrentContext((ImGuiContext*)g.context);          // the game's: also while nothing of ours was drawn yet
    const bool typing = ui && ImGui::GetIO().WantTextInput;
    const bool pressed = press(ml, MOD) && !typing, asked = std::exchange(g_ask, false) && !g_open, shown = yes("panel"), key = pressed || asked;
    if (asked) g_page = Page::Now;                       // the host's rules are there
    const ULONGLONG ms = g_frame_at = GetTickCount64();
    if (key || (ms - g_view_at >= 250 && (shown || g_open))) {
        g_view_at = ms;
        const Board was = g_view.now;
        fill_view(g_view, g_open != key);                // a key opens it now, or closes it
        g_moving = yes("animations");
        char key_name[48] = "";
        ml->KeyName(MOD, "open key", key_name, sizeof key_name);
        g_key = key_name;
        if (was.uid == g_view.now.uid && ImGui::GetCurrentContext())
            for (auto& r : g_view.now.rows) for (auto& o : was.rows)
                if (o.id == r.id && r.money > o.money + 0.5) {
                    std::string ore;                     // what most of it was
                    double most = 0;
                    for (auto& [m, v] : r.ores) {
                        auto had = o.ores.find(m);
                        const double d = v.value - (had == o.ores.end() ? 0 : had->second.value);
                        if (d > most) { most = d; ore = ore_name(m); }
                    }
                    g_gains[r.id] = {r.money - o.money, ImGui::GetTime(), ore};
                }
        if (was.uid == g_view.now.uid && was.rows.size() > 1 && !g_view.now.rows.empty()) {
            const Row had = ranked(was)[0], now_ = ranked(g_view.now)[0];
            if (had.id != now_.id && glow(now_.id) > 0.9f) t7lang::Toast(ml, now_.id == g_view.me ? Tr("You take first place!") : form(Tr("%s takes first place"), dots(now_.name, 40).c_str()).c_str());
        }
    }
    if (!site || !g_view.ready || !ui) g_open = false;
    else if (key) { g_open = !g_open; g_who.clear(); g_board.clear(); g_moves.clear(); }
    if (g_open) {
        ImGui::SetNextFrameWantCaptureMouse(true);       // beside the sheet too: a click or the wheel does nothing in the game
        // Esc closes the sheet, unless another mod's window has the key or someone types. Locked: the game does not see the press
        if (const ImGuiID mine = ImHashStr("money_matters"); !typing && ImGui::TestKeyOwner(ImGuiKey_Escape, mine)) {
            ImGui::SetKeyOwner(ImGuiKey_Escape, mine, ImGuiInputFlags_LockUntilRelease);
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, ImGuiInputFlags_None, mine)) g_open = false;
        }
    }
    if (g_freed != g_open) { g_freed = g_open; ml->FreeMouse(MOD, g_open); }
    bool pops;
    { std::lock_guard<std::recursive_mutex> l(g_lock); pops = !g_pops.empty(); if (pops) g_moving = yes("animations"); }
    const bool panel = g_view.ready && (shown || g_open);
    if (!site || !ui || (!panel && !pops)) return;
    paper::Begin(g);
    ImGui::ErrorRecoveryStoreState(&g_recover);
    if (!guarded_draw(panel)) {                               // leave the game's own windows whole
        ImGui::ErrorRecoveryTryToRecoverState(&g_recover);
        ml->FreeMouse(MOD, 0);
        fault("the panel", 0);
    }
}
}  // namespace mm
