// Part of panel.cpp, inside its namespace: the job board, the jobs that run, their receipts, and the company. All drawn, no pictures.

int g_offer, g_past, g_drop, g_side;                     // the offer that is open; the ended job; the job that Drop was clicked on once; the side of the Work page
std::string g_member;                                    // the member that is looked at

ImU32 grade_ink(Grade g) { return g == Grade::Rush ? paper::kRed : g == Grade::Normal ? IM_COL32(43, 92, 150, 255) : IM_COL32(74, 110, 62, 255); }
const ImU32 kFirmInk[kColours] = {IM_COL32(178, 59, 40, 255), IM_COL32(43, 92, 150, 255), IM_COL32(74, 110, 62, 255), IM_COL32(193, 120, 28, 255), IM_COL32(108, 72, 128, 255), IM_COL32(52, 122, 126, 255), IM_COL32(120, 78, 48, 255), IM_COL32(60, 58, 54, 255)};
std::string firm_name(int id, const std::string& name) { return g_view.firm_names && !name.empty() ? name : "Company " + std::to_string(id); }
double secs(int ticks) { return ticks / (double)kSecond; }

void want_picture(Pen p, Want w) {
    switch (w) {
    case Want::Ore: picture(p, Group::Ores); break;
    case Want::Any: p.truck(true); break;
    case Want::Loads: for (int i = 0; i < 3; i++) { const float y = -0.72f + i * 0.55f; p.quad(-0.8f, y, 0.8f, y, 0.62f, y + 0.36f, -0.62f, y + 0.36f); } break;
    case Want::Big: p.quad(-0.95f, 0.1f, 0.95f, 0.1f, 0.65f, 0.75f, -0.65f, 0.75f); p.tri(-0.8f, 0.02f, 0.8f, 0.02f, 0, -0.85f); break;
    case Want::Clean: picture(p, Group::Clean); break;
    case Want::Mix: p.quad(-0.95f, -0.2f, -0.05f, -0.2f, -0.25f, 0.55f, -0.75f, 0.55f); p.quad(0.05f, -0.2f, 0.95f, -0.2f, 0.75f, 0.55f, 0.25f, 0.55f); p.disc(-0.5f, -0.45f, 0.26f); p.disc(0.5f, -0.45f, 0.26f); break;
    }
}
// a company's sign: a plate in its colour with one of eight shapes
void crest(ImDrawList* dl, ImVec2 c, float r, int colour, int shape, bool over = false) {
    ImVec2 v[6];
    auto plate = [&](float s, ImVec2 o) { for (int i = 0; i < 6; i++) v[i] = ImVec2(c.x + o.x + std::sin(i * kPi / 3) * s, c.y + o.y - std::cos(i * kPi / 3) * s); };
    const ImU32 ink = kFirmInk[std::clamp(colour, 0, kColours - 1)];
    if (over) r *= 1.08f;
    plate(r, ImVec2(r * 0.05f, r * 0.08f)); dl->AddConvexPolyFilled(v, 6, IM_COL32(0, 0, 0, 45));
    plate(r, ImVec2(0, 0)); dl->AddConvexPolyFilled(v, 6, ink);
    plate(r * 0.86f, ImVec2(0, 0)); for (int i = 0; i < 6; i++) dl->AddLine(v[i], v[(i + 1) % 6], IM_COL32(255, 250, 235, 150), std::max(1.0f, r * 0.05f));
    const Pen p{dl, c, r * 0.5f, kCream, ink};
    switch (shape) {
    case 0: p.tri(-1, 0.7f, 0.35f, 0.7f, -0.35f, -0.6f); p.tri(-0.1f, 0.7f, 1, 0.7f, 0.45f, -0.15f); break;            // hills
    case 1: p.gear(); break;
    case 2: p.bar(-0.7f, 0.75f, 0.5f, -0.5f, 0.2f); p.bar(0.7f, 0.75f, -0.5f, -0.5f, 0.2f); p.bar(0.15f, -0.8f, 0.85f, -0.15f, 0.36f); p.bar(-0.15f, -0.8f, -0.85f, -0.15f, 0.36f); break;       // two hammers
    case 3: p.truck(true); break;
    case 4: picture(p, Group::Ores); break;
    case 5: for (int i = 0; i < 5; i++) { const float a = i * 2 * kPi / 5; p.tri(std::sin(a) * 0.98f, -std::cos(a) * 0.98f, std::sin(a + 0.63f) * 0.4f, -std::cos(a + 0.63f) * 0.4f, std::sin(a - 0.63f) * 0.4f, -std::cos(a - 0.63f) * 0.4f); } p.disc(0, 0, 0.42f); break;
    case 6: p.tri(0.3f, -0.95f, 0.1f, 0.15f, -0.6f, 0.15f); p.tri(-0.3f, 0.95f, -0.1f, -0.15f, 0.6f, -0.15f); break;   // a flash
    default: p.ring(0, 0, 0.78f, 0.24f); for (int i = 0; i < 3; i++) { const float a = i * kPi / 3; p.bar(-std::cos(a) * 0.7f, -std::sin(a) * 0.7f, std::cos(a) * 0.7f, std::sin(a) * 0.7f, 0.13f); } p.disc(0, 0, 0.24f); break;       // a wheel
    }
}
void put_right(ImDrawList* dl, float x, float y, const std::string& t, ImU32 c) { dl->AddText(ImVec2(x - ImGui::CalcTextSize(t.c_str()).x, y), c, t.c_str()); }
void meter(ImDrawList* dl, ImVec2 a, float w, float h, float part, ImU32 ink) {
    dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), paper::Col(paper::kInk, 0.12f));
    if (part > 0) dl->AddRectFilled(a, ImVec2(a.x + std::max(2 * paper::S(), w * std::min(1.0f, part)), a.y + h), ink);
}
// a level with what is missing to the next
void level_bar(const char* what, double rep, const char* key, ImU32 ink) {
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const int l = level_of(rep);
    ImGui::Dummy(ImVec2(full, 25 * k));
    if (ImGui::IsItemHovered()) tip("Reputation grows with the worth of finished jobs, not with how many.\nLevel 2 opens long jobs, level 4 the biggest ones.");
    { paper::Font f(paper::fBold, 14); dl->AddText(p, paper::kInk, (std::string(what) + " " + std::to_string(l)).c_str()); }
    { paper::Font f(paper::fMonoBold, 12.5f); put_right(dl, p.x + full, p.y + 1 * k, l < 10 ? "reputation " + fmt("%.0f", std::floor(rep)) + fmt(" of %.0f", level_from(l + 1)) : "highest level", paper::kMuted); }
    meter(dl, ImVec2(p.x, p.y + 17 * k), full, 6 * k, (float)glide(key, l < 10 ? (rep - level_from(l)) / (level_from(l + 1) - level_from(l)) : 1, 0, 5), ink);
}
void ask_for(char what, int n = 0, int a = 0, int b = 0, const std::string& text = "", const std::string& who = "") { Ask q; q.what = what; q.n = n; q.a = a; q.b = b; q.text = text; q.who = who; work_ask(q); g_view_at = 0; }
const Firm* my_firm() { return firm_of(g_view.jobs, g_view.me); }
int my_role() { const Firm* f = my_firm(); return f ? f->members.at(g_view.me).role : kNobody; }
double my_rep() { const auto p = g_view.jobs.people.find(g_view.me); return p == g_view.jobs.people.end() ? 0 : p->second.rep; }
bool in_job(const Task& t) { const Firm* f = my_firm(); return t.firm ? f && f->id == t.firm : t.who == g_view.me; }
std::string amount_of(const Task& t, int which = 0) {
    const Offer& o = t.o;
    if (o.want == Want::Big) return "one load";
    if (o.want == Want::Loads) return fmt("%.0f", progress(t)) + fmt(" of %.0f loads", o.need[0]);
    return fmt("%.1f", std::floor(progress(t, which) * 10 + 0.01) / 10) + fmt(" of %.0f t", o.need[which]);
}

void offer_card(const Offer& o) {
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x, h = std::floor(47 * k);
    const bool open = g_offer == o.n;
    const Firm* f = my_firm();
    const int own = level_of(my_rep()), firm = f ? level_of(f->rep) : 0, role = my_role();
    const bool can = o.level <= own, can_firm = f && role >= kForeman && o.level <= firm;
    const JobRule& r = g_view.rule;
    const Grade grade = r.deadlines ? o.grade : Grade::Relaxed;
    const int rate = bonus_rate(o, r);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushID(o.n);
    if (ImGui::InvisibleButton("##offer", ImVec2(full, h))) g_offer = open ? 0 : o.n;
    const bool over = ImGui::IsItemHovered();
    const float in = (float)glide("of" + std::to_string(o.n), 1, 0, 7), dx = (1 - in) * 24 * k;       // a new one slides in
    const float fade = can || can_firm ? 1.0f : 0.5f;
    const ImVec2 a(p.x + dx, p.y);
    if (open) dl->AddRectFilled(a, ImVec2(a.x + full, a.y + h), paper::Col(paper::kInk, 0.10f));
    else if (over) dl->AddRectFilled(a, ImVec2(a.x + full, a.y + h), paper::Col(paper::kInk, 0.07f));
    dl->AddRectFilled(a, ImVec2(a.x + 4 * k, a.y + h - 3 * k), paper::Col(grade_ink(grade), fade));
    want_picture(Pen{dl, ImVec2(a.x + 25 * k, a.y + h * 0.5f - 1 * k), 14 * k, paper::Col(paper::kInk, fade * 0.9f), paper::kPaper}, o.want);
    const float x = a.x + 49 * k, right = a.x + full - 5 * k;
    const std::string gain = "+" + money_text(o.worth * rate / 100);
    float gw;
    { paper::Font g(paper::fMonoBold, 16.5f); gw = ImGui::CalcTextSize(gain.c_str()).x; put_right(dl, right, a.y + 4 * k, gain, paper::Col(paper::kInk, fade)); }
    const bool locked = !can && !can_firm;
    { paper::Font g(paper::fLabel, 12.5f); put_right(dl, right, a.y + 25 * k, locked ? "from level " + std::to_string(o.level) : std::to_string(rate) + "% bonus", locked ? paper::kRed : paper::kMuted); }
    { paper::Font g(paper::fBold, 16.5f); dl->AddText(ImVec2(x, a.y + 3 * k), paper::Col(paper::kInk, fade), cut(offer_title(o), right - gw - 10 * k - x).c_str()); }
    {
        paper::Font g(paper::fBold, 12.5f);
        const std::string t = o.starter ? "Easy start" : grade_name(grade);
        dl->AddText(ImVec2(x, a.y + 25 * k), paper::Col(grade_ink(grade), fade), t.c_str());
        const float w = ImGui::CalcTextSize(t.c_str()).x;
        paper::Font l(paper::fLabel, 12.5f);
        dl->AddText(ImVec2(x + w + 7 * k, a.y + 25 * k), paper::kMuted, cut((r.deadlines && o.ticks ? time_text(secs(o.ticks)) + " to do it" : std::string("no time limit")) + ", " + client_name(o.client), right - 72 * k - x - w).c_str());
    }
    if (open) {
        paper::Note((offer_rule(o) + " It pays in full as you sell, about " + money_text(o.worth) + ", and the bonus when the job is done.").c_str());
        paper::Note(("On the board for " + time_text(secs(o.left)) + " more. Sales from before you take it do not count.").c_str());
        if (locked) paper::Note(("It takes level " + std::to_string(o.level) + ". Finish smaller jobs to get there.").c_str());
        if (g_view.asking) paper::Note("Asking the host...");
        else {
            if (can && paper::Button("Take it", ImVec2(can_firm ? std::floor((full - 6 * k) / 2) : full, 0), true)) { ask_for('t', o.n); g_offer = 0; }
            if (can && can_firm) ImGui::SameLine(0, 6 * k);
            if (can_firm && paper::Button("For the company", ImVec2(can ? std::floor((full - 6 * k) / 2) : full, 0), false)) { ask_for('t', o.n, 1); g_offer = 0; }
        }
        ImGui::Dummy(ImVec2(0, 2 * k));
    }
    ImGui::PopID();
}
// a job that runs: what is in, what is missing, the clock
void task_card(const Task& t) {
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x;
    const Offer& o = t.o;
    const bool mix = o.want == Want::Mix, may = t.firm ? my_role() >= kForeman : t.who == g_view.me;
    const std::string id = std::to_string(o.n);
    const float h = std::floor((mix ? 98 : 79) * k);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(full, h));
    const bool over = ImGui::IsItemHovered();
    const ImU32 ink = grade_ink(o.ticks ? o.grade : Grade::Relaxed);
    dl->AddRectFilled(a, ImVec2(a.x + full, a.y + h), IM_COL32(255, 252, 236, 120));
    paper::Frame(dl, a, ImVec2(a.x + full, a.y + h), paper::Px(1.5f), paper::kInk);
    dl->AddRectFilled(a, ImVec2(a.x + 5 * k, a.y + h), ink);
    want_picture(Pen{dl, ImVec2(a.x + 25 * k, a.y + 21 * k), 13 * k, paper::kInk, IM_COL32(245, 236, 198, 255)}, o.want);
    const float x = a.x + 47 * k, right = a.x + full - 9 * k;
    float tw = 0;
    if (o.ticks) {
        const std::string left = t.out ? "time's up" : time_text(secs(t.left));
        paper::Font f(paper::fMonoBold, 16); tw = ImGui::CalcTextSize(left.c_str()).x + 10 * k;
        put_right(dl, right, a.y + 6 * k, left, t.left < 5 * 60 * kSecond ? paper::kRed : paper::kInk);
    }
    { paper::Font f(paper::fBold, 17); dl->AddText(ImVec2(x, a.y + 4 * k), paper::kInk, cut(offer_title(o), right - tw - x).c_str()); }
    {
        std::string s = t.firm ? "For " + firm_name(t.firm, t.firm_name) : std::string("For ") + client_name(o.client);
        if (o.want == Want::Clean) s += t.round ? ", " + std::to_string(t.round) + (t.round == 1 ? " spill" : " spills") + (t.round > 1 ? ": the next ends it" : ": one more is forgiven") : ", no spills so far";
        paper::Font f(paper::fLabel, 13); dl->AddText(ImVec2(x, a.y + 25 * k), o.want == Want::Clean && t.round > 1 ? paper::kRed : paper::kMuted, cut(s, right - x).c_str());
    }
    for (int i = 0; i < (mix ? 2 : 1); i++) {
        const float y = a.y + (47 + 19 * i) * k;
        const double need = o.want == Want::Big ? 1 : o.need[i];
        paper::Font f(paper::fMonoBold, 13);
        const std::string s = mix ? amount_of(t, i) + " " + clip(o.ore[i], 9) : amount_of(t, i);
        const float sw = ImGui::CalcTextSize(s.c_str()).x;
        put_right(dl, right, y - 3 * k, s, paper::kInk);
        meter(dl, ImVec2(a.x + 13 * k, y), right - sw - 9 * k - a.x - 13 * k, 9 * k, (float)glide("tk" + id + "_" + std::to_string(i), need > 0 ? progress(t, i) / need : 0, 0, 5), ink);
    }
    const float y = a.y + h - 19 * k;
    { paper::Font f(paper::fLabel, 13);
      const double now_ = bonus_now(t);
      if (t.out) dl->AddText(ImVec2(a.x + 13 * k, y), paper::kInk, cut("Ore tipped into the load-out in time still counts", right - a.x - 60 * k).c_str());
      else dl->AddText(ImVec2(a.x + 13 * k, y), paper::kInk, (now_ > 0.5 ? "Bonus so far " + money_text(glide("tb" + id, now_, 0, 6)) + ", paid at the end" : "Bonus about " + money_text(o.worth * o.rate / 100) + ", paid at the end").c_str()); }
    if (may) {                                           // a small word, not a big button: it is seldom wanted
        paper::Font f(paper::fBold, 13);
        const std::string s = g_drop == o.n ? "Really drop it?" : "Drop";
        const ImVec2 z = ImGui::CalcTextSize(s.c_str()), q(right - z.x, y);
        const bool hot = hovering(ImVec2(q.x - 6 * k, q.y - 3 * k), ImVec2(right + 6 * k, q.y + z.y + 3 * k));
        dl->AddText(q, hot || g_drop == o.n ? paper::kRed : paper::kMuted, s.c_str());
        if (hot) {
            dl->AddLine(ImVec2(q.x, q.y + z.y), ImVec2(right, q.y + z.y), paper::kRed, 1.2f * k);
            tip("The bonus is lost, and a little reputation.\nWhat was sold for it stays paid.");
            if (ImGui::IsMouseClicked(0)) { if (g_drop == o.n) { ask_for('x', o.n); g_drop = 0; } else g_drop = o.n; }
        } else if (g_drop == o.n && ImGui::IsMouseClicked(0)) g_drop = 0;
    }
    if (over && t.firm && ImGui::GetMousePos().y < y - 4 * k) {
        std::map<std::string, double> by;
        for (const Bit& p : t.parts) if (p.round == t.round) by[p.id] += p.t[0] + p.t[1];
        std::string s = "Taken by " + clip(t.who_name, 40);
        for (auto& [who, v] : by) { const auto n = g_view.jobs.people.find(who); s += "\n" + (n == g_view.jobs.people.end() ? std::string("Someone") : n->second.name) + fmt(": %.1f t", v); }
        tip(s.c_str());
    }
}
// what an ended job came to, like a till's receipt. Gives its height
float receipt(ImDrawList* dl, ImVec2 a, float w, const Task& t) {
    const float k = paper::S();
    const bool done = t.end == End::Done;
    float y = a.y;
    auto put_line = [&](const std::string& l, const std::string& r, bool strong) {
        paper::Font f(strong ? paper::fMonoBold : paper::fMono, 13);
        dl->AddText(ImVec2(a.x, y), paper::kInk, cut(l, w - ImGui::CalcTextSize(r.c_str()).x - 14 * k).c_str());
        put_right(dl, a.x + w, y, r, paper::kInk);
        y += 16 * k;
    };
    double all = 0, worth = 0;
    for (const Worker& s : t.shares) { all += s.t; worth += s.worth; }
    put_line("Delivered for it", fmt("%.1f t", all), false);
    put_line("Paid as it was sold", money_text(worth), false);
    if (done && t.o.ticks) put_line("Time left", time_text(secs(t.left)), false);
    put_line("Spills", std::to_string(t.spilled), false);
    if (t.shares.size() > 1) put_line("Best driver", clip(t.shares[0].name, 24), false);
    paper::Leader(dl, a.x, a.x + w, y + 3 * k, 0.6f); y += 8 * k;
    put_line(done ? "BONUS, " + std::to_string(t.o.rate) + "%" : "BONUS", money_text(t.bonus), true);
    if (t.shares.size() > 1) for (size_t i = 0; i < t.shares.size() && i < 6; i++) put_line("  " + t.shares[i].name + fmt(", %.1f t", t.shares[i].t), money_text(t.shares[i].bonus), t.shares[i].id == g_view.me);
    return y - a.y;
}
bool small_button(const char* t, bool strong = false) { return paper::Button(t, ImVec2(0, 0), strong, paper::kCaps * 0.84f, std::floor(25 * paper::S())); }
void rule_button(const std::string& text, bool on, const char* setting, const std::string& to, const char* hint) {
    if (small_button(text.c_str(), on)) { if (!ml->SetSetting(MOD, setting, to.c_str())) ml->Toast("The settings file cannot be written"); g_view_at = 0; }
    if (ImGui::IsItemHovered()) tip(hint);
}
void job_rules() {                                       // the host's, on the page itself
    const JobRule& r = g_view.rule;
    if (is_guest() || !g_view.rule_known) return;
    const float k = paper::S();
    paper::Sub("Rules of your games");
    rule_button(g_view.jobs_on ? "Jobs: on" : "Jobs: off", g_view.jobs_on, "contracts", g_view.jobs_on ? "false" : "true", "Off: no jobs, and every sale is paid in full");
    if (!g_view.jobs_on) return;
    ImGui::SameLine(0, 5 * k);
    const int out = g_view.outside_set, next = out >= 100 ? 0 : out / 25 * 25 + 25;
    rule_button("Other ore pays " + std::to_string(out) + "%", out < 100, "pay outside jobs", std::to_string(next), "What ore brings that is not for a job.\n100% is the game's own pay");
    ImGui::SameLine(0, 5 * k);
    rule_button(r.deadlines ? "Deadlines: on" : "Deadlines: off", r.deadlines, "job deadlines", r.deadlines ? "false" : "true", "Without deadlines there is no hurry, and the smaller bonus");
    if (r.outside == 100 && out < 100) paper::Note("Now all ore pays in full, because this game pays the whole crew for every sale. \"Pay: who delivers\" on the first page changes that.");
}
void contest_page();
void work_page() {
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x;
    static const char* const sides[] = {"Job board", "Done", "Contest"};
    if (const int hit = paper::ButtonRow(sides, g_side, 310, 11.8f); hit >= 0 && hit != g_side) { g_side = hit; turn(); }
    if (g_side == 2) { contest_page(); return; }
    const Book& b = g_view.jobs;
    if (!g_view.jobs_on) {
        paper::Sub("Job board");
        paper::Note(!is_guest() ? "Jobs are off in this game. Every sale is paid in full." : g_view.no_host_mod ? "The host has no Money Matters, so there are no jobs here. Every sale is paid in full." : !g_view.jobs_heard ? "Waiting for the host's job board." : "There are no jobs in this game: the host turned them off or has an older Money Matters. Every sale is paid in full.");
        job_rules();
        return;
    }
    if (g_side == 1) {
        paper::Sub("Jobs that ended");
        if (b.past.empty()) paper::Note("Nothing yet. Every job that ends leaves a receipt here.");
        int n = 0;
        for (size_t i = b.past.size(); i-- > 0 && n < 14; n++) {
            const Task& t = b.past[i];
            const std::string what = (t.end == End::Done ? "" : std::string(end_name(t.end)) + ": ") + offer_title(t.o);
            if (line(4000 + n, what, t.end == End::Done ? "+" + money_text(t.bonus) : "-", g_past == t.o.n, true, g_past == t.o.n ? nullptr : "Show the receipt")) g_past = g_past == t.o.n ? 0 : t.o.n;
            if (g_past != t.o.n) continue;
            const ImVec2 a = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float h = receipt(dl, ImVec2(a.x + 14 * k, a.y + 21 * k), full - 28 * k, t);
            paper::Frame(dl, ImVec2(a.x + 4 * k, a.y), ImVec2(a.x + full - 4 * k, a.y + h + 26 * k), paper::Px(1), paper::Col(paper::kInk, 0.45f));
            { paper::Font f(paper::fLabel, 13); dl->AddText(ImVec2(a.x + 14 * k, a.y + 3 * k), paper::kMuted, cut((t.firm ? firm_name(t.firm, t.firm_name) : t.who_name) + " for " + client_name(t.o.client) + ", " + day(t.when), full - 28 * k).c_str()); }
            ImGui::Dummy(ImVec2(full, h + 28 * k));
        }
        return;
    }
    level_bar("Your level", my_rep(), "myrep", paper::kRed);
    std::vector<const Task*> mine;
    for (const Task& t : b.tasks) if (in_job(t)) mine.push_back(&t);
    if (!mine.empty()) paper::Sub("Your jobs");
    for (const Task* t : mine) task_card(*t);
    paper::Sub("On the board");
    if (mine.empty()) {
        const int out = g_view.rule.outside;
        paper::Note(out < 100 ? ("Take a job: what you sell for it pays in full, with a bonus at the end. Other ore brings " + std::to_string(out) + "% of its worth.").c_str() : "Take a job: there is a bonus at the end, on top of what the ore brings.");
    }
    if (b.offers.empty()) paper::Note("The board is empty. A new job comes in every few minutes.");
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 3 * k));
    for (const Offer& o : b.offers) offer_card(o);
    ImGui::PopStyleVar();
    int others = 0;
    for (const Task& t : b.tasks) others += !in_job(t);
    if (others) paper::Note((std::to_string(others) + (others == 1 ? " job is" : " jobs are") + " being done by others.").c_str());
    job_rules();
}

// ---- the company
char g_firm_name[80];
int g_firm_colour = 0, g_firm_shape = 0;
bool g_editing, g_closing;
bool name_box(char* text, size_t n, const char* hint) {
    paper::Font f(paper::fLabel, 17);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(255, 255, 255, 140)); ImGui::PushStyleColor(ImGuiCol_InputTextCursor, paper::kInk); ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, paper::Col(paper::kRed, 0.35f)); ImGui::PushStyleColor(ImGuiCol_TextDisabled, paper::kMuted); ImGui::PushStyleColor(ImGuiCol_Text, paper::kInk);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    const bool enter = ImGui::InputTextWithHint("##firm", hint, text, n, ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::PopStyleColor(5);
    return enter;
}
// name, colour and sign. true: send it
bool looks(const char* button) {
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x;
    bool go = name_box(g_firm_name, sizeof g_firm_name, "Its name, 3 to 24 letters");
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const float big = 76 * k, each = (full - big - 8 * k) / 8;
    crest(dl, ImVec2(a.x + big * 0.5f, a.y + 36 * k), 34 * k, g_firm_colour, g_firm_shape);
    for (int i = 0; i < kColours; i++) {
        const ImVec2 q(a.x + big + 8 * k + each * i, a.y + 3 * k);
        ImGui::SetCursorScreenPos(q); ImGui::PushID(500 + i);
        if (ImGui::InvisibleButton("##c", ImVec2(each, 27 * k))) g_firm_colour = i;
        ImGui::PopID();
        dl->AddRectFilled(ImVec2(q.x + 3 * k, q.y + 3 * k), ImVec2(q.x + each - 3 * k, q.y + 24 * k), kFirmInk[i], 3 * k);
        if (g_firm_colour == i) dl->AddRect(ImVec2(q.x + 0.5f * k, q.y + 0.5f * k), ImVec2(q.x + each - 0.5f * k, q.y + 26.5f * k), paper::kInk, 4 * k, 0, 2 * k);
    }
    for (int i = 0; i < kEmblems; i++) {
        const ImVec2 q(a.x + big + 8 * k + each * i, a.y + 35 * k), c(q.x + each * 0.5f, q.y + 18 * k);
        ImGui::SetCursorScreenPos(q); ImGui::PushID(520 + i);
        if (ImGui::InvisibleButton("##e", ImVec2(each, 36 * k))) g_firm_shape = i;
        const bool over = ImGui::IsItemHovered();
        ImGui::PopID();
        if (g_firm_shape == i) dl->AddRectFilled(ImVec2(q.x + 1 * k, q.y), ImVec2(q.x + each - 1 * k, q.y + 36 * k), paper::Col(paper::kInk, 0.16f), 3 * k);
        crest(dl, c, each * 0.42f, g_firm_shape == i ? g_firm_colour : 7, i, over);
    }
    ImGui::SetCursorScreenPos(a);
    ImGui::Dummy(ImVec2(full, 74 * k));
    const bool good = !clean_name(g_firm_name).empty();
    if (good) go |= paper::Button(button, ImVec2(full, 0), true); else paper::Note("Letters, digits and simple signs. Everyone in the game can read it.");
    return go && good;
}
void firm_line(const Firm& f, int place, double most) {
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x, h = std::floor(39 * k);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(full, h));
    if (ImGui::IsItemHovered()) { std::string s = std::to_string(f.done) + (f.done == 1 ? " job done, bonuses " : " jobs done, bonuses ") + money_text(f.bonus); for (auto& [id, m] : f.members) s += "\n" + clip(m.name, 40) + (m.role == kOwner ? ", owner" : m.role == kForeman ? ", foreman" : ""); tip(s.c_str()); }
    crest(dl, ImVec2(p.x + 17 * k, p.y + 18 * k), 16 * k, f.colour, f.emblem);
    const float x = p.x + 40 * k, right = p.x + full - 4 * k;
    float mw;
    { paper::Font g(paper::fMonoBold, 16); const std::string m = money_text(glide("fm" + std::to_string(f.id), f.worth, 0, 6)); mw = ImGui::CalcTextSize(m.c_str()).x; put_right(dl, right, p.y + 3 * k, m, paper::kInk); }
    { paper::Font g(paper::fBold, 16.5f); dl->AddText(ImVec2(x, p.y + 2 * k), f.members.count(g_view.me) ? paper::kRed : paper::kInk, cut(std::to_string(place) + ". " + firm_name(f.id, f.name), right - mw - 10 * k - x).c_str()); }
    { paper::Font g(paper::fMono, 12.5f); put_right(dl, right, p.y + 21 * k, "level " + std::to_string(level_of(f.rep)), paper::kMuted); }
    meter(dl, ImVec2(x, p.y + 25 * k), right - 66 * k - x, 7 * k, (float)glide("fb" + std::to_string(f.id), most > 0 ? f.worth / most : 0, 0, 6), kFirmInk[f.colour]);
}
void firm_board() {
    const auto v = firms_ranked(g_view.jobs);
    if (v.size() < 2) return;
    paper::Sub("Companies, by the worth of their jobs");
    for (size_t i = 0; i < v.size() && i < 8; i++) firm_line(*v[i], (int)i + 1, v[0]->worth);
}
const char* role_name(int r) { return r == kOwner ? "Owner" : r == kForeman ? "Foreman" : "Driver"; }
void company_page() {
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x, gap = 6 * k;
    const Book& b = g_view.jobs;
    if (!g_view.jobs_on) { paper::Sub("Company"); paper::Note(is_guest() ? "Companies come with the host's job board, and there is none in this game." : "Companies come with the job board. Turn jobs on to have one."); job_rules(); return; }
    const Firm* f = my_firm();
    if (g_view.asking) paper::Note("Asking the host...");
    if (!f) {
        for (auto& [n, g] : b.firms) if (g.invited.count(g_view.me)) {
            paper::Sub("You are invited");
            const ImVec2 a = ImGui::GetCursorScreenPos();
            crest(ImGui::GetWindowDrawList(), ImVec2(a.x + 20 * k, a.y + 19 * k), 18 * k, g.colour, g.emblem);
            { paper::Font t(paper::fBlack, 20); ImGui::GetWindowDrawList()->AddText(ImVec2(a.x + 48 * k, a.y + 7 * k), paper::kInk, cut(firm_name(g.id, g.name), full - 50 * k).c_str()); }
            ImGui::Dummy(ImVec2(full, 38 * k));
            ImGui::PushID(n);
            if (small_button("Join", true)) ask_for('y', n);
            ImGui::SameLine(0, gap);
            if (small_button("No, thank you")) ask_for('w', n);
            ImGui::PopID();
        }
        paper::Sub("Start your own company");
        paper::Note("Jobs can be taken for a company and done together: everyone is paid for what they deliver, and the bonus is shared the same way. It works alone too.");
        if (looks("Open the company")) ask_for('c', 0, g_firm_colour, g_firm_shape, g_firm_name);
        if (!b.firms.empty()) paper::Sub("Or join one");
        for (auto& [n, g] : b.firms) {
            const bool asked = g.asking.count(g_view.me) != 0;
            if (line(4600 + n, firm_name(g.id, g.name) + ", " + std::to_string(g.members.size()) + (g.members.size() == 1 ? " member" : " members"), asked ? "asked" : "ask to join", false, true, asked ? "Click to take it back" : "Its owner or foreman has to say yes")) ask_for(asked ? 'w' : 'j', n);
        }
        firm_board();
        return;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 a = ImGui::GetCursorScreenPos();
    const int role = my_role();
    crest(dl, ImVec2(a.x + 33 * k, a.y + 35 * k), 31 * k, f->colour, f->emblem);
    { paper::Font t(paper::fBlack, 24); dl->AddText(ImVec2(a.x + 74 * k, a.y + 10 * k), paper::kInk, cut(firm_name(f->id, f->name), full - 76 * k).c_str()); }
    { paper::Font t(paper::fBold, 13.5f); dl->AddText(ImVec2(a.x + 74 * k, a.y + 39 * k), paper::kRed, role == kOwner ? "YOU ARE THE OWNER" : role == kForeman ? "YOU ARE A FOREMAN" : "YOU ARE A DRIVER"); }
    ImGui::Dummy(ImVec2(full, 68 * k));
    level_bar("Company level", f->rep, "firmrep", kFirmInk[f->colour]);
    a = ImGui::GetCursorScreenPos();
    const float w = std::floor((full - 3 * gap) / 4), h = 41 * k;
    box(a, w, h, "JOBS DONE", std::to_string(f->done));
    box(ImVec2(a.x + w + gap, a.y), w, h, "DELIVERED", fmt("%.0f t", f->tonnes));
    box(ImVec2(a.x + 2 * (w + gap), a.y), w, h, "BONUSES", money_text(f->bonus));
    box(ImVec2(a.x + 3 * (w + gap), a.y), w, h, "FAILED", std::to_string(f->failed));
    ImGui::Dummy(ImVec2(full, h + 1 * k));
    bool any = false;
    for (const Task& t : b.tasks) if (t.firm == f->id) { if (!any) paper::Sub("Company jobs"); any = true; task_card(t); }
    if (!any) paper::Note(role >= kForeman ? "No company job runs. Open one on the job board and pick \"For the company\"." : "No company job runs. The owner or a foreman takes them on the job board.");
    int n = 4700;
    for (auto& [id, name] : f->asking) {
        if (id == f->asking.begin()->first) paper::Sub("Want to join");
        line(n++, name, "", true, false);
        if (role < kForeman) continue;
        ImGui::PushID(id.c_str());
        if (small_button("Take them on", true)) ask_for('y', 0, 0, 0, "", id);
        ImGui::SameLine(0, gap);
        if (small_button("No")) ask_for('w', 0, 0, 0, "", id);
        ImGui::PopID();
    }
    paper::Sub(("Members: " + std::to_string(f->members.size())).c_str());
    std::vector<std::pair<std::string, Member>> v(f->members.begin(), f->members.end());
    std::stable_sort(v.begin(), v.end(), [](auto& x, auto& y) { return x.second.role > y.second.role; });
    n = 4800;
    for (auto& [id, m] : v) {
        const bool pick = role == kOwner && id != g_view.me;
        if (line(n++, m.name + (g_view.online.count(id) ? "" : ", away"), role_name(m.role), id == g_view.me, pick, "Change")) { g_member = g_member == id ? "" : id; g_closing = false; }
        if (!pick || g_member != id) continue;
        ImGui::PushID(id.c_str());
        if (small_button(m.role == kForeman ? "Make driver" : "Make foreman")) ask_for('r', 0, m.role == kForeman ? kDriver : kForeman, 0, "", id);
        if (ImGui::IsItemHovered()) tip("A foreman can take jobs for the company and bring people in");
        ImGui::SameLine(0, gap);
        if (small_button("Hand over")) { ask_for('h', 0, 0, 0, "", id); g_member.clear(); }
        if (ImGui::IsItemHovered()) tip("They become the owner, you a foreman");
        ImGui::SameLine(0, gap);
        if (small_button("Let go")) { ask_for('k', 0, 0, 0, "", id); g_member.clear(); }
        ImGui::PopID();
    }
    bool others = false, known = false;
    for (auto& id : g_view.online) {
        const auto p = b.people.find(id);
        if (id == g_view.me) continue;
        others = true;
        if (p == b.people.end() || !p->second.knows) continue;
        known = true;
        if (role < kForeman || firm_of(b, id) || f->asking.count(id)) continue;
        const bool did = f->invited.count(id) != 0;
        if (line(n++, p->second.name, did ? "invited" : "invite", false, !did, "Ask them to join")) ask_for('i', 0, 0, 0, "", id);
    }
    if (role >= kForeman && others && !known) paper::Note("The others in this game need Money Matters 1.5 or newer to join.");
    firm_board();
    ImGui::Dummy(ImVec2(0, 1 * k));
    if (role == kOwner) {
        if (g_editing) {
            paper::Sub("Name and sign");
            if (looks("Save")) { ask_for('e', 0, g_firm_colour, g_firm_shape, g_firm_name); g_editing = false; }
        }
        if (small_button(g_editing ? "Never mind" : "Name and sign")) { g_editing = !g_editing; print(g_firm_name, sizeof g_firm_name, "%s", f->name.c_str()); g_firm_colour = f->colour; g_firm_shape = f->emblem; }
        ImGui::SameLine(0, gap);
    }
    if (small_button(g_closing ? (role == kOwner ? "Really close it?" : "Really leave?") : role == kOwner ? "Close the company" : "Leave the company")) { if (g_closing) ask_for(role == kOwner ? 'z' : 'l'); g_closing = !g_closing; }
    if (g_closing && role == kOwner) paper::Note("Its level and its running jobs are gone then. What was earned stays yours.");
}

// ---- under the small slip: a bar that fills with the job, and its clock. Gives the height
float job_strips(ImVec2 a, float w) {
    std::vector<const Task*> v;
    if (g_view.jobs_on) for (const Task& t : g_view.jobs.tasks) if (in_job(t)) v.push_back(&t);
    std::stable_sort(v.begin(), v.end(), [](auto* x, auto* y) { return (x->o.ticks ? x->left : INT_MAX) < (y->o.ticks ? y->left : INT_MAX); });
    const float k = paper::S(), h = 21 * k;
    const ImU32 card = IM_COL32(222, 206, 146, 255);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float y = a.y;
    for (size_t i = 0; i < v.size() && i < 2; i++, y += h) {
        const Task& t = *v[i];
        const Offer& o = t.o;
        dl->AddRectFilled(ImVec2(a.x, y), ImVec2(a.x + w, y + h), card);
        meter(dl, ImVec2(a.x, y + h - 4 * k), w, 4 * k, (float)glide("st" + std::to_string(o.n), part_done(t), 0, 4), grade_ink(o.ticks ? o.grade : Grade::Relaxed));
        want_picture(Pen{dl, ImVec2(a.x + 13 * k, y + 8.5f * k), 6.5f * k, paper::kInk, card}, o.want);
        float tw = 0;
        paper::Font f(paper::fMonoBold, 12.5f);
        if (o.ticks) {
            const int m = t.left / (60 * kSecond);
            const std::string s = m >= 60 ? std::to_string(m / 60) + "h" + (m % 60 < 10 ? "0" : "") + std::to_string(m % 60) : time_text(secs(t.left));
            tw = ImGui::CalcTextSize(s.c_str()).x + 6 * k;
            put_right(dl, a.x + w - 6 * k, y + 1.5f * k, s, m < 5 ? paper::kRed : paper::kInk);
        }
        const bool mix = o.want == Want::Mix;
        const double need = o.need[0] + (mix ? o.need[1] : 0), have = mix ? std::min(progress(t), o.need[0]) + std::min(progress(t, 1), o.need[1]) : progress(t);
        const std::string s = o.want == Want::Big ? fmt("%.0f t load", o.need[0]) : fmt("%.0f", std::floor(have + 0.05)) + fmt(o.want == Want::Loads ? "/%.0f" : "/%.0f t", need);
        dl->AddText(ImVec2(a.x + 25 * k, y + 1.5f * k), paper::kInk, cut(s, w - 29 * k - tw).c_str());
    }
    return y - a.y;
}

// ---- a job has ended: its receipt comes out at the top of the screen
struct Slip { Task t; double mine; };
std::deque<Slip> g_slips;
void draw_slip() {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    static double began = -1;
    if (g_slips.empty() || !g_pops.empty()) { began = -1; return; }      // one thing at a time
    const double now_ = ImGui::GetTime(), lasts = 8;
    if (began < 0) began = now_;
    const float t = (float)(now_ - began), k = paper::S();
    if (t > lasts) { g_slips.pop_front(); began = -1; return; }
    const Slip& s = g_slips.front();
    const bool done = s.t.end == End::Done;
    static float tall = 150;
    const float in = !g_moving ? 1 : std::min({1.0f, t / 0.45f, (float)(lasts - t) / 0.25f}), slide = 1 - (1 - in) * (1 - in);
    const float w = std::floor(330 * k), h = std::floor((68 + tall + 8) * k);
    ImGui::SetNextWindowPos(ImVec2(std::floor((ImGui::GetIO().DisplaySize.x - w) * 0.5f), std::floor(ImGui::GetIO().DisplaySize.y * 0.07f * slide - (1 - slide) * (h + 10 * k))));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    if (ImGui::Begin("##mm_receipt", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 a = ImGui::GetWindowPos();
        dl->PushClipRectFullScreen();
        paper::Paper(dl, a, ImVec2(a.x + w, a.y + h));
        for (float x = a.x; x < a.x + w - 1; x += 11 * k) { const float e = std::min(x + 11 * k, a.x + w); dl->AddTriangleFilled(ImVec2(x, a.y + h - 1), ImVec2(e, a.y + h - 1), ImVec2((x + e) * 0.5f, a.y + h + 6 * k), paper::kPaperBot); }       // torn off
        { paper::Font f(paper::fBlack, 12.5f); dl->AddText(ImVec2(a.x + 16 * k, a.y + 12 * k), done ? paper::kRed : paper::kMuted, done ? "JOB DONE" : s.t.end == End::Late ? "OUT OF TIME" : s.t.end == End::Spilled ? "TOO MANY SPILLS" : "JOB DROPPED"); }
        if (done && s.mine > 0) { paper::Font f(paper::fMonoBold, 20); put_right(dl, a.x + w - 16 * k, a.y + 9 * k, "+" + money_text(g_moving ? s.mine * std::min(1.0, std::max(0.0, (t - 0.4) / 0.9)) : s.mine), paper::kInk); }
        { paper::Font f(paper::fBold, 18); dl->AddText(ImVec2(a.x + 16 * k, a.y + 31 * k), paper::kInk, cut(offer_title(s.t.o), w - 32 * k).c_str()); }
        tall = receipt(dl, ImVec2(a.x + 16 * k, a.y + 60 * k), w - 32 * k, s.t) / k;
        dl->PopClipRect();
    }
    ImGui::End();
    ImGui::PopStyleVar();
}
