// Money Matters: the panel at the left of the screen, in the loader's paper look. Small: your place, your money, the key.
// Clicked (or with the key) it opens: this game, contests, overall, earlier games, and a player's card.
#include "paper.h"
#include "mm.h"
#include "lock.h"
#include "respawn.h"
#include "pay.h"
#include "upgrades.h"
#include "upgrade_rules.h"
#include "awards.h"
#include "machine_types.h"
#include "plain.h"
#include "work.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <ctime>
#include <cstring>
#include <deque>

namespace mm {
namespace {
enum class Page { Now, Work, Company, Records, Upgrades };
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
    if (t > 0 && !localtime_s(&d, &v)) print_date(s, sizeof s, "%d %b %Y", d);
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
void tip(const char* text) {                             // on paper, whatever colours the game's tooltips have
    paper::Font f(paper::fLabel, paper::kSmall);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, paper::kPaper);
    ImGui::PushStyleColor(ImGuiCol_Border, paper::kInk);
    ImGui::PushStyleColor(ImGuiCol_Text, paper::kInk);
    ImGui::SetTooltip("%s", text);
    ImGui::PopStyleColor(3);
}
// one line: text left, value right, dots between; true when clicked
bool line(int id, const std::string& left, const std::string& right, bool strong, bool click, const char* hint = nullptr) {
    const float k = paper::S(), h = std::floor(25 * k);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float full = ImGui::GetContentRegionAvail().x;
    bool hit = false;
    if (click) {
        ImGui::PushID(id);
        hit = ImGui::InvisibleButton("##line", ImVec2(full, h));
        ImGui::PopID();
        if (ImGui::IsItemHovered()) {
            dl->AddRectFilled(p, ImVec2(p.x + full, p.y + h), paper::Col(paper::kInk, 0.11f));
            if (hint) tip(hint);
        }
    } else ImGui::Dummy(ImVec2(full, h));
    float rw;
    { paper::Font f(paper::fMonoBold, paper::kMono); const ImVec2 t = ImGui::CalcTextSize(right.c_str()); rw = t.x;
      dl->AddText(ImVec2(p.x + full - t.x - 4 * k, p.y + (h - t.y) * 0.5f), paper::kInk, right.c_str()); }
    paper::Font f(strong ? paper::fBold : paper::fLabel, paper::kLabel);
    const std::string l = cut(left, full - rw - 30 * k);
    const ImVec2 t = ImGui::CalcTextSize(l.c_str());
    dl->AddText(ImVec2(p.x + 4 * k, p.y + (h - t.y) * 0.5f), strong ? paper::kRed : paper::kInk, l.c_str());
    paper::Leader(dl, p.x + t.x + 12 * k, p.x + full - rw - 12 * k, p.y + h * 0.66f, 0.35f);
    return hit;
}
std::string fmt(const char* f, double v) { char t[160]; print(t, sizeof t, f, v); return t; }

constexpr ImU32 kGold = IM_COL32(201, 146, 32, 255), kSilver = IM_COL32(140, 140, 136, 255), kBronze = IM_COL32(160, 98, 50, 255);

// a rank as a medal: gold, silver, bronze, then a plain ring
void medal(ImDrawList* dl, ImVec2 c, float r, int rank) {
    const float k = paper::S();
    char t[8];
    print(t, sizeof t, rank > 0 ? "%d" : "-", rank);  // no place before the first sale
    if (rank > 0 && rank <= 3) {
        const ImU32 m = rank == 1 ? kGold : rank == 2 ? kSilver : kBronze;
        dl->AddCircleFilled(ImVec2(c.x + 1 * k, c.y + 1.5f * k), r, IM_COL32(0, 0, 0, 45), 32);
        dl->AddCircleFilled(c, r, m, 32);
        dl->AddCircle(c, r - 2.5f * k, IM_COL32(255, 255, 255, 110), 32, 1.2f * k);
    } else dl->AddCircle(c, r - 1 * k, paper::Col(paper::kInk, 0.6f), 32, 1.5f * k);
    paper::Font f(paper::fBlack, 14);
    const ImVec2 s = ImGui::CalcTextSize(t);
    dl->AddText(ImVec2(c.x - s.x * 0.5f, c.y - s.y * 0.5f), rank > 0 && rank <= 3 ? IM_COL32(255, 250, 235, 255) : paper::kInk, t);
}
// an inked tag with cut-out capitals
float tag(ImDrawList* dl, ImVec2 p, const char* t) {
    const float k = paper::S();
    paper::Font f(paper::fBlack, 11);
    const ImVec2 s = ImGui::CalcTextSize(t);
    dl->AddRectFilled(p, ImVec2(p.x + s.x + 8 * k, p.y + s.y + 3 * k), paper::kRed);
    dl->AddText(ImVec2(p.x + 4 * k, p.y + 1.5f * k), paper::kPaper, t);
    return s.x + 8 * k;
}

void rows(const std::vector<Row>& v) {
    if (v.empty()) { paper::Note("Nothing delivered yet. Drive a load onto a selling point or fill the load-out."); return; }
    const float k = paper::S(), h = std::floor(41 * k);
    const bool many = v.size() > 8;
    if (many) ImGui::BeginChild("##rows", ImVec2(0, std::ceil((h + ImGui::GetStyle().ItemSpacing.y) * 8)));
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
        if (const float g = glow(r.id); g > 0) dl->AddRectFilled(p, ImVec2(p.x + full, p.y + h - 2 * k), paper::Col(kGold, 0.45f * g));
        if (over) {
            dl->AddRectFilled(p, ImVec2(p.x + full, p.y + h - 2 * k), paper::Col(paper::kInk, 0.10f));
            std::string s = std::to_string(r.loads) + (r.loads == 1 ? " load" : " loads") + (r.best > 0 ? ", the biggest " + money_text(r.best) : "");
            const auto o = ore_lines(r.ores);
            if (!o.empty()) s += ", mostly " + o[0].name;
            if (r.tips + r.dumps + r.ways) s += "\nLost " + fmt("%.0f t", r.lost) + " worth " + money_text(r.lost_worth) + ": tipped over " + std::to_string(r.tips) + "x, dumped " + std::to_string(r.dumps) + "x, over the edge " + std::to_string(r.ways) + "x";
            tip((s + ". Click for the operator's card").c_str());
        }
        medal(dl, ImVec2(p.x + 16 * k, p.y + 18 * k), (13 + 2 * (float)glide("o" + r.id, over, 0, 16)) * k, r.money > 0.5 ? i + 1 : 0);
        const float x = p.x + (38 + 4 * (float)glide("o" + r.id, over, 0, 0)) * k, right = p.x + full - 4 * k;
        float mw;
        { paper::Font f(paper::fMonoBold, 17); const std::string m = money_text(glide("m" + r.id, r.money, 0, 6)); const ImVec2 s = ImGui::CalcTextSize(m.c_str()); mw = s.x;
          dl->AddText(ImVec2(right - s.x, p.y + 4 * k), paper::kInk, m.c_str()); }
        float nw;
        { paper::Font f(paper::fBold, 17); const std::string n = cut(r.name, right - x - mw - (me ? 50 : 12) * k); nw = ImGui::CalcTextSize(n.c_str()).x;
          dl->AddText(ImVec2(x, p.y + 3 * k), paper::kInk, n.c_str()); }
        if (me) tag(dl, ImVec2(x + nw + 7 * k, p.y + 5 * k), "YOU");
        else if (g_view.online.count(r.id)) dl->AddCircleFilled(ImVec2(x + nw + 9 * k, p.y + 13 * k), 3.5f * k, IM_COL32(74, 124, 62, 255), 12);
        const float y = p.y + 25 * k, tw = 62 * k, bar = right - tw - x;                // earnings next to the leader's
        { paper::Font f(paper::fMono, 12.5f); const std::string t = fmt("%.0f t", r.tonnes); const ImVec2 s = ImGui::CalcTextSize(t.c_str());
          dl->AddText(ImVec2(right - s.x, y - 3 * k), paper::kMuted, t.c_str()); }
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + bar, y + 7 * k), paper::Col(paper::kInk, 0.10f));
        const float part = (float)glide("b" + r.id, v[0].money > 0 ? r.money / v[0].money : 0, 0, 7);
        if (part > 0) dl->AddRectFilled(ImVec2(x, y), ImVec2(x + std::max(2 * k, bar * part), y + 7 * k), me ? paper::kRed : paper::Col(paper::kInk, 0.72f));
    }
    if (many) ImGui::EndChild();
}
void crew(double money, const char* why) {
    if (money <= 0.5) return;
    line(1000, "Made as a crew", money_text(money), false, false);
    paper::Note(why);
}
ImU32 ore_ink(const std::string& n) {
    static const std::map<std::string, ImU32> inks = {{"Azurite", IM_COL32(43, 92, 150, 255)}, {"Ironstone", IM_COL32(158, 74, 40, 255)}, {"Quartz", IM_COL32(178, 160, 176, 255)},
        {"Quartz gravel", IM_COL32(150, 134, 156, 255)}, {"Dirt", IM_COL32(104, 78, 52, 255)}, {"Gravel", IM_COL32(128, 126, 118, 255)}, {"Rock", IM_COL32(88, 88, 84, 255)}, {"Sand", IM_COL32(206, 176, 112, 255)}};
    auto i = inks.find(n);
    return i == inks.end() ? IM_COL32(120, 104, 80, 255) : i->second;
}
// what went out: one bar by worth, then a line an ore. of: the board, to tell who brought what
void ores(const Ores& all, const Board* of) {
    std::vector<OreLine> v = ore_lines(all);
    double sum = 0;
    for (auto& o : v) sum += o.value;
    if (sum <= 0) { paper::Note("Which ores these were is not known. New deliveries will show theirs."); return; }
    const size_t most = 6;
    if (v.size() > most) {
        OreLine rest{"Everything else", 0, 0};
        while (v.size() >= most) { rest.value += v.back().value; rest.tonnes += v.back().tonnes; v.pop_back(); }
        v.push_back(rest);
    }
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x, h = std::floor(21 * k), out = (float)glide("ores", 1, 0, 5);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    double at = 0;
    for (auto& o : v) {
        const float a = (float)(at / sum), b = (float)((at += o.value) / sum);
        dl->AddRectFilled(ImVec2(p.x + full * a * out, p.y + 2 * k), ImVec2(p.x + full * b * out, p.y + 14 * k), ore_ink(o.name));
    }
    ImGui::Dummy(ImVec2(full, 15 * k));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    for (auto& o : v) {
        p = ImGui::GetCursorScreenPos();
        ImGui::Dummy(ImVec2(full, h));
        if (of && ImGui::IsItemHovered()) {
            std::string who;
            for (auto& r : ranked(*of)) for (auto& l : ore_lines(r.ores)) if (l.name == o.name) who += (who.empty() ? "" : "\n") + r.name + fmt(": %.1f t", l.tonnes);
            if (!who.empty()) tip(who.c_str());
        }
        dl->AddRectFilled(ImVec2(p.x + 1 * k, p.y + 5 * k), ImVec2(p.x + 11 * k, p.y + 15 * k), ore_ink(o.name));
        { paper::Font f(paper::fLabel, 15.5f); dl->AddText(ImVec2(p.x + 18 * k, p.y + 1 * k), paper::kInk, cut(o.name, full * 0.42f).c_str()); }
        paper::Font f(paper::fMonoBold, 14.5f);
        const std::string t = fmt("%.1f t", o.tonnes), m = money_text(o.value);
        dl->AddText(ImVec2(p.x + full * 0.70f - ImGui::CalcTextSize(t.c_str()).x, p.y + 3 * k), paper::kMuted, t.c_str());
        dl->AddText(ImVec2(p.x + full - 4 * k - ImGui::CalcTextSize(m.c_str()).x, p.y + 3 * k), paper::kInk, m.c_str());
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
        if (r.name.empty()) r.name = id == g_view.me ? "You" : "Operator";
        v.push_back(r);
    }
    return v;
}
// ore that was tipped out, dumped or dropped on the way, by who lost it
void lost(const Board& b, bool live) {
    std::vector<Row> v;
    for (auto& r : b.rows) if (r.tips + r.dumps + r.ways) v.push_back(r);
    if (v.empty() && !live) return;
    std::stable_sort(v.begin(), v.end(), [](const Row& a, const Row& c) { return a.lost > c.lost; });
    paper::Sub("Lost on the way");
    if (v.empty()) paper::Note("Nothing yet. Ore that is dumped, falls off a truck or is lost in a tip-over shows here.");
    for (int i = 0; i < (int)v.size() && i < 8; i++) {
        const Row& r = v[i];
        line(3000 + i, r.name + (r.dumps ? ", dumped " + std::to_string(r.dumps) + "x" : "") + (r.tips ? ", tipped over " + std::to_string(r.tips) + "x" : "") + (r.ways ? ", over the edge " + std::to_string(r.ways) + "x" : ""), fmt("%.0f t, ", r.lost) + money_text(r.lost_worth), false, false);
    }
    if (!live || g_view.old.empty()) return;
    std::string who;
    for (auto& n : g_view.old) who += (who.empty() ? "" : ", ") + clip(n, 30);
    paper::Note((who + (g_view.old.size() == 1 ? " has" : " have") + " an older Money Matters: what they dump is not seen until they update.").c_str());
}
void board(const Board& b, bool live = false) {
    if (live) {
        rows(playing());
        if (b.loose_money <= 0.5 && std::none_of(b.rows.begin(), b.rows.end(), [](const Row& r) { return r.money > 0.5; })) paper::Note("Nothing sold in this game yet. Drive a load onto a selling point or fill the load-out.");
    } else if (!b.rows.empty() || b.loose_money <= 0.5) rows(ranked(b));
    crew(b.loose_money, "Load-out trucks sold it and nobody was seen filling them, or it is from an earlier version.");
    if (b.loose_money > 0.5 || std::any_of(b.rows.begin(), b.rows.end(), [](const Row& r) { return r.money > 0.5; })) {
        paper::Sub("What was delivered");
        ores(ores_of(b), &b);
    }
    lost(b, live);
}
// alone there is still someone to beat: yourself
void best_game(double mine) {
    const double best = g_view.best_before;
    if (best <= 0.5) return;
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool beaten = mine > best;
    ImGui::Dummy(ImVec2(full, 27 * k));
    { paper::Font f(paper::fBold, 12.5f);
      dl->AddText(p, beaten ? kGold : paper::kMuted, beaten ? "THIS IS YOUR BEST GAME YET" : "TO BEAT: YOUR BEST OTHER GAME");
      const std::string t = beaten ? "+" + money_text(mine - best) : money_text(best);
      dl->AddText(ImVec2(p.x + full - ImGui::CalcTextSize(t.c_str()).x, p.y), beaten ? kGold : paper::kMuted, t.c_str()); }
    const float part = (float)glide("best", std::min(1.0, mine / best), 0, 5);
    dl->AddRectFilled(ImVec2(p.x, p.y + 17 * k), ImVec2(p.x + full, p.y + 23 * k), paper::Col(paper::kInk, 0.12f));
    dl->AddRectFilled(ImVec2(p.x, p.y + 17 * k), ImVec2(p.x + full * part, p.y + 23 * k), beaten ? kGold : paper::kRed);
}
double my_money() { for (auto& r : g_view.now.rows) if (r.id == g_view.me) return r.money; return 0; }

// a framed box: small capitals over a big figure
void box(ImVec2 a, float w, float h, const char* what, const std::string& figure) {
    const float k = paper::S();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    paper::Frame(dl, a, ImVec2(a.x + w, a.y + h), paper::Px(1.5f), paper::kInk);
    { paper::Font f(paper::fBold, 11); dl->AddText(ImVec2(a.x + 7 * k, a.y + 5 * k), paper::kMuted, what); }
    float size = 19;
    for (;; size -= 1) {
        paper::Font f(paper::fMonoBold, size);
        const ImVec2 s = ImGui::CalcTextSize(figure.c_str());
        if (s.x > w - 12 * k && size > 10) continue;
        dl->AddText(ImVec2(a.x + 7 * k, a.y + h - s.y - 4 * k), paper::kInk, figure.c_str());
        break;
    }
}
// a rubber stamp, a little askew
void stamp(const char* over, const std::string& text, const std::string& under) {
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const ImU32 red = paper::Col(paper::kRed, 0.88f);
    std::string up = text;
    for (char& c : up) if (c >= 'a' && c <= 'z') c -= 32;
    const int first = dl->VtxBuffer.Size;
    float w, size = 24;
    ImVec2 s;
    for (;; size -= 1) { paper::Font f(paper::fBlack, size); s = ImGui::CalcTextSize(up.c_str()); if (s.x <= full - 60 * k || size <= 12) break; }
    { paper::Font f(paper::fBlack, 11.5f); w = std::max({s.x, ImGui::CalcTextSize(over).x, ImGui::CalcTextSize(under.c_str()).x}) + 30 * k; }
    const float x = p.x + (full - w) * 0.5f, y = p.y + 9 * k, h = 65 * k;
    dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), red, 5 * k, 0, 2.6f * k);
    dl->AddRect(ImVec2(x + 4 * k, y + 4 * k), ImVec2(x + w - 4 * k, y + h - 4 * k), red, 3 * k, 0, 1.1f * k);
    { paper::Font f(paper::fBlack, 11); const float t = ImGui::CalcTextSize(over).x; dl->AddText(ImVec2(x + (w - t) * 0.5f, y + 7 * k), red, over); }
    { paper::Font f(paper::fBlack, size); dl->AddText(ImVec2(x + (w - s.x) * 0.5f, y + 18 * k + (26 * k - s.y) * 0.5f), red, up.c_str()); }
    { paper::Font f(paper::fBlack, 11.5f); const float t = ImGui::CalcTextSize(under.c_str()).x; dl->AddText(ImVec2(x + (w - t) * 0.5f, y + 45 * k), red, under.c_str()); }
    // it comes down on the card a moment after the card is there
    const float t = g_moving ? std::min(1.0f, std::max(0.0f, (float)(ImGui::GetTime() - g_turned - 0.35) / 0.16f)) : 1;
    const float grow = 1 + 0.9f * (1 - t) * (1 - t), lean = -0.035f - 0.12f * (1 - t), co = grow * std::cos(lean), si = grow * std::sin(lean);
    const ImVec2 c(x + w * 0.5f, y + h * 0.5f);
    for (int i = first; i < dl->VtxBuffer.Size; i++) {
        ImVec2& v = dl->VtxBuffer[i].pos;
        const float dx = v.x - c.x, dy = v.y - c.y;
        v = ImVec2(c.x + dx * co - dy * si, c.y + dx * si + dy * co);
        dl->VtxBuffer[i].col = paper::Col(dl->VtxBuffer[i].col, t * t);
    }
    ImGui::Dummy(ImVec2(full, 83 * k));
}

#include "panel_card.inc"      // badges, hours and upgrades on a player's card; the note that a badge was earned
#include "panel_work.inc"      // jobs and companies

// theirs against yours: a bar that leans to who has more
void versus(const char* what, double mine, double theirs, const std::string& m, const std::string& t) {
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(full, 29 * k));
    { paper::Font f(paper::fMonoBold, 14.5f);
      dl->AddText(p, mine >= theirs ? paper::kRed : paper::kInk, m.c_str());
      dl->AddText(ImVec2(p.x + full - ImGui::CalcTextSize(t.c_str()).x, p.y), paper::kInk, t.c_str()); }
    { paper::Font f(paper::fBold, 11); dl->AddText(ImVec2(p.x + (full - ImGui::CalcTextSize(what).x) * 0.5f, p.y + 2 * k), paper::kMuted, what); }
    const float mid = full * (float)glide(std::string("v") + what, mine + theirs > 0 ? mine / (mine + theirs) : 0.5, 0.5, 5), y = p.y + 18 * k;
    dl->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + mid, y + 7 * k), paper::kRed);
    dl->AddRectFilled(ImVec2(p.x + mid, y), ImVec2(p.x + full, y + 7 * k), paper::Col(paper::kInk, 0.72f));
    dl->AddRectFilled(ImVec2(p.x + full * 0.5f - 1 * k, y - 2 * k), ImVec2(p.x + full * 0.5f + 1 * k, y + 9 * k), paper::kPaper);
}
// the Steam picture, clipped to the card like a pass photo
bool face(ImVec2 a, float size, const std::string& id) {
    const uint32_t* px = steam_face(id);
    if (!px) return false;
    const float k = paper::S(), d = size / 32;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(a.x - 2 * k, a.y - 2 * k), ImVec2(a.x + size + 2 * k, a.y + size + 2 * k), IM_COL32(250, 248, 240, 255));
    for (int y = 0; y < 32; y++)
        for (int x = 0, e; x < 32; x = e) {
            for (e = x + 1; e < 32 && px[y * 32 + e] == px[y * 32 + x]; e++) {}
            dl->AddRectFilled(ImVec2(a.x + x * d, a.y + y * d), ImVec2(a.x + e * d, a.y + (y + 1) * d), px[y * 32 + x] | 0xFF000000);
        }
    paper::Frame(dl, ImVec2(a.x - 2 * k, a.y - 2 * k), ImVec2(a.x + size + 2 * k, a.y + size + 2 * k), paper::Px(1.5f), paper::kInk);
    return true;
}
void cheers(const std::string& id, const std::string& name) {
    if (id == g_view.me || !g_view.online.count(id)) return;
    if (!g_view.modded.count(id) || g_view.no_host_mod) { paper::Note("To cheer them on, they and the host need Money Matters too."); return; }
    const int hit = paper::ButtonRow(kPhrases, -1, 40, 11.5f);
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
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x, gap = 6 * k;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const std::string trade = trade_word(p);
    ImVec2 a = ImGui::GetCursorScreenPos();
    // name, title and trade, and how far the next title is
    const bool photo = face(ImVec2(a.x + 3 * k, a.y + 4 * k), 44 * k, id);
    if (place && photo) medal(dl, ImVec2(a.x + 47 * k, a.y + 45 * k), 10 * k, place);
    else if (place) medal(dl, ImVec2(a.x + 21 * k, a.y + 25 * k), 19 * k, place);
    const float x = a.x + (photo ? 62 : place ? 50 : 0) * k;
    { paper::Font f(paper::fBlack, 25); dl->AddText(ImVec2(x, a.y + 2 * k), paper::kInk, cut(all.name.empty() ? p.name : all.name, a.x + full - x).c_str()); }
    ImGui::Dummy(ImVec2(full, (photo ? 55 : 50) * k));
    if (p.hours > 0) {
        const Title t = title_of(p.hours);
        std::string s = t.name;
        if (!trade.empty()) s += ", " + trade;
        for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32;
        { paper::Font f(paper::fBold, 14); dl->AddText(ImVec2(x, a.y + 31 * k), paper::kRed, cut(s, a.x + full - x).c_str()); }
        const ImVec2 b = ImGui::GetCursorScreenPos();
        const float part = t.next ? (float)((p.hours - t.from) / (t.to - t.from)) : 1;
        dl->AddRectFilled(b, ImVec2(b.x + full, b.y + 8 * k), paper::Col(paper::kInk, 0.12f));
        dl->AddRectFilled(b, ImVec2(b.x + full * (float)glide("rank", part, 0, 4), b.y + 8 * k), paper::kRed);
        ImGui::Dummy(ImVec2(full, 9 * k));
        paper::Note((fmt("%.1f hours in machines", p.hours) + (t.next ? fmt(", %.0f more to ", std::ceil(t.to - p.hours)) + t.next : std::string(", nothing left to prove"))).c_str());
    }
    {
        std::string s = !g_view.online.count(id) ? "Not in this game" : p.driving.empty() ? (g_view.modded.count(id) && !p.machines.empty() ? "On foot now" : "Playing now") : "Now in: " + p.driving;
        if (p.level) s += ", Steam level " + std::to_string(p.level);
        if (p.ping && g_view.online.count(id)) s += ", ping " + std::to_string(p.ping) + " ms";
        paper::Note(s.c_str());
    }
    const std::string name = all.name.empty() ? p.name : all.name;
    cheers(id, name);
    static const char* const sides[] = {"Operator", "Badges", "Loads", "Hours", "Machines"};
    if (const int hit = paper::ButtonRow(sides, g_card, 30, 11.8f); hit >= 0 && hit != g_card) { g_card = hit; g_badge = -1; turn(); }
    ImGui::Dummy(ImVec2(0, 1 * k));
    double here = 0, my_here = 0;
    for (auto& r : g_view.now.rows) { if (r.id == id) here = r.money; if (r.id == g_view.me) my_here = r.money; }
    if (g_card == 1) { badge_page(p, id == g_view.me); return; }
    if (g_card == 2) {
        a = ImGui::GetCursorScreenPos();
        const float w = std::floor((full - 2 * gap) / 3), h = 44 * k;
        const int loads = std::max(all.loads, p.loads);
        box(a, w, h, "LOADS", std::to_string((int)glide("p1", loads, 0, 6)));
        box(ImVec2(a.x + w + gap, a.y), w, h, "AVERAGE LOAD", loads ? money_text(p.money / loads) : "-");
        box(ImVec2(a.x + 2 * (w + gap), a.y), w, h, "BIGGEST LOAD", std::max(all.best, p.best_sale) > 0 ? money_text(std::max(all.best, p.best_sale)) : "-");
        a.y += h + gap;
        box(a, w, h, "TIPPED OVER", std::to_string(all.tips));
        box(ImVec2(a.x + w + gap, a.y), w, h, "OTHER SPILLS", std::to_string(all.dumps + all.ways));
        box(ImVec2(a.x + 2 * (w + gap), a.y), w, h, "ORE LOST", all.lost > 0 ? fmt("%.0f t", all.lost) : "-");
        ImGui::Dummy(ImVec2(full, 2 * h + gap + 2 * k));
        paper::Sub("Delivered in all games");
        ores(all.ores, nullptr);
        if (id == g_view.me) return;
        static const Profile nobody;
        auto m = g_view.profiles.find(g_view.me);
        const Profile& me = m == g_view.profiles.end() ? nobody : m->second;
        paper::Sub(clip("You against " + name, 60).c_str());
        versus("THIS GAME", my_here, here, money_text(my_here), money_text(here));
        versus("ALL GAMES", mine.money, p.money, money_text(mine.money), money_text(p.money));
        versus("BIGGEST LOAD", std::max(mine.best, me.best_sale), std::max(all.best, p.best_sale), money_text(std::max(mine.best, me.best_sale)), money_text(std::max(all.best, p.best_sale)));
        versus("HOURS", me.hours, p.hours, fmt("%.0f h", me.hours), fmt("%.0f h", p.hours));
        versus("CONTESTS WON", me.wins, p.wins, std::to_string(me.wins), std::to_string(p.wins));
        return;
    }
    if (g_card == 0) {
        badge_row(p, id == g_view.me);
        if (!p.machines.empty()) {
            const Machine& m = p.machines[0];
            stamp("FAVOURITE MACHINE", machine_name(m), fmt("%.1f HOURS", m.hours) + (m.tonnes >= 1 ? ", " + money_text(m.tonnes).substr(1) + " T MOVED" : ""));
        }
        a = ImGui::GetCursorScreenPos();
        const float w = std::floor((full - 2 * gap) / 3), h = 41 * k;
        auto dash = [](double v) { return v > 0 ? money_text(v) : std::string("-"); };
        const std::pair<const char*, std::string> cells[] = {
            {"EARNED", money_text(glide("p1", p.money, 0, 6))}, {"THIS GAME", money_text(glide("p2", here, 0, 6))}, id == g_view.me || p.account > 0 ? std::pair<const char*, std::string>{"IN THE BANK", p.account > 0 ? money_text(glide("p3", p.account, 0, 6)) : "-"} : std::pair<const char*, std::string>{"DELIVERIES", std::to_string(std::max(all.loads, p.loads))},
            {"BEST GAME", dash(p.best_game)}, {"BEST DELIVERY", dash(p.best_sale)}, {"DELIVERED", fmt("%.0f t", glide("p4", all.tonnes, 0, 6))},
            {"CONTESTS WON", std::to_string(p.wins)}, {"CHEERS RECEIVED", std::to_string(p.cheers)}, {"GAMES WITH SALES", p.games ? std::to_string(p.games) : "-"}};
        for (int i = 0; i < 9; i++) box(ImVec2(a.x + (i % 3) * (w + gap), a.y + (i / 3) * (h + gap)), w, h, cells[i].first, cells[i].second);
        ImGui::Dummy(ImVec2(full, 3 * h + 2 * gap + 2 * k));
        upgrade_card(p);
        if (p.machines.empty() && id != g_view.me) paper::Note("Hours, machines and badges come from this player's own Money Matters, when they share them.");
        else if (id != g_view.me && !g_view.online.count(id)) paper::Note(("As of " + day(p.seen)).c_str());
        return;
    }
    if (p.machines.empty()) {
        paper::Note(id == g_view.me ? "Your hours show here after your first minute in a machine." :
                                      "No hours yet: they come from this player's own Money Matters, when they share them.");
        return;
    }
    if (g_card == 3) { hours_page(p, id == g_view.me); return; }
    paper::Sub(("Timesheet: " + std::to_string(p.machines.size()) + (p.machines.size() == 1 ? " machine" : " machines")).c_str());
    ImGui::BeginChild("##hours", ImVec2(0, std::ceil(std::min<size_t>(14, p.machines.size()) * (28 * k + ImGui::GetStyle().ItemSpacing.y))));
    dl = ImGui::GetWindowDrawList();
    for (int i = 0; i < (int)p.machines.size(); i++) {
        const Machine& m = p.machines[i];
        const ImVec2 q = ImGui::GetCursorScreenPos();
        const float wide = ImGui::GetContentRegionAvail().x - 4 * k;
        ImGui::Dummy(ImVec2(wide, 28 * k));
        if (ImGui::IsItemHovered()) tip((machine_name(m) + ": " + class_name(m.type < 0 ? class_of(m.name, machine_name(m)) : m.type) + "\n" + money_text(m.tonnes).substr(1) + " t moved, recovered " + std::to_string(m.recoveries) + (m.recoveries == 1 ? " time" : " times")).c_str());
        float hw;
        { paper::Font f(paper::fMonoBold, paper::kMono); const std::string t = fmt("%.1f h", m.hours); const ImVec2 s = ImGui::CalcTextSize(t.c_str()); hw = s.x;
          dl->AddText(ImVec2(q.x + wide - s.x, q.y + 2 * k), paper::kInk, t.c_str()); }
        { paper::Font f(paper::fLabel, 16); dl->AddText(ImVec2(q.x, q.y + 1 * k), paper::kInk, cut(machine_name(m), wide - hw - 14 * k).c_str()); }
        const float part = (float)glide("h" + m.name, m.hours / std::max(0.01, p.machines[0].hours), 0, 5);
        dl->AddRectFilled(ImVec2(q.x, q.y + 20 * k), ImVec2(q.x + wide, q.y + 24 * k), paper::Col(paper::kInk, 0.10f));
        dl->AddRectFilled(ImVec2(q.x, q.y + 20 * k), ImVec2(q.x + std::max(2 * k, wide * part), q.y + 24 * k), i ? paper::Col(paper::kInk, 0.72f) : paper::kRed);
    }
    ImGui::EndChild();
    if (p.moved >= 450) paper::Note((money_text(p.moved).substr(1) + " t of dirt moved: " + fmt("%.0f loads for a BelAZ 75710, the biggest dump truck there is.", p.moved / 450)).c_str());
}

std::string goal_name(const Contest& c) {
    return c.goal == Goal::Money ? "Most money" : c.goal == Goal::Tonnes ? "Most tonnes" : c.goal == Goal::Load ? "Biggest load" : "Most " + c.ore;
}
std::string goal_figure(const Contest& c, double v) { return c.goal == Goal::Money || c.goal == Goal::Load ? money_text(v) : fmt("%.1f t", v); }
std::string clock_text(double s) { char t[16]; const int v = (int)std::ceil(s); print(t, sizeof t, "%d:%02d", v / 60, v % 60); return t; }
// a race over a few minutes
void contest_page() {
    static int goal = 0, minutes = 1;
    const Contest& c = g_view.contest;
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const bool runs = c.id && c.left > 0;
    if (c.id) {
        paper::Sub(runs ? "Contest running" : "The last contest");
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::Dummy(ImVec2(full, 40 * k));
        const std::string t = runs ? clock_text(c.left) : "OVER";
        float w;
        { paper::Font f(paper::fMonoBold, 32); w = ImGui::CalcTextSize(t.c_str()).x; dl->AddText(ImVec2(p.x + full - w - 4 * k, p.y + 2 * k), runs && c.left < 60 ? paper::kRed : paper::kInk, t.c_str()); }
        { paper::Font f(paper::fBlack, 24); dl->AddText(ImVec2(p.x + 4 * k, p.y + 5 * k), paper::kInk, cut(goal_name(c), full - w - 20 * k).c_str()); }
        const ImVec2 b = ImGui::GetCursorScreenPos();
        dl->AddRectFilled(b, ImVec2(b.x + full, b.y + 6 * k), paper::Col(paper::kInk, 0.12f));
        dl->AddRectFilled(b, ImVec2(b.x + full * (float)std::min(1.0, c.left / std::max(1.0, c.minutes * 60.0)), b.y + 6 * k), paper::kRed);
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
            { paper::Font f(paper::fMonoBold, 16); const ImVec2 s = ImGui::CalcTextSize(m.c_str()); mw = s.x; dl->AddText(ImVec2(q.x + full - s.x - 4 * k, y + 5 * k), paper::kInk, m.c_str()); }
            paper::Font f(paper::fBold, 16);
            dl->AddText(ImVec2(q.x + 33 * k, y + 4 * k), v[i].id == g_view.me ? paper::kRed : paper::kInk, cut(v[i].name, full - mw - 48 * k).c_str());
        }
        if (runs) {
            if ((c.by == g_view.me || !is_guest()) && paper::Button("Call it off", ImVec2(0, 0), false)) { Act a; a.kind = 'e'; act(a); }
            return;
        }
    }
    paper::Sub("Start a contest");
    if (g_view.no_host_mod) { paper::Note("The host runs the contests, and this host has no Money Matters."); return; }
    static const char* const goals[] = {"Most money", "Most tonnes", "Biggest load"};
    if (const int hit = paper::ButtonRow(goals, goal, 50); hit >= 0) goal = hit;
    for (int i = 0; i < (int)g_view.ores.size(); i++) {
        if (i) ImGui::SameLine(0, 5 * k);
        const float w = std::floor((full - 5 * k * (g_view.ores.size() - 1)) / g_view.ores.size());
        if (paper::Button(("Most " + g_view.ores[i]).c_str(), ImVec2(w, 0), goal == 3 + i, paper::kCaps * 0.88f, std::floor(26 * k))) goal = 3 + i;
    }
    static const char* const times[] = {"10 minutes", "20 minutes", "30 minutes"};
    if (const int hit = paper::ButtonRow(times, minutes, 60); hit >= 0) minutes = hit;
    ImGui::Dummy(ImVec2(0, 2 * k));
    if (paper::Button("Go!", ImVec2(full, 0), false)) {
        Act a;
        a.kind = 's'; a.n = std::min(goal, 3); a.minutes = 10 * (minutes + 1);
        if (goal >= 3 && goal - 3 < (int)g_view.ores.size()) a.ore = g_view.ores[goal - 3];
        act(a);
        turn();
    }
    paper::Note("Everyone in the game takes part, and what they deliver from now on counts. The winner gets it on their card. Alone it is you against the clock.");
}

void upgrades_page() {
    paper::Sub("Better machines");
    const char* why = nullptr;
    const bool work = upgrades_available(&why);
    if (!work) paper::Note((std::string("Not at work: ") + why + ".").c_str());
    if (!is_guest()) {
        const bool on = yes("upgrades", false);
        if (paper::Button(on ? "Upgrades: on for everyone" : "Upgrades: off", ImVec2(0, 0), on) && !ml->SetSetting(MOD, "upgrades", on ? "false" : "true")) ml->Toast("The settings file cannot be written");
    }
    const auto list = upgrades_list();
    if (list.empty()) return;
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x;
    int have = 0;
    double left = 0;
    for (auto& u : list) { have += u.level; left += u.left; }
    line(1999, "Levels bought", std::to_string(have) + " of " + std::to_string(list.size() * kUpLevels), true, false);
    paper::Note(left > 0 ? ("Paid once from your own account, for whatever machine you drive, in every save. Everything still to buy: " + money_text(left) + ".").c_str() : "Every machine you drive is at its best. Nothing left to buy.");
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
        if (!u.fits) paper::Note("Does nothing on the machine you are in.");
        else if (!u.here.empty() && u.used) paper::Note(("In this machine now: " + u.here + ".").c_str());
        const std::string offer = u.price > 0 ? "Level " + std::to_string(u.level + 1) + ", " + u.next + ": " + money_text(u.price) : "";
        static ULONGLONG calm;                           // a double click is one purchase
        if (u.can_buy) { if (paper::Button(offer.c_str(), ImVec2(full, 0), false, paper::kCaps * 0.88f) && GetTickCount64() >= calm) { calm = GetTickCount64() + 1000; upgrades_buy(i); } }
        else if (!offer.empty()) {
            paper::Note((offer + (work && u.why != told && !u.why.empty() ? ". " + u.why + "." : "")).c_str());
            if (!open) told = u.why;
        }
        ImGui::PopID();
    }
}
void paid_line() {                                       // the board counts worth: say so where less was paid
    const double less = cut_of(g_view.jobs, g_view.me);
    if (!g_view.jobs_on || less < 1) return;
    line(1997, "Paid to you so far", money_text(std::max(0.0, my_money() - less)), false, false);
    paper::Note((money_text(less) + " less than the worth on this board, for ore that was not for a job. Jobs on the Work page pay in full" + (is_guest() ? "; the host sets the percent for other ore." : "; you can change the percent for other ore there.")).c_str());
}
void pay_lines() {                                        // the host's rule: who gets the money
    const char* why = nullptr;
    if (!pay_available(&why)) { if (g_view.pay) paper::Note((std::string("Everyone is paid for every delivery: ") + (why ? why : "the rule is off") + ".").c_str()); return; }
    if (is_guest()) { if (g_view.pay) paper::Note("Only who delivers is paid. A load-out truck pays whoever filled it."); return; }
    if (paper::Button(g_view.pay ? "Pay: who delivers" : "Pay: the whole crew", ImVec2(0, 0), g_view.pay)) {
        if (!ml->SetSetting(MOD, "only who delivers is paid", g_view.pay ? "false" : "true")) ml->Toast("The settings file cannot be written");
        g_view_at = 0;
    }
    if (!g_view.pay || g_view.shared.empty()) return;
    std::string t = "Still paid a share of everything, until they have Money Matters 1.2 or newer: ";
    for (size_t i = 0; i < g_view.shared.size(); i++) t += (i ? ", " : "") + clip(g_view.shared[i], 40);
    paper::Note((t + ".").c_str());
}
void respawn_lines() {                                   // the host's rule for Backspace and the station's RESPAWN
    const RespawnRule& r = g_view.respawn;
    const char* why = nullptr;
    const bool works = respawn_available(&why);
    if (!works) { if (r.mode) paper::Note((std::string("Teleporting is as the game has it: ") + (why ? why : "the rule is off") + ".").c_str()); return; }
    static const char* const says[] = {"Teleporting: allowed", "Teleporting: at a cost", "Teleporting: no vehicles", "Teleporting: off"};
    if (!is_guest() && paper::Button(says[r.mode], ImVec2(0, 0), r.mode != 0)) {
        if (!ml->SetSetting(MOD, "teleporting", tele_word((r.mode + 1) % 4))) ml->Toast("The settings file cannot be written");
        g_view_at = 0;
    }
    std::string t;
    if (r.mode == kTeleNoVehicles) t = "Vehicles cannot be respawned with Backspace or from the station while they stand away from it. On foot you can.";
    else if (r.mode == kTeleOff) t = "Nobody can respawn with Backspace, and the station cannot fetch or send back what stands away from it. Falling off the map still brings you back.";
    else if (r.mode == kTelePaid) t = "Respawning a vehicle from away costs money.";
    if (r.mode && r.cost > 0) t += " Ordering a second one of a kind costs too. Your next: " + money_text(respawn_next()) + (r.climb > 0 ? ", and more each time." : ".");
    if (!t.empty()) paper::Note(t.c_str());
}
bool g_earlier;                                          // the Records page shows earlier games, else everyone over all games
void earlier() {
    const Board* b = nullptr;
    for (auto& o : g_view.past) if (o.uid == g_board) b = &o;
    if (b) {
        static std::string sure;                     // the board the first click was for
        paper::Sub((clip(b->map, 44) + ", " + day(b->last)).c_str());
        board(*b);
        if (paper::Button("Back", ImVec2(0, 0), false)) { g_board.clear(); sure.clear(); turn(); return; }
        ImGui::SameLine();
        if (paper::Button(sure == b->uid ? "Remove for good?" : "Remove", ImVec2(0, 0), false)) {
            if (sure != b->uid) sure = b->uid;
            else { forget_board(b->uid); g_board.clear(); sure.clear(); g_view_at = 0; turn(); return; }
        }
        if (sure == b->uid) paper::Note("It goes from this list and from your totals.");
        return;
    }
    paper::Sub("Other saves and sessions");
    if (g_view.past.empty()) paper::Note("Your other games show here once something was sold in them.");
    const float each = std::floor(25 * paper::S()) + ImGui::GetStyle().ItemSpacing.y;
    ImGui::BeginChild("##past", ImVec2(0, std::ceil(each * std::min<size_t>(9, std::max<size_t>(1, g_view.past.size())))));
    for (int i = 0; i < (int)g_view.past.size(); i++) {
        const Board& o = g_view.past[i];
        if (line(i, o.map + (o.host.empty() ? "" : ", with " + o.host), day(o.last), false, true, "Show this board")) { g_board = o.uid; turn(); }
    }
    ImGui::EndChild();
    paper::Note("Load a save again and its board goes on where it stopped.");
}
void opened() {
    ImGui::Dummy(ImVec2(0, 7 * paper::S()));               // room under the clip
    if (paper::Title("MONEY MATTERS", "Make it small")) g_open = false;
    static const char* const tabs[] = {"This game", "Work", "Company", "Records", "Upgrades"};
    const int hit = paper::ButtonRow(tabs, g_who.empty() ? (int)g_page : -1, 10);
    if (hit >= 0) { g_page = (Page)hit; g_board.clear(); g_who.clear(); turn(); }
    ImGui::Dummy(ImVec2(0, 3 * paper::S()));
    if (!g_who.empty()) {
        profile(g_who);
        if (paper::Button("Back", ImVec2(0, 0), false)) { g_who.clear(); turn(); }
        return;
    }
    if (g_page == Page::Now) {
        badge_strip();
        paper::Sub(clip(g_view.now.map, 60).c_str());
        board(g_view.now, true);
        paid_line();
        if (g_view.now.rows.size() <= 1 && my_money() > 0.5) best_game(my_money());   // nothing earned here yet: only this game's $0
        if (g_view.no_host_mod) paper::Note("The host has no Money Matters: this board starts when you join, and nobody is named for the load-out's trucks.");
        const char* why = nullptr;
        if (!lock_available(&why)) { if (g_view.lock) paper::Note((std::string("Modded vehicles are free: ") + (why ? why : "the lock is off") + ".").c_str()); }
        else if (is_guest()) { if (g_view.lock) paper::Note("The host wants modded vehicles bought in the shop before you can order them."); }
        else if (paper::Button(g_view.lock ? "Modded vehicles: buy first" : "Modded vehicles: free", ImVec2(0, 0), g_view.lock)) {
            if (!ml->SetSetting(MOD, "buy modded vehicles", g_view.lock ? "false" : "true")) ml->Toast("The settings file cannot be written");
            g_view_at = 0;
        }
        pay_lines();
        respawn_lines();
    } else if (g_page == Page::Work) work_page();
    else if (g_page == Page::Company) company_page();
    else if (g_page == Page::Upgrades) upgrades_page();
    else {
        static const char* const sides[] = {"All games", "Earlier games"};
        if (const int hit = paper::ButtonRow(sides, g_earlier, 320, 11.8f); hit >= 0 && hit != (int)g_earlier) { g_earlier = hit == 1; g_board.clear(); turn(); }
        if (g_earlier) { earlier(); return; }
        paper::Sub("All maps, solo too");
        rows(g_view.overall);
        crew(g_view.crew, "Sales in crews where nobody was seen filling the trucks. They count for no one.");
        Ores all;
        for (auto& r : g_view.overall) if (r.id == g_view.me) all = r.ores;
        if (!all.empty()) { paper::Sub("Your own deliveries"); ores(all, nullptr); }
        paper::Note("You and everyone you have played with. Friends who have the mod bring their own total.");
    }
}
void made_by() {
    const float full = ImGui::GetContentRegionAvail().x, k = paper::S();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    paper::Font f(paper::fLabel, 11.5f);
    const char* t = "Created by T7";
    const ImVec2 s = ImGui::CalcTextSize(t);
    ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + full - s.x - 2 * k, p.y), paper::Col(paper::kInk, 0.55f), t);
    ImGui::Dummy(ImVec2(full, s.y));
}
// minimised: one slip with your place, your money and the key that opens the big one
std::string g_key;                                       // the "open key" as it is set now, "" when it is off
float g_small_w = 150;                                   // what the slip needs, at scale 1
void small() {
    const std::vector<Row> v = ranked(g_view.now);
    int mine = -1;
    for (int i = 0; i < (int)v.size(); i++) if (v[i].id == g_view.me) mine = i;
    const float k = paper::S(), h = 26 * k;
    const ImVec2 a = ImGui::GetWindowPos(), s = ImGui::GetWindowSize();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const bool over = ImGui::IsWindowHovered();
    const Row* who = nullptr;                             // the latest delivery, for a few seconds
    for (auto& r : v) if (glow(r.id) > 0 && (!who || g_gains[r.id].at > g_gains[who->id].at)) who = &r;
    float x = a.x + 8 * k;
    if (mine >= 0) {
        if (const float g = glow(v[mine].id); g > 0) dl->AddRectFilled(a, ImVec2(a.x + s.x, a.y + h), paper::Col(kGold, 0.45f * g));
        medal(dl, ImVec2(x + 8.5f * k, a.y + h * 0.5f), 8.5f * k, v[mine].money > 0.5 ? mine + 1 : 0);
        x += 23 * k;
    }
    {
        paper::Font f(paper::fMonoBold, 15);
        const std::string m = money_text(mine < 0 ? 0 : glide("s" + v[mine].id, v[mine].money, v[mine].money, 4));
        const ImVec2 t = ImGui::CalcTextSize(m.c_str());
        dl->AddText(ImVec2(x, a.y + (h - t.y) * 0.5f + 1 * k), paper::kRed, m.c_str());
        x += t.x + 9 * k;
    }
    {   // the inked end: the key, and an arrow for the mouse
        paper::Font f(paper::fBlack, 12);
        const ImVec2 t = ImGui::CalcTextSize(g_key.c_str());
        const float w = (g_key.empty() ? 0 : t.x + 7 * k) + 21 * k, b = a.x + s.x - w, y = a.y + h * 0.5f;
        dl->AddRectFilled(ImVec2(b, a.y), ImVec2(a.x + s.x, a.y + h), over ? paper::kRed : paper::kInk);
        dl->AddText(ImVec2(b + 8 * k, y - t.y * 0.5f), paper::kPaper, g_key.c_str());
        const float r = a.x + s.x - 11 * k;
        dl->AddTriangleFilled(ImVec2(r - 3 * k, y - 4.5f * k), ImVec2(r + 3.5f * k, y), ImVec2(r - 3 * k, y + 4.5f * k), paper::kPaper);
        g_small_w = std::ceil((x - a.x + w) / k);
    }
    ImGui::Dummy(ImVec2(1, h - 16 * k));                   // the window adds 8 above and below
    const float up = (float)glide("gain", who != nullptr, 0, 12);
    float strips = up > 0.01f ? 20 * k * up : 0;           // what hangs under the slip
    if (up > 0.01f) {
        static std::string said;
        if (who) said = "+" + money_text(g_gains[who->id].money) + "  " + (who->id == g_view.me ? "You" : who->name) + (g_gains[who->id].ore.empty() ? "" : ", " + g_gains[who->id].ore);
        const float drop = 20 * k * up, y = a.y + h;
        dl->PushClipRect(ImVec2(a.x, y), ImVec2(a.x + s.x, y + drop));
        dl->AddRectFilled(ImVec2(a.x, y), ImVec2(a.x + s.x, y + drop), kGold);
        { paper::Font f(paper::fBlack, 12.5f); dl->AddText(ImVec2(a.x + 8 * k, y + 3 * k), IM_COL32(255, 250, 235, 255), cut(said, s.x - 16 * k).c_str()); }
        dl->PopClipRect();
    }
    if (const Contest& c = g_view.contest; c.id && c.left > 0) {      // a running contest: your place and the clock
        const auto stand = standings(c);
        int at = 0;
        for (int i = 0; i < (int)stand.size(); i++) if (stand[i].id == g_view.me) at = i + 1;
        const ImVec2 p(a.x, a.y + h + strips);
        strips += 20 * k;
        dl->AddRectFilled(p, ImVec2(a.x + s.x, p.y + 20 * k), paper::kInk);
        const std::string left = clock_text(c.left), t = at ? "#" + std::to_string(at) + " " + goal_name(c) : goal_name(c);
        float w;
        { paper::Font f(paper::fMonoBold, 13); w = ImGui::CalcTextSize(left.c_str()).x; dl->AddText(ImVec2(a.x + s.x - w - 6 * k, p.y + 3.5f * k), c.left < 60 ? kGold : paper::kPaper, left.c_str()); }
        { paper::Font f(paper::fBlack, 12); dl->AddText(ImVec2(a.x + 8 * k, p.y + 3 * k), paper::kPaper, cut(t, s.x - w - 20 * k).c_str()); }
    }
    strips += job_strips(ImVec2(a.x, a.y + h + strips), s.x);
    if (strips > 0) ImGui::Dummy(ImVec2(1, std::max(1.0f, strips - ImGui::GetStyle().ItemSpacing.y)));
    CURSORINFO mouse = {sizeof mouse};                   // while the game has the mouse, a click digs and does not mean this
    if (over && ImGui::IsMouseClicked(0) && GetCursorInfo(&mouse) && (mouse.flags & CURSOR_SHOWING)) { g_open = true; turn(); }
}

void draw() {
    // the sheet that is out slides away to the left, then the other one slides in
    static bool big;
    static float in = 0;
    const float dt = std::min(0.05f, ImGui::GetIO().DeltaTime);
    if (!g_moving) { big = g_open; in = 1; }
    else if (big != g_open) { in -= dt * 9; if (in <= 0) { in = 0; big = g_open; g_turned = ImGui::GetTime(); } }
    else in = std::min(1.0f, in + dt * 5);
    const float k = paper::S(), w = std::floor((big ? 400 : g_small_w) * k), slide = 1 - (1 - in) * (1 - in) * (1 - in);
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
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12 * k, 8 * k));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 9 * k);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, paper::Col(paper::kInk, 0.10f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, paper::Col(paper::kInk, 0.55f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, paper::kInk);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, paper::kRed);
    const bool on = ImGui::Begin(big ? "##mm_open" : "##mm_small", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | (big ? 0 : ImGuiWindowFlags_NoScrollbar) | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize |
                                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking);
    if (on) {
        const ImVec2 a = ImGui::GetWindowPos(), s = ImGui::GetWindowSize();
        last_h = s.y;
        if (big) { paper::Sheet(); opened(); made_by(); } else { ImDrawList* dl = ImGui::GetWindowDrawList(); dl->PushClipRectFullScreen(); paper::Paper(dl, a, ImVec2(a.x + s.x, a.y + s.y)); dl->PopClipRect(); small(); }
    }
    ImGui::End();
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(3);
}
bool guarded_draw(bool panel) {
    __try { if (panel) draw(); draw_pop(); draw_slip(); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
}  // namespace

void badge_pop(const std::vector<Earned>& made, bool first) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    if (first || made.size() > 3) g_pops.push_back({-1, (int)made.size(), first});
    else for (auto& e : made) g_pops.push_back({e.kind, e.step, false});
}
void job_pop(const Task& t, double mine) { std::lock_guard<std::recursive_mutex> l(g_lock); if (g_slips.size() < 4) g_slips.push_back({t, mine}); }
static ULONGLONG g_frame_at;
static bool g_freed;
void panel_rest() {
    if (!g_freed || GetTickCount64() - g_frame_at < 1500) return;
    g_open = g_freed = false;
    ml->FreeMouse(MOD, 0);
}
void panel_frame(uintptr_t site) {
    MLImGui g = {};
    const bool ui = ml->ImGui(&g) && g.context;
    if (ui) ImGui::SetCurrentContext((ImGuiContext*)g.context);          // the game's: also while nothing of ours was drawn yet
    const bool typing = ui && ImGui::GetIO().WantTextInput;
    const bool shown = yes("panel"), key = ml->KeyPressed(MOD, "open key") != 0 && !typing;
    const ULONGLONG ms = g_frame_at = GetTickCount64();
    if (key || (ms - g_view_at >= 250 && (shown || g_open))) {
        g_view_at = ms;
        const Board was = g_view.now;
        fill_view(g_view);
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
            if (had.id != now_.id && glow(now_.id) > 0.9f) ml->Toast((now_.id == g_view.me ? "You take first place!" : clip(now_.name, 40) + " takes first place").c_str());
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
    { std::lock_guard<std::recursive_mutex> l(g_lock); pops = !g_pops.empty() || !g_slips.empty(); if (pops) g_moving = yes("animations"); }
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
