// Part of panel.cpp, inside its namespace: badges with their emblems, what the hours went into, and the
// slip that comes down when this player has earned a badge. Everything is drawn: there are no pictures in the mod.

constexpr float kPi = 3.14159265f;

// ---- small pictures, in a square of 2 x s around c
struct Pen {
    ImDrawList* dl; ImVec2 c; float s; ImU32 ink, back;
    ImVec2 at(float x, float y) const { return ImVec2(c.x + x * s, c.y + y * s); }
    void box(float x0, float y0, float x1, float y1, float round = 0) const { dl->AddRectFilled(at(x0, y0), at(x1, y1), ink, round * s); }
    void hole(float x0, float y0, float x1, float y1) const { dl->AddRectFilled(at(x0, y0), at(x1, y1), back); }
    void disc(float x, float y, float r) const { dl->AddCircleFilled(at(x, y), r * s, ink, 24); }
    void gap(float x, float y, float r) const { dl->AddCircleFilled(at(x, y), r * s, back, 20); }
    void ring(float x, float y, float r, float w) const { dl->AddCircle(at(x, y), r * s, ink, 24, w * s); }
    void bar(float x0, float y0, float x1, float y1, float w) const { dl->AddLine(at(x0, y0), at(x1, y1), ink, w * s); }
    void tri(float x0, float y0, float x1, float y1, float x2, float y2) const { dl->AddTriangleFilled(at(x0, y0), at(x1, y1), at(x2, y2), ink); }
    void quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3) const { dl->AddQuadFilled(at(x0, y0), at(x1, y1), at(x2, y2), at(x3, y3), ink); }
    void truck(bool full) const {
        quad(-1, -0.35f, 0.3f, -0.35f, 0.15f, 0.35f, -0.8f, 0.35f);
        if (!full) dl->AddQuadFilled(at(-0.76f, -0.35f), at(0.08f, -0.35f), at(0.0f, 0.17f), at(-0.64f, 0.17f), back);
        else tri(-0.8f, -0.35f, -0.35f, -0.8f, 0.15f, -0.35f);
        box(0.35f, -0.25f, 0.95f, 0.35f); hole(0.55f, -0.12f, 0.82f, 0.08f);
        disc(-0.5f, 0.5f, 0.27f); disc(0.6f, 0.5f, 0.27f);
    }
    void gear() const {
        for (int i = 0; i < 8; i++) { const float a = i * kPi / 4; dl->AddCircleFilled(at(std::cos(a) * 0.72f, std::sin(a) * 0.72f), 0.2f * s, ink, 8); }
        disc(0, 0, 0.7f); gap(0, 0, 0.28f);
    }
};
void picture(Pen p, Group g) {
    switch (g) {
    case Group::Deliver: p.truck(true); break;
    case Group::Money:
        for (int i = 0; i < 4; i++) p.box(-0.85f, 0.55f - i * 0.32f, 0.05f, 0.8f - i * 0.32f, 0.1f);
        for (int i = 0; i < 2; i++) p.box(0.15f, 0.55f - i * 0.32f, 0.9f, 0.8f - i * 0.32f, 0.1f);
        break;
    case Group::Ores:                                    // a cut stone
        p.quad(-0.5f, -0.65f, 0.5f, -0.65f, 0.95f, -0.15f, -0.95f, -0.15f); p.tri(-0.95f, -0.05f, 0.95f, -0.05f, 0, 0.9f);
        p.dl->AddLine(p.at(-0.3f, -0.1f), p.at(0, 0.8f), p.back, 0.1f * p.s); p.dl->AddLine(p.at(0.3f, -0.1f), p.at(0, 0.8f), p.back, 0.1f * p.s);
        break;
    case Group::Machines: p.gear(); break;
    case Group::Work:                                    // a digger's arm and bucket
        p.bar(-0.85f, 0.6f, -0.2f, -0.65f, 0.27f); p.bar(-0.25f, -0.62f, 0.55f, -0.1f, 0.22f);
        p.quad(0.2f, -0.1f, 0.85f, -0.15f, 0.8f, 0.5f, 0.1f, 0.35f); p.tri(0.1f, 0.35f, 0.38f, 0.42f, 0.12f, 0.7f); p.tri(0.45f, 0.42f, 0.8f, 0.48f, 0.55f, 0.8f);
        p.disc(-0.85f, 0.65f, 0.2f);
        break;
    case Group::Together:
        for (float x : {-0.42f, 0.42f}) { p.disc(x, -0.38f, 0.33f); p.dl->PathArcTo(p.at(x, 0.7f), 0.5f * p.s, kPi, 2 * kPi, 16); p.dl->PathFillConvex(p.ink); }
        break;
    case Group::Contests:                                // a cup
        p.box(-0.5f, -0.8f, 0.5f, -0.35f); p.dl->PathArcTo(p.at(0, -0.37f), 0.5f * p.s, 0, kPi, 16); p.dl->PathFillConvex(p.ink);
        p.ring(-0.55f, -0.45f, 0.26f, 0.13f); p.ring(0.55f, -0.45f, 0.26f, 0.13f); p.box(-0.1f, 0.1f, 0.1f, 0.5f); p.box(-0.45f, 0.5f, 0.45f, 0.78f);
        break;
    case Group::Clean:                                   // a shield with a tick
        p.box(-0.7f, -0.8f, 0.7f, 0.05f); p.tri(-0.7f, 0.04f, 0.7f, 0.04f, 0, 0.9f);
        p.dl->AddLine(p.at(-0.38f, -0.2f), p.at(-0.08f, 0.13f), p.back, 0.2f * p.s); p.dl->AddLine(p.at(-0.13f, 0.12f), p.at(0.4f, -0.45f), p.back, 0.2f * p.s);
        break;
    case Group::Upgrades:
        for (float y : {-0.8f, -0.25f, 0.3f}) { p.quad(-0.7f, y + 0.5f, 0, y, 0, y + 0.3f, -0.7f, y + 0.8f - 0.3f + 0.25f); p.quad(0.7f, y + 0.5f, 0, y, 0, y + 0.3f, 0.7f, y + 0.75f); }
        break;
    case Group::Explore:                                 // a pin on a map
        p.disc(0, -0.3f, 0.52f); p.tri(-0.47f, -0.08f, 0.47f, -0.08f, 0, 0.65f); p.gap(0, -0.3f, 0.2f);
        p.bar(-0.8f, 0.85f, 0.8f, 0.85f, 0.14f);
        break;
    case Group::Jobs:                                    // a signed sheet
        p.box(-0.62f, -0.85f, 0.62f, 0.85f, 0.08f); p.hole(-0.4f, -0.6f, 0.4f, -0.46f); p.hole(-0.4f, -0.3f, 0.4f, -0.16f); p.hole(-0.4f, 0, 0.1f, 0.14f);
        p.dl->AddLine(p.at(-0.05f, 0.45f), p.at(0.13f, 0.63f), p.back, 0.16f * p.s); p.dl->AddLine(p.at(0.09f, 0.63f), p.at(0.45f, 0.22f), p.back, 0.16f * p.s);
        break;
    }
}
void picture(Pen p, int job) {
    switch (job < kJobs ? (Job)job : Job::None) {
    case Job::Dig: picture(p, Group::Work); break;
    case Job::Load: p.quad(-0.9f, 0.05f, 0.9f, 0.05f, 0.65f, 0.8f, -0.65f, 0.8f); p.box(-0.14f, -0.85f, 0.14f, -0.35f); p.tri(-0.4f, -0.42f, 0.4f, -0.42f, 0, -0.02f); break;
    case Job::Push: p.quad(-0.1f, -0.7f, 0.2f, -0.7f, 0.35f, 0.75f, -0.1f, 0.75f); p.bar(-0.9f, 0.2f, -0.05f, 0.2f, 0.24f); p.disc(0.65f, 0.5f, 0.28f); p.disc(0.55f, 0.05f, 0.2f); break;
    case Job::Grade: p.bar(-0.75f, 0.1f, 0.75f, -0.5f, 0.3f); p.bar(-0.9f, 0.65f, 0.9f, 0.65f, 0.16f); break;
    case Job::Roll: p.disc(0, -0.1f, 0.6f); p.gap(0, -0.1f, 0.22f); p.bar(-0.9f, 0.7f, 0.9f, 0.7f, 0.18f); break;
    case Job::RollStill: p.ring(0, -0.1f, 0.52f, 0.16f); p.bar(-0.9f, 0.7f, 0.9f, 0.7f, 0.18f); break;
    case Job::Haul: p.truck(true); break;
    case Job::Empty: p.truck(false); break;
    case Job::Tow: p.box(-0.95f, -0.3f, -0.2f, 0.35f); p.box(0.4f, -0.1f, 0.95f, 0.35f); p.bar(-0.2f, 0.15f, 0.4f, 0.15f, 0.12f); p.disc(-0.6f, 0.5f, 0.22f); p.disc(0.68f, 0.5f, 0.22f); break;
    case Job::Plant: p.gear(); break;
    case Job::Travel: p.bar(-0.85f, 0, 0.3f, 0, 0.3f); p.tri(0.2f, -0.6f, 0.2f, 0.6f, 0.95f, 0); break;
    case Job::Other: p.bar(0, 0.5f, 0.35f, -0.45f, 0.18f); p.disc(0.38f, -0.5f, 0.27f); p.box(-0.6f, 0.45f, 0.6f, 0.78f, 0.1f); break;
    case Job::Idle: p.box(-0.55f, -0.65f, -0.15f, 0.65f); p.box(0.15f, -0.65f, 0.55f, 0.65f); break;
    case Job::Foot: p.disc(0, -0.62f, 0.25f); p.bar(0, -0.35f, 0, 0.2f, 0.28f); p.bar(0, 0.15f, -0.4f, 0.85f, 0.2f); p.bar(0, 0.15f, 0.4f, 0.85f, 0.2f); p.bar(-0.45f, 0.05f, 0.45f, -0.2f, 0.16f); break;
    default: p.ring(0, 0, 0.65f, 0.17f); p.bar(0, 0, 0, -0.42f, 0.15f); p.bar(0, 0, 0.32f, 0.12f, 0.15f); break;       // a clock: from before
    }
}

// ---- badges
ImU32 metal(int step, bool single) { return single || step >= 3 ? dark::kGold : step == 2 ? dark::kSilver : bronze(); }
// a notched seal with its group's picture. have false: a pencilled ring that fills up with how far it is
void emblem(ImDrawList* dl, ImVec2 c, float r, const Badge& b, float pop, bool over) {
    const AwardKind& kind = award_kinds()[b.kind];
    const float k = dark::S(), size = r * (0.6f + 0.4f * pop) * (over ? 1.08f : 1);
    if (!b.step) {
        dl->AddCircleFilled(c, size * 0.9f, dark::Col(dark::kInk, 0.05f * pop), 40);
        dl->AddCircle(c, size * 0.9f, dark::Col(dark::kInk, 0.28f * pop), 40, 1.4f * k);
        if (b.part > 0.005) { dl->PathArcTo(c, size * 0.9f, -kPi / 2, -kPi / 2 + 2 * kPi * (float)b.part, 40); dl->PathStroke(dark::Col(dark::kOrange, 0.8f * pop), 0, 2.6f * k); }
        picture(Pen{dl, c, size * 0.46f, dark::Col(dark::kLine, pop), dark::kPanel}, kind.group);
        return;
    }
    const ImU32 m = metal(b.step, kind.steps() == 1), inner = dark::Mix(m, dark::kPanel, 0.16f), sign = dark::kPaper;
    dl->AddCircleFilled(ImVec2(c.x + 1.2f * k, c.y + 2 * k), size * 0.98f, IM_COL32(0, 0, 0, (int)(38 * pop)), 40);
    for (int n = 0; n < 20; n++) { const float g = n * kPi / 10; dl->AddCircleFilled(ImVec2(c.x + std::cos(g) * size * 0.9f, c.y + std::sin(g) * size * 0.9f), size * 0.145f, dark::Col(m, pop), 8); }
    dl->AddCircleFilled(c, size * 0.92f, dark::Col(m, pop), 40);
    dl->AddCircleFilled(c, size * 0.74f, dark::Col(inner, pop), 40);
    dl->AddCircle(c, size * 0.74f, IM_COL32(255, 250, 235, (int)(150 * pop)), 40, 1.1f * k);
    const bool marks = kind.steps() > 1;                 // one, two or three dots for the step, for who does not tell the metals apart
    picture(Pen{dl, ImVec2(c.x, c.y - (marks ? size * 0.08f : 0)), size * 0.42f, dark::Col(sign, pop), dark::Col(inner, pop)}, kind.group);
    for (int i = 0; marks && i < b.step; i++) dl->AddCircleFilled(ImVec2(c.x + (i - (b.step - 1) * 0.5f) * size * 0.2f, c.y + size * 0.55f), size * 0.07f, dark::Col(sign, pop), 10);
}
std::string since(const Badge& b) { return b.when ? form(Tr("earned %s"), day(b.when).c_str()) : std::string(Tr("earned before Money Matters 1.3")); }
std::string title_of_badge(const Badge& b) { const AwardKind& k = award_kinds()[b.kind]; const std::string s = TrOf(step_name(k, b.step)); return std::string(TrOf(k.name)) + (b.step && !s.empty() ? ", " + s : ""); }
std::string about(const Badge& b, bool own) {
    const AwardKind& k = award_kinds()[b.kind];
    std::string t = title_of_badge(b);
    if (b.step) t += "\n" + award_text(k, b.step) + colon() + since(b);
    if (b.next > 0 && (own || !b.step)) t += "\n" + (b.step ? form(Tr("Next: %s"), award_text(k, b.step + 1).c_str()) : award_text(k, b.step + 1)) + (own ? ". " + award_progress(k, b.figure, b.step + 1) : "");
    return t;
}
float popped(int i) { return g_moving ? std::min(1.0f, std::max(0.0f, (float)(ImGui::GetTime() - g_turned - 0.15 - 0.04 * i) / 0.15f)) : 1; }
bool hovering(ImVec2 a, ImVec2 b) { return ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(a, b); }
int earned(const std::vector<Badge>& v) { return (int)std::count_if(v.begin(), v.end(), [](const Badge& b) { return b.step > 0; }); }
// a goal: emblem, what to do, a bar and the figures
bool goal_line(const Badge& b, bool fresh, const char* over_text, int id) {        // fresh: it was just earned
    const float k = dark::S(), full = ImGui::GetContentRegionAvail().x, x0 = 47 * k, room = full - x0 - 3 * k;
    const AwardKind& kind = award_kinds()[b.kind];
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const char* const name = TrOf(kind.name);
    const std::string how = award_text(kind, fresh ? b.step : b.step + 1);
    const float ns = fits(dark::fBold, 15.5f, 11, room, name), nw = wide(dark::fBold, ns, name), hw = wide(dark::fLabel, 12.5f, how);
    const bool below = nw + 8 * k + hw > room;           // what to do does not fit beside the name: it gets a line of its own
    const float more = below ? 14 * k : 0, h = std::floor(44 * k + more);
    ImGui::PushID(id);
    const bool hit = ImGui::InvisibleButton("##goal", ImVec2(full, h));
    ImGui::PopID();
    const bool over = ImGui::IsItemHovered();
    if (over) { dl->AddRectFilled(p, ImVec2(p.x + full, p.y + h), dark::Col(dark::kInk, 0.08f)); Tip(about(b, true).c_str()); }
    Badge ghost = b;
    if (!fresh) ghost.step = 0;
    emblem(dl, ImVec2(p.x + 21 * k, p.y + 22 * k + more * 0.5f), 18 * k, ghost, popped(0), over);
    const float x = p.x + x0, right = p.x + full - 3 * k;
    const char* const step = TrOf(step_name(kind, fresh ? b.step : b.step + 1));
    { dark::Font f(dark::fBold, 11); std::string t = over_text; if (*step) t += ", " + capitals(step); dl->AddText(ImVec2(x, p.y + 1 * k), fresh ? dark::kGold : dark::kMuted, t.c_str()); }
    { dark::Font f(dark::fBold, ns); dl->AddText(ImVec2(x, p.y + 13 * k), dark::kInk, name); }
    { dark::Font f(dark::fLabel, fits(dark::fLabel, 12.5f, 9, below ? room : room - nw - 8 * k, how.c_str())); dl->AddText(below ? ImVec2(x, p.y + 30 * k) : ImVec2(x + nw + 8 * k, p.y + 15.5f * k), dark::kMuted, how.c_str()); }
    if (fresh) { dark::Font f(dark::fLabel, 12.5f); dl->AddText(ImVec2(x, p.y + 29 * k + more), dark::kMuted, since(b).c_str()); return hit; }
    float tw;
    { dark::Font f(dark::fMonoBold, 12.5f); const std::string t = award_progress(kind, b.figure, b.step + 1); tw = ImGui::CalcTextSize(t.c_str()).x; dl->AddText(ImVec2(right - tw, p.y + 29 * k + more), dark::kInk, t.c_str()); }
    const float w = right - tw - 9 * k - x, y = p.y + 33 * k + more;
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + 6 * k), dark::Col(dark::kInk, 0.12f));
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + std::max(2 * k, w * (float)glide("goal" + std::to_string(b.kind), b.part, 0, 5)), y + 6 * k), dark::kOrange);
    return hit;
}
void to_badges(int kind) { g_who = g_view.me; g_card = 1; turn(); g_badge = kind; }
// on the first page: what was earned in the last day, else what is nearest
void badge_strip() {
    const auto it = g_view.profiles.find(g_view.me);
    if (it == g_view.profiles.end() || !it->second.deeds.told) return;
    const auto all = badges_of(it->second, true);
    const Badge* b = nullptr;
    for (auto& e : all) if (e.step && e.when && e.when > time(nullptr) - 86400 && (!b || e.when > b->when || (e.when == b->when && e.step > b->step))) b = &e;
    const auto next = next_goals(all);
    if (!b && next.empty()) return;
    const Badge& e = b ? *b : next[0];
    if (goal_line(e, b != nullptr, b ? Tr("NEWEST BADGE") : Tr("NEXT BADGE"), 70)) to_badges(e.kind);
}
// on the card's first side: how many, the five best, and the two nearest
void badge_row(const Profile& p, bool own) {
    const auto all = badges_of(p, own);
    const auto best = best_first(all);
    const float k = dark::S(), full = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 a = ImGui::GetCursorScreenPos();
    { dark::Font f(dark::fBlack, 16); dl->AddText(ImVec2(a.x, a.y + 2 * k), dark::kOrange, Tr("BADGES")); }
    { dark::Font f(dark::fMonoBold, 15); const std::string t = form(Tr("%d of %d"), earned(all), (int)all.size()); dl->AddText(ImVec2(a.x + full - ImGui::CalcTextSize(t.c_str()).x, a.y + 3 * k), dark::kInk, t.c_str()); }
    dark::Leader(dl, a.x + 72 * k, a.x + full - 80 * k, a.y + 14 * k, 0.32f);
    ImGui::Dummy(ImVec2(full, 21 * k));
    if (!best.empty()) {
        const int n = 5;
        const float each = full / n, r = 27 * k, h = 2 * r + 32 * k;
        a = ImGui::GetCursorScreenPos();
        const bool hit = ImGui::InvisibleButton("##badges", ImVec2(full, h));
        for (int i = 0; i < n && i < (int)best.size(); i++) {
            const float x = a.x + each * i;
            const bool over = hovering(ImVec2(x, a.y), ImVec2(x + each, a.y + h));
            emblem(dl, ImVec2(x + each * 0.5f, a.y + r + 1 * k), r, best[i], popped(i), over);
            {   // its name, on two lines when it is long
                dark::Font f(dark::fLabel, 12);
                std::string t = TrOf(award_kinds()[best[i].kind].name), u;
                if (wide(t) > each - 4 * k) {            // where both lines are the shortest
                    size_t at = std::string::npos; float least = 1e9f;
                    for (size_t s = t.find(' '); s != std::string::npos; s = t.find(' ', s + 1)) if (const float w = std::max(wide(t.substr(0, s)), wide(t.substr(s + 1))); w <= least) { least = w; at = s; }
                    if (at != std::string::npos) { u = t.substr(at + 1); t.resize(at); }
                }
                float y = a.y + 2 * r + 4 * k;
                for (const std::string& l : {t, u}) { const std::string c = cut(l, each - 2 * k); dl->AddText(ImVec2(x + (each - ImGui::CalcTextSize(c.c_str()).x) * 0.5f, y), dark::kInk, c.c_str()); y += 12 * k; }
            }
            if (over) { Tip(about(best[i], own).c_str()); if (hit) { g_card = 1; turn(); g_badge = best[i].kind; } }
        }
    } else dark::Note(own ? Tr("None yet. The first one is a delivered load away.") : Tr("None that their card shows."));
    if (!own) return;
    const auto next = next_goals(all);
    for (int i = 0; i < 2 && i < (int)next.size(); i++) if (goal_line(next[i], false, Tr("NEXT"), 80 + i)) { g_card = 1; turn(); g_badge = next[i].kind; }
}
// the side with all of them: the one looked at on top, then by group
void badge_page(const Profile& p, bool own) {
    const auto all = badges_of(p, own);
    const auto best = best_first(all);
    const auto next = next_goals(all);
    const float k = dark::S(), full = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (g_badge < 0 || g_badge >= (int)award_kinds().size()) g_badge = !best.empty() ? best[0].kind : !next.empty() ? next[0].kind : 0;
    const auto at = std::find_if(all.begin(), all.end(), [](const Badge& e) { return e.kind == g_badge; });       // those from before 2.0 are only there for who has them
    const Badge& b = at == all.end() ? all[0] : *at;
    const AwardKind& kind = award_kinds()[b.kind];
    ImVec2 a = ImGui::GetCursorScreenPos();
    const float x = a.x + 88 * k;
    // a line for each step, on two where the words are long: the card is as high as they need
    struct Step { bool have; std::string what, said; float saidw, room, high; } steps_[3];
    const int shown = kind.past ? b.step : kind.steps();
    float h = 30 * k;
    for (int s = 1; s <= shown && s <= 3; s++) {
        Step& e = steps_[s - 1];
        e.have = b.step >= s; e.what = award_text(kind, s);
        const auto it = p.awards.find(kind.id);
        const long long when = e.have && it != p.awards.end() ? it->second.when[s - 1] : 0;
        e.said = e.have ? (when ? day(when) : Tr("done")) : own && s == b.step + 1 ? award_progress(kind, b.figure, s) : "";
        dark::Font f(e.have ? dark::fBold : dark::fLabel, 13);
        e.saidw = e.said.empty() ? 0 : wide(e.said) + 8 * k; e.room = full - 94 * k - 14 * k - e.saidw;
        h += e.high = std::max(15 * k, std::ceil(ImGui::CalcTextSize(e.what.c_str(), nullptr, false, e.room).y));
    }
    h = std::max(96 * k, std::ceil(h + (own && b.next > 0 ? 21 : 7) * k));
    dark::Card(dl, a, ImVec2(a.x + full, a.y + h));
    emblem(dl, ImVec2(a.x + 44 * k, a.y + h * 0.5f), 36 * k, b, 1, false);
    { dark::Font f(dark::fBlack, fits(dark::fBlack, 20, 14, full - 94 * k, TrOf(kind.name))); dl->AddText(ImVec2(x, a.y + 6 * k), dark::kInk, cut(TrOf(kind.name), full - 94 * k).c_str()); }
    float y = a.y + 30 * k;
    for (int s = 1; s <= shown && s <= 3; y += steps_[s - 1].high, s++) {
        const auto& [have, what, d, dw, room, high] = steps_[s - 1];
        dark::Font f(have ? dark::fBold : dark::fLabel, 13);
        dl->AddCircleFilled(ImVec2(x + 5 * k, y + 8 * k), 4.2f * k, have ? metal(s, kind.steps() == 1) : dark::Col(dark::kInk, 0.18f), 16);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(x + 14 * k, y), have ? dark::kInk : dark::kMuted, what.c_str(), nullptr, room);
        dl->AddText(ImVec2(a.x + full - dw, y), have ? dark::kInk : dark::kOrange, d.c_str());
    }
    if (own && b.next > 0) {
        dl->AddRectFilled(ImVec2(x, a.y + h - 14 * k), ImVec2(a.x + full - 8 * k, a.y + h - 8 * k), dark::Col(dark::kInk, 0.12f));
        dl->AddRectFilled(ImVec2(x, a.y + h - 14 * k), ImVec2(x + std::max(2 * k, (full - 96 * k) * (float)glide("b" + std::to_string(b.kind), b.part, 0, 6)), a.y + h - 8 * k), dark::kOrange);
    }
    ImGui::Dummy(ImVec2(full, h + 1 * k));
    int steps = 0, most = 0;
    for (auto& e : all) { steps += e.step; most += award_kinds()[e.kind].past ? e.step : award_kinds()[e.kind].steps(); }
    line(1998, Tr("Badges earned"), form(Tr("%d of %d, %d of %d steps"), earned(all), (int)all.size(), steps, most), true, false);
    // the groups, two side by side where they fit: seven to a line
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    const float each = full / 7, r = 20 * k, tall = 2 * r + 22 * k;
    static const int lines[][2] = {{0, 1}, {2, 6}, {3, 7}, {4, -1}, {5, -1}, {8, -1}, {9, -1}, {10, -1}};
    int n = 0;
    auto group = [&](int g, float left, float top) {         // one of whose badges none is there has no heading either
        if (std::none_of(all.begin(), all.end(), [&](const Badge& e) { return (int)award_kinds()[e.kind].group == g; })) return 0;
        { dark::Font f(dark::fBold, 11.5f); const std::string t = capitals(TrOf(group_name(g))); dl->AddText(ImVec2(left + 4 * k, top + 2 * k), dark::kMuted, t.c_str()); }
        int i = 0;
        for (auto& e : all) {
            if ((int)award_kinds()[e.kind].group != g) continue;
            const ImVec2 q(left + each * i++, top + 17 * k), c(q.x + each * 0.5f, q.y + r);
            const bool over = hovering(ImVec2(q.x, q.y), ImVec2(q.x + each, q.y + 2 * r));
            if (e.kind == g_badge) dl->AddRectFilled(ImVec2(c.x - r - 3 * k, c.y - r - 1.5f * k), ImVec2(c.x + r + 3 * k, c.y + r + 2 * k), dark::Col(dark::kInk, 0.13f), 3 * k);
            emblem(dl, c, r, e, popped(n++ / 3), over);
            if (over) { Tip(about(e, own).c_str()); if (ImGui::IsMouseClicked(0)) g_badge = e.kind; }
        }
        return i;
    };
    for (auto& l : lines) {
        a = ImGui::GetCursorScreenPos();
        const int had = group(l[0], a.x, a.y);
        const int more = l[1] >= 0 ? group(l[1], a.x + each * std::max(had, 4), a.y) : 0;
        if (had + more) ImGui::Dummy(ImVec2(full, tall));
    }
    ImGui::PopStyleVar();
    if (!own) dark::Note(Tr("Grayed ones are not earned yet, or their card does not say."));
}

// ---- upgrades: a box a level. Bought and at work, bought but not at work in this game, to come
void pips(ImVec2 a, float width, float h, float gap, int level, int used) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float w = (width - gap * (kUpLevels - 1)) / kUpLevels;
    for (int l = 0; l < kUpLevels; l++) {
        const ImVec2 p(a.x + l * (w + gap), a.y);
        if (l < level) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), l < used ? dark::kOrange : dark::Col(dark::kInk, 0.45f));
        else dl->AddRect(p, ImVec2(p.x + w, p.y + h), dark::Col(dark::kInk, 0.4f), 0, 0, std::max(1.0f, 1.0f * dark::S()));
    }
}
void upgrade_card(const Profile& p) {
    int sum = 0;
    for (int l : p.ups) sum += l;
    dark::Sub(p.ups_known ? form(Tr("Upgrades: %d of %d levels"), sum, kUps * kUpLevels).c_str() : Tr("Upgrades"));
    if (!p.ups_known) { dark::Note(Tr("Not known. It needs version 1.3 on their side, and that they share their card.")); return; }
    const bool here = p.id == g_view.me || g_view.online.count(p.id);
    const int most = here ? g_view.ups_highest : kUpLevels;
    const float k = dark::S(), full = ImGui::GetContentRegionAvail().x, wide = (full - 14 * k) / 2, h = std::floor(26 * k);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a = ImGui::GetCursorScreenPos();
    bool rests = false;
    for (int i = 0; i < kUps; i++) {
        const ImVec2 q(a.x + (i % 2) * (wide + 14 * k), a.y + (i / 2) * h);
        const int level = p.ups[i], used = std::min(level, most);
        rests |= used < level;
        const std::string of = form(Tr("%d of %d"), level, kUpLevels); const char* const name = TrOf(up_kind((Up)i).name);
        { dark::Font f(dark::fLabel, fits(dark::fLabel, 13.5f, 10, wide - ::mm::wide(dark::fMonoBold, 12.5f, of) - 6 * k, name)); dl->AddText(q, level ? dark::kInk : dark::kMuted, name); }
        { dark::Font f(dark::fMonoBold, 12.5f); dl->AddText(ImVec2(q.x + wide - ImGui::CalcTextSize(of.c_str()).x, q.y + 1 * k), level ? dark::kInk : dark::kMuted, of.c_str()); }
        pips(ImVec2(q.x, q.y + 16 * k), wide, 6 * k, 2 * k, level, used);
        if (hovering(q, ImVec2(q.x + wide, q.y + h))) {
            std::string t = std::string(name) + colon() + of + (level ? ", " + up_effect((Up)i, level) : "");
            if (used < level) t += ". " + (used ? form(Tr("In this game: %s"), up_effect((Up)i, used).c_str()) : std::string(Tr("Not at work in this game")));
            Tip(t.c_str());
        }
    }
    ImGui::Dummy(ImVec2(full, h * (kUps / 2)));
    if (!here) dark::Note(form(Tr("As last seen on %s."), day(p.seen).c_str()).c_str());
    else if (!most) dark::Note(sum ? Tr("Upgrades are off in this game: the levels are kept, but do nothing here.") : Tr("Upgrades are off in this game."));
    else if (rests) dark::Note(form(Tr("The host allows up to level %d: the gray levels rest in this game."), most).c_str());
}

// ---- hours
ImU32 job_ink(int j) {
    using namespace dark;                                // read each time: these can change while the game runs
    switch (j) {
    case 0: return kRed;                                 // dig
    case 1: return Mix(kGold, kRed, 0.45f);              // load
    case 2: return Mix(kTan, kPanel, 0.2f);              // push
    case 3: return kWarn;                                // grade
    case 4: return kGood;                                // compact
    case 5: return Mix(kGood, kInk, 0.6f);               // roll without vibration
    case 6: return kBlue;                                // haul
    case 7: return Mix(kBlue, kInk, 0.6f);               // drive empty
    case 8: return kViolet;                              // tow
    case 9: return kSilver;                              // a plant
    case 10: return kTeal;                               // travel
    case 11: return Mix(kTan, kInk, 0.5f);               // other work
    case 12: return kOff;                                // engine on, standing
    case 13: return Mix(kGood, kWarn, 0.5f);             // on foot
    default: return kHover;                              // from before it was measured
    }
}
std::map<int, double> types_of(const Profile& p) {       // a card from before 1.3 has only its machines
    if (!p.types.empty()) return p.types;
    std::map<int, double> v;
    for (auto& m : p.machines) v[m.type < 0 ? class_of(m.name, machine_name(m)) : m.type] += m.hours;
    return v;
}
std::string trade_word(const Profile& p) {
    if (const std::string t = trade_of(p); !t.empty()) return TrOf(t.c_str());
    static const char* const word[kClasses] = {TrMark("Digger"), TrMark("Loader"), TrMark("Dozer hand"), TrMark("Hauler"), TrMark("Grader hand"), TrMark("Roller hand"), TrMark("Road builder"), TrMark("Plant operator"), TrMark("Miner"), TrMark("Crane driver"), TrMark("Trucker"), TrMark("Driver"), TrMark("Forester"), ""};
    const auto v = types_of(p);
    const auto m = std::max_element(v.begin(), v.end(), [](auto& a, auto& b) { return a.second < b.second; });
    return m == v.end() || m->second <= 0 || m->first >= kClasses ? "" : TrOf(word[std::max(0, m->first)]);
}
std::string span(double s) { return s <= 0 ? "-" : s < 3540 ? form(Tr("%d min"), (int)std::ceil(s / 60)) : fmt(s < 360000 ? Tr("%.1f h") : Tr("%.0f h"), s / 3600); }
std::string job_detail(const Profile& p, const Part& e) {
    std::string t = std::string(TrOf(job_kind(e.job).name)) + colon() + TrOf(job_kind(e.job).what);
    if (e.job >= kJobs) return t;
    const Done& d = p.work.all[e.job];
    std::string sums;
    if (d.t >= 1) sums += form(e.job == (int)Job::Haul ? Tr("%s t loaded") : Tr("%s t moved"), money_text(d.t).c_str() + 1);
    if (d.m >= 100) sums += (sums.empty() ? "" : ", ") + fmt(Tr("%.1f km"), d.m / 1000);
    if (!sums.empty()) t += "\n" + sums;
    std::vector<std::pair<std::string, Done>> v(p.work.by[e.job].begin(), p.work.by[e.job].end());
    largest_first(v, [](auto& e) { return e.second.s; });
    for (size_t i = 0; i < v.size() && i < 5; i++) t += "\n  " + dots(machine_name(p, v[i].first), 40) + colon() + span(v[i].second.s) + (v[i].second.t >= 1 ? ", " + form(Tr("%s t"), money_text(v[i].second.t).c_str() + 1) : "");
    return t;
}
void hours_page(const Profile& p, bool own) {
    const float k = dark::S(), full = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    auto parts = parts_of(p.work, p.hours);
    const double known = p.work.seated();                // the bar and the shares are of what was measured; the rest has a line of its own
    if (known > 0) for (auto& e : parts) e.share = e.job == kJobs ? 0 : e.s / known;
    double here = 0;
    for (int j = 0; j < kSeated; j++) here += p.here[j];
    dark::Sub(Tr("What the hours went into"));
    if (own) dark::Note(g_view.doing == Job::None ? Tr("Right now: nothing that counts.") : form(Tr("Right now: %s."), lower(TrOf(job_kind((int)g_view.doing).name)).c_str()).c_str());
    if (p.work.seated() <= 0) dark::Note(own ? Tr("Measured from version 1.3 on. Your next minutes in a machine show here.") : Tr("Not measured yet: it needs version 1.3 on their side."));
    {
        const ImVec2 b = ImGui::GetCursorScreenPos();
        const float out = (float)glide("work", 1, 0, 4), h = 18 * k;
        double at = 0;
        for (auto& e : parts) {
            if (e.share <= 0) continue;
            const ImVec2 q(b.x + full * (float)at * out, b.y);
            at += e.share;
            const ImVec2 r(b.x + full * (float)at * out, b.y + h);
            dl->AddRectFilled(q, ImVec2(std::max(q.x + 1, r.x - (at < 0.999 ? 1 * k : 0)), r.y), job_ink(e.job));
            if (e.job == kJobs) {                        // hatched: nobody knows
                dl->PushClipRect(q, r, true);
                for (float x = q.x - h; x < r.x; x += 7 * k) dl->AddLine(ImVec2(x, r.y), ImVec2(x + h, q.y), dark::Col(dark::kInk, 0.16f), 1.2f * k);
                dl->PopClipRect();
            }
            if (r.x > q.x && hovering(q, r)) Tip(job_detail(p, e).c_str());
        }
        ImGui::Dummy(ImVec2(full, h + 3 * k));
    }
    const float c1 = full * 0.70f, c2 = full * 0.83f, c3 = full - 2 * k;
    auto right = [&](float x, float y, const std::string& t, ImU32 c) { dl->AddText(ImVec2(x - ImGui::CalcTextSize(t.c_str()).x, y), c, t.c_str()); };
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImVec2 a = ImGui::GetCursorScreenPos();
    { dark::Font f(dark::fBold, 11); right(a.x + c1, a.y, Tr("ALL GAMES"), dark::kMuted); right(a.x + c3, a.y, Tr("THIS GAME"), dark::kMuted); ImGui::Dummy(ImVec2(full, 14 * k)); }
    auto row = [&](const Part& e, double now_, bool share) {
        a = ImGui::GetCursorScreenPos();
        const float h = std::floor(22 * k);
        ImGui::Dummy(ImVec2(full, h));
        if (ImGui::IsItemHovered()) { dl->AddRectFilled(a, ImVec2(a.x + full, a.y + h), dark::Col(dark::kInk, 0.08f)); Tip(job_detail(p, e).c_str()); }
        dl->AddRectFilled(ImVec2(a.x + 1 * k, a.y + 2 * k), ImVec2(a.x + 19 * k, a.y + 20 * k), job_ink(e.job), 3 * k);
        picture(Pen{dl, ImVec2(a.x + 10 * k, a.y + 11 * k), 7 * k, e.job == kJobs ? dark::kInk : dark::kPaper, job_ink(e.job)}, e.job);
        { const char* const name = TrOf(job_kind(e.job).name); const float room = c1 - wide(dark::fMonoBold, 13.5f, span(e.s)) - 32 * k; dark::Font f(dark::fLabel, fits(dark::fLabel, 14.5f, 12, room, name)); dl->AddText(ImVec2(a.x + 26 * k, a.y + 2.5f * k), dark::kInk, cut(name, room).c_str()); }
        dark::Font f(dark::fMonoBold, 13.5f);
        right(a.x + c1, a.y + 4 * k, span(e.s), dark::kInk);
        if (share) right(a.x + c2, a.y + 4 * k, e.share < 0.005 ? "<1%" : fmt("%.0f%%", e.share * 100), dark::kMuted);
        right(a.x + c3, a.y + 4 * k, span(now_), now_ > 0 ? dark::kInk : dark::kMuted);
    };
    for (auto& e : parts) row(e, e.job < kJobs ? p.here[e.job] : 0, e.job < kJobs);
    a = ImGui::GetCursorScreenPos();
    dl->AddRectFilled(ImVec2(a.x, a.y + 1 * k), ImVec2(a.x + full, a.y + 2 * k), dark::Col(dark::kInk, 0.5f));
    { double sum = 0; for (auto& e : parts) sum += e.s;
      dark::Font f(dark::fBold, 14); dl->AddText(ImVec2(a.x + 26 * k, a.y + 4 * k), dark::kInk, Tr("In machines")); dark::Font g(dark::fMonoBold, 13.5f); right(a.x + c1, a.y + 5 * k, span(sum), dark::kInk); right(a.x + c3, a.y + 5 * k, span(here), dark::kInk); }
    ImGui::Dummy(ImVec2(full, 22 * k));
    if (const Done& w = p.work.all[(int)Job::Foot]; w.s > 0) row({(int)Job::Foot, w.s, 0}, p.here[(int)Job::Foot], false);
    ImGui::PopStyleVar();

    if (const Mud &w = p.work.mud, &now_ = p.here_mud; w.s > 0 || w.times || w.rescues) {      // only with Mud Town, and only who was in mud
        dark::Sub(Tr("In the mud"));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        auto line = [&](const char* name, const std::string& all, const std::string& game, const char* tip) {
            a = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(full, 20 * k));
            if (ImGui::IsItemHovered()) { dl->AddRectFilled(a, ImVec2(a.x + full, a.y + 20 * k), dark::Col(dark::kInk, 0.08f)); Tip(tip); }
            { dark::Font f(dark::fLabel, 14.5f); dl->AddText(ImVec2(a.x + 2 * k, a.y + 1.5f * k), dark::kInk, name); }
            dark::Font f(dark::fMonoBold, 13.5f);
            right(a.x + c1, a.y + 3 * k, all, dark::kInk); right(a.x + c3, a.y + 3 * k, game, game == "-" ? dark::kMuted : dark::kInk);
        };
        auto count = [](int n) { return n > 0 ? std::to_string(n) : std::string("-"); };
        line(Tr("Driving in mud"), span(w.s), span(now_.s), Tr("Time on the move in soft ground, with the mod Mud Town.\nIt is part of the hours above."));
        line(Tr("Times stuck"), count(w.times), count(now_.times), Tr("Dug in: the wheels spin and nothing moves."));
        line(Tr("Time stuck"), span(w.stuck), span(now_.stuck), Tr("From getting stuck until the machine rolls again."));
        line(Tr("Players pulled out"), count(w.rescues), count(now_.rescues), Tr("With a chain or your winch. The host's game pays you for it."));
        line(Tr("Earned with that"), w.earned > 0 ? money_text(w.earned) : "-", now_.earned > 0 ? money_text(now_.earned) : "-", Tr("It is in your account, not on the scoreboard."));
        ImGui::PopStyleVar();
    }

    dark::Sub(Tr("Hours by kind of machine"));
    const auto types = types_of(p);
    std::vector<std::pair<int, double>> v(types.begin(), types.end());
    std::erase_if(v, [](auto& e) { return e.second <= 0; });
    largest_first(v, [](auto& e) { return e.second; });
    if (v.size() > 7) { double rest = 0; while (v.size() > 6) { rest += v.back().second; v.pop_back(); } v.push_back({-1, rest}); }
    float hw = 0;
    double most = 0;                                     // everything else together can be more than the first
    { dark::Font f(dark::fMonoBold, 13.5f); for (auto& [t, h] : v) { hw = std::max(hw, wide(fmt(Tr("%.1f h"), h))); most = std::max(most, h); } }
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    for (auto& [t, h] : v) {
        a = ImGui::GetCursorScreenPos();
        ImGui::Dummy(ImVec2(full, 19 * k));
        if (ImGui::IsItemHovered()) {
            std::string s;
            int n = 0;
            for (auto& m : p.machines) if ((m.type < 0 ? class_of(m.name, machine_name(m)) : m.type) == t && ++n <= 6) s += (s.empty() ? "" : "\n") + machine_name(m) + fmt(Tr(": %.1f h"), m.hours);
            if (n > 6) s += "\n" + form(Tr("and %d more"), n - 6);
            if (!s.empty()) Tip(s.c_str());
        }
        { const char* const name = t < 0 ? Tr("Everything else") : TrOf(class_name(t)); dark::Font f(dark::fLabel, fits(dark::fLabel, 13.5f, 10, full * 0.46f - 6 * k, name)); dl->AddText(ImVec2(a.x + 2 * k, a.y + 1 * k), dark::kInk, name); }
        const float x = a.x + full * 0.46f, w = std::min(full * 0.36f, c3 - hw - 8 * k - full * 0.46f);       // up to the widest figure
        dl->AddRectFilled(ImVec2(x, a.y + 6 * k), ImVec2(x + w, a.y + 13 * k), dark::Col(dark::kInk, 0.10f));
        dl->AddRectFilled(ImVec2(x, a.y + 6 * k), ImVec2(x + std::max(2 * k, w * (float)glide("t" + std::to_string(t), h / most, 0, 5)), a.y + 13 * k), dark::Col(dark::kInk, 0.72f));
        dark::Font f(dark::fMonoBold, 13.5f); right(a.x + c3, a.y + 2 * k, fmt(Tr("%.1f h"), h), dark::kInk);
    }
    ImGui::PopStyleVar();
}

// ---- a badge was earned: a slip comes down at the top of the screen and is stamped
struct Pop { int kind, n; bool first; };                 // kind -1: n of them at once
std::deque<Pop> g_pops;
void draw_pop() {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    static double began = -1;
    if (g_pops.empty()) { began = -1; return; }
    const double now_ = ImGui::GetTime(), lasts = 5.5;
    if (began < 0) began = now_;
    const float t = (float)(now_ - began), k = dark::S();
    if (t > lasts) { g_pops.pop_front(); began = -1; return; }
    const Pop pop = g_pops.front();
    const float in = !g_moving ? 1 : std::min({1.0f, t / 0.25f, (float)(lasts - t) / 0.25f}), slide = 1 - (1 - in) * (1 - in);
    const float w = std::floor(360 * k), h = std::floor(86 * k);
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(std::floor((screen.x - w) * 0.5f), std::floor(screen.y * 0.09f * slide - (1 - slide) * (h + 10 * k))));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    if (ImGui::Begin("##mm_badge", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 a = ImGui::GetWindowPos();
        dl->PushClipRectFullScreen();
        dark::Paper(dl, a, ImVec2(a.x + w, a.y + h));
        const auto& kinds = award_kinds();
        Badge b;
        b.kind = std::max(0, pop.kind); b.step = pop.kind < 0 ? 3 : pop.n;
        const float hit = !g_moving ? 1 : std::min(1.0f, std::max(0.0f, (t - 0.35f) / 0.14f));       // the stamp
        if (hit > 0) emblem(dl, ImVec2(a.x + 46 * k, a.y + h * 0.5f), 33 * k * (1 + 0.8f * (1 - hit) * (1 - hit)), b, hit, false);
        const float x = a.x + 90 * k, room = w - 100 * k;
        std::string over = Tr("BADGE EARNED"), name, how;
        if (pop.kind < 0) {
            over = pop.first ? Tr("WELCOME TO THE BADGES") : Tr("BADGES EARNED");
            name = form(Trn(pop.n, "%d badge", "%d badges"), pop.n);
            how = pop.first ? Tr("for all you did before. See your card.") : Tr("at once. See your card.");
        } else {
            name = TrOf(kinds[b.kind].name); how = award_text(kinds[b.kind], b.step);
            if (const char* const s = TrOf(step_name(kinds[b.kind], b.step)); *s) over += colon() + capitals(s);
        }
        { dark::Font f(dark::fBlack, fits(dark::fBlack, 12.5f, 9, room, over.c_str())); dl->AddText(ImVec2(x, a.y + 13 * k), dark::kOrange, over.c_str()); }
        { dark::Font f(dark::fBlack, fits(dark::fBlack, 23, 15, room, name.c_str())); dl->AddText(ImVec2(x, a.y + 27 * k), dark::kInk, cut(name, room).c_str()); }
        const float size = fits(dark::fLabel, 14, 12.5f, room, how.c_str());       // long ones on two lines
        { dark::Font f(dark::fLabel, size); const bool two = wide(how) > room; dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(x, a.y + (two ? 51 : 56) * k), dark::kInk, how.c_str(), nullptr, room); }
        dl->PopClipRect();
    }
    ImGui::End();
    ImGui::PopStyleVar();
}
