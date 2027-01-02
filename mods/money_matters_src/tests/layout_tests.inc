// Every page, card, slip and hint at every size: no text lies over another or over the edge of a bar or box, none is cut off, none leaves its sheet, none is shortened to
// nothing or too small to read. The texts, boxes and their edges come from what Dear ImGui really drew (words.h), so nothing here repeats how the panel works a place out.

static std::map<std::string, int> g_wrong; static int g_texts, g_pictures; static std::string g_case;
static std::map<std::string, std::set<std::string>> g_said;
static void Wrong(const std::string& kind, const std::string& what) { g_bad++; g_wrong[kind]++; if (g_said[kind].size() < 14 && g_said[kind].insert(what).second) printf("   %s: %s [%s, %.0f x %.0f, scale %.2f]\n", kind.c_str(), what.c_str(), g_case.c_str(), ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y, scale_); }
static float Over(float a0, float a1, float b0, float b1) { return std::min(a1, b1) - std::max(a0, b0); }
static std::set<std::string> g_foreign;                  // proof that the other language was there
static void Judge() {
    const float k = scale_; const ImVec2 screen = ImGui::GetIO().DisplaySize;
    std::vector<const words::Word*> w;
    for (const auto& q : words::seen) {
        const ImGuiWindow* o = nullptr; for (const ImGuiWindow* i : ImGui::GetCurrentContext()->Windows) if (i->DrawList == q.dl) o = i;
        if (!o || q.alpha < 8) continue;
        const bool head = q.t == "t7" || q.t == "mods" || q.t == "MONEY MATTERS", sheet = !strncmp(o->Name, "##mm_open", 9);
        const float edge = head || !sheet ? 1 : o->Flags & ImGuiWindowFlags_ChildWindow ? 0 : 11 * k, left = o->Pos.x + edge, right = std::min(o->InnerRect.Max.x, o->Pos.x + o->Size.x) - edge;
        std::string big = q.t; for (char& c : big) if (c >= 'a' && c <= 'z') c -= 32;
        for (const auto& [from, to] : {std::pair{"SAWTOOTH BASIN NORTH", "12)"}, std::pair{"CATERPILLAR 797F", "WATER TANK"}, std::pair{"BO LINDQVIST-GUST", "KIRUNA"}}) if (big.find(from) != big.npos && big.find(to) == big.npos && big.find("...") == big.npos) Wrong("ends in the middle of a name", q.t);
        if (q.full.x < q.clip.x - 1 || q.full.z > q.clip.z + 1) Wrong("is cut off", q.t);
        if (q.ink.x < left - 1 || q.ink.z > right + 1)      // a round or a slanted letter stands a little out of its place { char e[90]; snprintf(e, sizeof e, ", letters %.1f to %.1f, room %.1f to %.1f", q.ink.x, q.ink.z, left, right); Wrong("leaves its sheet", q.t + e); }
        if (!sheet && (q.ink.y < o->Pos.y || q.ink.w > o->Pos.y + o->Size.y)) Wrong("leaves its sheet above or below", q.t);
        if (!(o->Flags & ImGuiWindowFlags_ChildWindow)) if (o->Pos.x < -0.5f || o->Pos.y < -0.5f || o->Pos.x + o->Size.x > screen.x + 0.5f || o->Pos.y + o->Size.y > screen.y + 0.5f) { char e[90]; snprintf(e, sizeof e, ": %.0f %.0f to %.0f %.0f: ", o->Pos.x, o->Pos.y, o->Pos.x + o->Size.x, o->Pos.y + o->Size.y); Wrong("its sheet leaves the screen", o->Name + (e + q.t.substr(0, 20))); }
        for (const char* p = q.t.c_str(); *p;) { const unsigned c = t7lang::Next(p); if (c >= 0x80) g_foreign.insert(q.t); if (c > 32 && !ImGui::GetFont()->IsGlyphInFont((ImWchar)c)) Wrong("has a letter that the font has not", q.t); }
        if (q.px < 7.95f * k) Wrong("is too small to read", q.t);
        if (q.t.size() > 3 && q.t.ends_with("...") && g_case.find("sort 0") == 0) Wrong("is shortened in a usual game", q.t);
        if (const size_t n = q.t.size(); n <= 5 && n >= 3 && q.t.substr(n - 3) == "...") Wrong("is shortened to nothing", q.t);
        const bool whole = q.ink.y > q.clip.y - 0.6f && q.ink.w < q.clip.w + 0.6f;      // not scrolled out by half
        const auto frame_ = [&](const ImVec4& b) { const float e = 5 * k; return b.x < o->Pos.x + e && b.y < o->Pos.y + e && b.z > o->Pos.x + o->Size.x - e && b.w > o->Pos.y + o->Size.y - e; };      // the sheet's own edge: what is scrolled ends there
        if (whole) for (const auto& b : words::boxes) if (b.dl == q.dl && !frame_(b.r) && Over(q.ink.x, q.ink.z, b.r.x, b.r.z) > 1 && Over(q.ink.y, q.ink.w, b.r.y, b.r.w) > 1 && !(q.ink.x > b.r.x - 0.6f && q.ink.z < b.r.z + 0.6f && q.ink.y > b.r.y - 0.6f && q.ink.w < b.r.w + 0.6f)) {
            char e[140]; snprintf(e, sizeof e, ", letters %.1f %.1f to %.1f %.1f, bar or box %.1f %.1f to %.1f %.1f", q.ink.x, q.ink.y, q.ink.z, q.ink.w, b.r.x, b.r.y, b.r.z, b.r.w); Wrong("lies over the edge of a bar or box", q.t + e); break; }
        w.push_back(&q);
    }
    for (size_t i = 1; i < w.size(); i++) for (size_t j = 0; j < i; j++) if (w[i]->dl == w[j]->dl && Over(w[i]->ink.x, w[i]->ink.z, w[j]->ink.x, w[j]->ink.z) > -1.5f && Over(w[i]->ink.y, w[i]->ink.w, w[j]->ink.y, w[j]->ink.w) > 0) Wrong("lies over another text", "\"" + w[j]->t + "\" and \"" + w[i]->t + "\"");
    g_texts += (int)w.size(); g_pictures++;
}
// What the game's renderer says after a picture: the letters are on the graphics card. Without it Dear ImGui keeps every size it ever made
static void Took() { for (ImTextureData* t : ImGui::GetPlatformIO().Textures) { if (t->Status == ImTextureStatus_WantCreate || t->Status == ImTextureStatus_WantUpdates) { t->SetTexID(1); t->SetStatus(ImTextureStatus_OK); } else if (t->Status == ImTextureStatus_WantDestroy) { t->SetTexID(ImTextureID_Invalid); t->SetStatus(ImTextureStatus_Destroyed); } } }
static void Draws(int n, float x = -9, float y = -9) { for (int i = 0; i < n; i++) { g_view_at = 0; words::seen.clear(); words::boxes.clear(); words::on = i + 1 == n; frame(x, y); words::on = false; Took(); } }
static ImGuiWindow* Sheet_() { return ImGui::FindWindowByName("##mm_open"); }
// the page as it is now, from its top to its end; walk: with the mouse over all of it
static void Look_(const std::string& what, bool walk = false) {
    g_case = what; if (!g_open) key_ = true;
    Draws(4); CHECK(g_open && !words::seen.empty()); Judge();
    ImGuiWindow* o = Sheet_();
    for (float at = 0; at < o->ScrollMax.y;) { at = std::min(at + o->InnerRect.GetHeight() * 0.8f, o->ScrollMax.y); ImGui::SetScrollY(o, at); Draws(2); Judge(); if (at >= o->ScrollMax.y - 1) break; }
    if (!walk) return;
    for (int part = 0; part < 2; part++) { ImGui::SetScrollY(o, part * o->ScrollMax.y); Draws(2); if (part && o->ScrollMax.y < 1) break;
        for (float y = o->Pos.y + 3; y < o->Pos.y + o->Size.y; y += 11 * scale_) for (const float x : {0.07f, 0.2f, 0.35f, 0.5f, 0.64f, 0.78f, 0.93f}) { Draws(2, o->Pos.x + o->Size.x * x, y); g_case = what + ", the mouse on it"; Judge(); } }
    ImGui::SetScrollY(o, 0); Draws(1);
}
static void Snap(const char* name) { if (!g_shots) return; if (ImGuiWindow* o = Sheet_()) ImGui::SetScrollY(o, 0); Draws(3); CHECK(Screen((std::string(g_shots) + "\\" + name + ".bmp").c_str())); }

// What a game can hold. 0: the first hour, 1: long names and large sums, 2: the widest letters and sums nobody reaches, 3: nothing at all
struct Sort { const char *me, *other, *third, *map, *machine; double sum, tonnes, hours; int count; };
static const Sort kSorts[] = {{"Tess", "Ann", "Bo Lindqvist", "Stonefall Canyon", "MJ WP25", 48210, 96, 12.4, 4}, {"Maximilian the Excavator Man 2000", "xX_Quarry_Dominator_Legend_99_Xx", "Bo Lindqvist-Gustavsson of Kiruna", "Sawtooth Basin North Quarry Extension (save 12)", "Caterpillar 797F Ultra Class Mining Truck with Water Tank", 98765432, 1234567, 12345.6, 12345},
    {"WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", "@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@", "MMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMM", "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", 88888888888, 888888888, 88888.8, 888888}, {"Tess", "Ann", "Bo", "Stonefall Canyon", "MJ WP25", 0, 0, 0, 0}};
static Row sold(const char* id, const char* name, const Sort& s, double part, int ores) {
    static const char* const kind[] = {"blue_ore_2", "space_rock_gravel", "compacted_sandy_gravel_with_clay", "dirt", "roadmix", "rusty_ore", "sand", "gravel"};
    Row r; r.id = id; r.name = name; r.money = s.sum * part; r.tonnes = s.tonnes * part; r.loads = (int)(s.count * part); r.best = r.money / 3;
    for (int i = 0; i < ores && r.money > 0; i++) r.ores[kind[i]] = {r.money / ores * (1 + 0.1 * (ores - i)), r.tonnes / ores}; return r;
}
static Profile someone(const char* id, const char* name, const Sort& s, double part, int badges) {
    Profile p; p.id = id; p.name = name; p.money = s.sum * part; p.tonnes = s.tonnes * part; p.hours = s.hours * part; p.moved = s.tonnes * 7 * part; p.account = s.sum * part; p.best_game = s.sum * part; p.best_sale = s.sum * part / 3; p.wins = p.cheers = p.games = p.loads = (int)(s.count * part); p.ping = s.count ? 1234 : 0; p.seen = 1766000600; p.driving = s.machine; p.deeds.told = 1; p.maps = s.count;
    const int n = s.hours > 0 ? s.count > 9 ? 16 : 2 : 0;
    for (int i = 0; i < n; i++) { Machine m; m.name = "m" + std::to_string(i); m.shown = std::string(s.machine) + (i ? " " + std::to_string(i) : ""); m.hours = s.hours * part / (i + 2); m.tonnes = s.tonnes * part / (i + 1); m.recoveries = s.count; m.type = i % kClasses; p.machines.push_back(m); }
    if (s.hours > 0) { for (int j = 0; j < kJobs; j++) { p.work.all[j] = {s.hours * 3600 * part / (j + 2), s.tonnes * part, s.tonnes * 9}; p.here[j] = s.hours * 1800 * part / (j + 2); for (const Machine& m : p.machines) p.work.by[j][m.name] = {m.hours * 900, m.tonnes, 1}; } p.work.mud = {s.hours * 900, s.hours * 90, s.count, s.count, s.count * 10000.0}; p.here_mud = {s.hours * 400, s.hours * 40, s.count, s.count, s.count * 10000.0}; }
    for (int i = 0; badges && i < (int)award_kinds().size(); i++) { Award a; a.step = std::min(award_kinds()[i].steps(), badges); for (auto& t : a.when) t = 1766000600; p.awards[award_kinds()[i].id] = a; }
    p.ups_known = true; for (int i = 0; i < 8; i++) p.ups[i] = s.count > 9 ? 10 : i % 4; return p;
}
static void Put(int sort, int ores) {
    const Sort& s = kSorts[sort]; const View fresh; view_ = fresh; View& v = view_; v.ready = true; v.me = "1"; v.pay = true; v.now.uid = "u"; v.now.map = s.map; v.doing = Job::Idle; v.ups_highest = sort == 2 ? 3 : 10;
    g_store.boards.clear(); g_gains.clear(); g_who.clear(); g_board.clear(); g_badge = -1; g_earlier = false; key_name_ = sort == 1 ? "Ctrl+Alt+Shift+ScrollLock" : sort == 2 ? "" : "F7";
    if (sort == 3) return;
    v.now.rows = {sold("1", s.me, s, 0.9, ores), sold("2", s.other, s, 1, ores), sold("3", s.third, s, 0.2, 1)}; v.now.loose_money = s.sum / 2; v.now.loose_tonnes = s.tonnes / 2; v.online = {"1", "2"}; v.modded = {"1", "2", "3"}; v.ores = {"Azurite", "Ironstone", "Quartz"}; if (sort) for (int i = 4; i < 12; i++) v.now.rows.push_back(sold(std::to_string(i).c_str(), s.third, s, 1.0 / i, 2));
    v.overall = v.now.rows; v.crew = s.sum; v.best_before = s.sum * 3; v.profiles["1"] = someone("1", s.me, s, 1, 0); v.profiles["2"] = someone("2", s.other, s, 0.8, 3); v.profiles["3"] = someone("3", s.third, s, 0.5, 1); v.profiles["3"].ups_known = false;
    for (int i = 0; i < (sort ? 12 : 2); i++) { Board b; b.uid = "p" + std::to_string(i); b.map = s.map; b.host = i % 2 ? s.other : ""; b.last = 1766000600; b.rows = v.now.rows; v.past.push_back(b); }
    v.respawn.mode = sort == 0 ? 2 : 1; v.shared = {s.other, s.third}; if (sort) v.prices = {1000000000, 1000000000, 1000000000};
}
static void Contest_(const Sort& s, Goal g, double left) { Contest& c = view_.contest; c = {}; c.id = 1; c.goal = g; c.ore = "Quartz gravel"; c.by = "1"; c.minutes = 30; c.left = left; for (const Row& r : view_.now.rows) { Row o; o.id = r.id; o.name = r.name; o.money = r.money; c.rows.push_back(o); } (void)s; }

static void layout_tests() {
    puts("   every text at every size");
    auto& io = ImGui::GetIO(); set_["animations"] = "false"; set_["upgrades"] = "true"; const auto was_ups = ups_kind_; const float main = ImGui::GetStyle().FontScaleMain;
    // as the loader scales itself with the height of the screen, and scales a later loader may bring. letters: the size set in the game
    static const struct { float w, h, s, letters; } screens[] = {{1920, 1080, 1, 1}, {1280, 720, 0.8f, 1}, {2560, 1440, 1.25f, 1}, {3840, 2160, 2, 1}, {3440, 1440, 1.33f, 1.5f}, {1920, 1080, 1.5f, 1.25f}, {1280, 720, 0.67f, 0.75f}, {1024, 768, 0.8f, 1}};
    static const char* const sides[] = {"operator", "badges", "loads", "hours", "machines"};
    int shots = 0;
    for (const auto& c : screens) for (int sort = 0; sort < 4; sort++) {
        const int was = g_bad; const bool first = &c == screens, walk = &c - screens < 2 && sort < 3; const Sort& s = kSorts[sort]; io.DisplaySize = {c.w, c.h}; scale_ = c.s; ImGui::GetStyle().FontScaleMain = c.letters; if (g_open) { key_ = true; Draws(3); } guest_ = false; why_ = nullptr; ups_kind_ = 0;
        const auto page = [&](const std::string& n, bool over = false) { const std::string name = "sort " + std::to_string(sort) + ", " + n; Look_(name, over && walk); if (first && sort < 3) { char t[90]; snprintf(t, sizeof t, "L%02d_%d_%s", shots++, sort, n.c_str()); for (char& x : t) if (x == ' ' || x == ',') x = '_'; Snap(t); } };
        Put(sort, sort ? 8 : 2); g_page = Page::Now;
        page("this game", true); guest_ = true; view_.lock = true; page("this game, guest"); view_.no_host_mod = true; page("this game, host without the mod"); guest_ = false; view_.no_host_mod = false; page("this game, modded ones to buy"); view_.respawn.mode = 3; page("this game, no teleporting");
        why_ = "the station board's button could not be hooked"; page("this game, nothing works"); why_ = nullptr;
        if (sort < 3) { for (const double other : {0.5, 3.0}) { Put(sort, 2); view_.now.rows.resize(1); view_.best_before = s.sum * other; page(other < 1 ? "this game, alone, best yet" : "this game, alone"); } }
        Put(sort, 3); g_page = Page::Contest; page("contest"); if (!view_.ores.empty()) { view_.ores = {"Ironstone", "Compacted sandy gravel with clay", "Quartz gravel"}; page("contest, long ores"); } guest_ = view_.no_host_mod = true; page("contest, host without the mod"); guest_ = view_.no_host_mod = false;
        for (const Goal g : {Goal::Money, Goal::Tonnes, Goal::Load, Goal::Ore}) { Contest_(s, g, 1799); page("contest runs " + std::to_string((int)g)); } Contest_(s, Goal::Ore, 0); page("contest over");
        Put(sort, 8); g_page = Page::Records; page("records", true); g_earlier = true; page("earlier games", true); if (!view_.past.empty()) { g_board = "p1"; page("an earlier game"); } g_board.clear(); g_earlier = false;
        g_page = Page::Upgrades; for (int kind = 0; kind < 4; kind++) { ups_kind_ = kind; guest_ = kind == 1; why_ = kind == 2 ? "they switched themselves off after a fault" : nullptr; page("upgrades " + std::to_string(kind), !kind); } guest_ = false; why_ = nullptr; ups_kind_ = 0;
        for (const char* who : {"1", "2", "3"}) for (int side = 0; side < 5; side++) { g_who = who; g_card = side; g_badge = -1; page(std::string("card of ") + who + " " + sides[side], who[0] < '3'); }
        // every badge that is looked at, not earned and with every step; also the slip that tells of it
        for (int badges = 0; badges <= 3; badges++) { if (sort == 3) break; view_.profiles["1"] = someone("1", s.me, s, 1, badges); if (!badges) view_.profiles["1"].loads = 1, view_.profiles["1"].hours = 0.1, view_.profiles["1"].money = 88888; g_who = "1"; g_card = 1; for (int i = 0; i < (int)award_kinds().size(); i++) { g_badge = i; g_case = "sort " + std::to_string(sort) + ", badge " + std::to_string(i) + " step " + std::to_string(badges); Draws(4); Judge(); } }
        g_who.clear(); key_ = true; Draws(3); CHECK(!g_open);
        for (int i = -1; i < (int)award_kinds().size(); i++) for (int step = 1; step <= (i < 0 ? 2 : award_kinds()[i].steps()); step++) { g_pops.clear(); g_pops.push_back({i, i < 0 ? 47 : step, step == 2}); g_case = "sort " + std::to_string(sort) + ", badge earned " + std::to_string(i); Draws(2); Judge(); if (first && !sort && (i < 1 || i == 13)) { char t[40]; snprintf(t, sizeof t, "L_pop_%d_%d", i + 1, step); Snap(t); } } g_pops.clear(); Draws(1);
        // the small slip: alone, with a delivery, with a contest, with both
        for (int more = 0; more < 8; more++) { Put(sort, 2); if (more & 2) Contest_(s, Goal::Ore, 1799); if (more & 4) view_.now.rows.resize(std::min<size_t>(1, view_.now.rows.size())); Draws(2); if (more & 1 && !view_.now.rows.empty()) g_gains[view_.now.rows.back().id] = {s.sum, ImGui::GetTime(), "Compacted sandy gravel with clay"}; g_case = "sort " + std::to_string(sort) + ", slip " + std::to_string(more); Draws(3); Judge(); if (first && sort < 3) { char t[40]; snprintf(t, sizeof t, "L_slip_%d_%d", sort, more); if (g_shots) Screen((std::string(g_shots) + "\\" + t + ".bmp").c_str()); } }
        printf("   %4.0f x %4.0f, scale %.2f, what %d: %5d pictures, %7d texts, %d wrong\n", c.w, c.h, c.s, sort, g_pictures, g_texts, g_bad - was); g_pictures = g_texts = 0;
    }
    for (const auto& [kind, n] : g_wrong) printf("   %d times a text %s\n", n, kind.c_str());
    Put(0, 2); ups_kind_ = was_ups; set_["animations"] = "true"; ImGui::GetStyle().FontScaleMain = main; io.DisplaySize = {1280, 720}; scale_ = 0.8f; key_name_ = "F7"; g_page = Page::Now; if (!g_open) { key_ = true; Draws(2); }
}
