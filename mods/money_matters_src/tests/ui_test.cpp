// The panel without the game: a made-up host's game with jobs and companies, every new page drawn once, and clicked through.
// ui_test.exe [folder for pictures]
#include "../game/panel.cpp"
#include "screen.h"
#include "desk.h"
#include <fstream>
#include <map>

static int g_bad;
#define CHECK(x) do { if (!(x)) { printf("FAIL %d: %s\n", __LINE__, #x); g_bad++; } } while (0)
static std::map<std::string, std::string> set_{{"panel", "true"}, {"animations", "true"}, {"achievement messages", "true"}, {"panel height", "4"}};
static bool key_, guest_, free_, other_, game_esc_;        // the mouse is free; another mod's window is open; the game acted on Esc
static std::vector<std::string> toasts_;
namespace mm {
const MLApi* ml; bool g_off; std::recursive_mutex g_lock; Store g_store; std::string g_me = "1", g_name = "Tess";
static Desk desk_; static View view_; static std::vector<Ask> asked_;
Desk& desk() { return desk_; }
void fault(const char* w, unsigned long) { printf("FAIL: fault in %s\n", w); g_bad++; g_off = true; }
bool yes(const char* s, bool o) { const auto i = set_.find(s); return i == set_.end() ? o : i->second == "true"; }
bool is_guest() { return guest_; } void act(Act) {} void changed() {} void forget_board(const std::string&) {}
int steam_level(const std::string&) { return 0; } const uint32_t* steam_face(const std::string&) { return nullptr; }
bool lock_available(const char**) { return true; } bool pay_available(const char**) { return true; } bool respawn_available(const char**) { return true; } double respawn_next() { return 500; }
bool upgrades_available(const char**) { return true; } std::vector<UpgradeLine> upgrades_list() { return {}; } void upgrades_buy(int) {} void upgrades_open() {}
void fill_view(View& v) { v = view_; v.jobs = desk_.book; v.rule = desk_.rule; v.outside_set = 50; v.guest = guest_; }
void work_ask(const Ask& a) { asked_.push_back(a); desk_.ask(a, 1766900000); }
}
using namespace mm;
static void frame(float x = -9, float y = -9, bool down = false) {
    auto& io = ImGui::GetIO();
    io.DeltaTime = 1 / 30.f; io.AddMousePosEvent(x, y); io.AddMouseButtonEvent(0, down);
    ImGui::NewFrame();
    if (const ImGuiID id = ImHashStr("another mod's window"); other_ && ImGui::TestKeyOwner(ImGuiKey_Escape, id)) { ImGui::SetKeyOwner(ImGuiKey_Escape, id, ImGuiInputFlags_LockUntilRelease); if (ImGui::IsKeyPressed(ImGuiKey_Escape, ImGuiInputFlags_None, id)) other_ = false; }
    panel_frame(1);
    game_esc_ |= !ImGui::IsAnyItemActive() && !ImGui::GetCurrentContext()->ActiveIdPreviousFrame && ImGui::IsKeyPressed(ImGuiKey_Escape, false);     // as the game asks, 0x1379E60
    ImGui::Render();
}
static void esc() { auto& io = ImGui::GetIO(); game_esc_ = false; io.AddKeyEvent(ImGuiKey_Escape, true); frame(700, 950); frame(700, 950); io.AddKeyEvent(ImGuiKey_Escape, false); frame(700, 950); frame(700, 950); }
static const char* g_shots;
static void shot(const char* name, int frames = 60) { g_view_at = 0; for (int i = 0; i < frames; i++) frame(); if (g_shots) CHECK(Screen((std::string(g_shots) + "\\" + name + ".bmp").c_str())); }
static Offer offer(int n, Want w, Grade g, int size, double a, double b, const char* ore, const char* ore2, double worth, int minutes, int level = 1) { Offer o; o.n = n; o.want = w; o.grade = g; o.size = size; o.need[0] = a; o.need[1] = b; o.ore[0] = ore; o.ore[1] = ore2; o.worth = worth; o.ticks = minutes * 3600; o.left = 1500 * 60; o.level = level; o.client = n; o.starter = n == 1; o.rate = bonus_rate(o, {}); return o; }
static Row row(const char* id, const char* name, double m, double t) { Row r; r.id = id; r.name = name; r.money = m; r.tonnes = t; r.loads = 9; r.best = m / 5; r.ores["blue_ore_2"] = {m * 0.8, t * 0.6}; r.ores["dirt"] = {m * 0.2, t * 0.4}; return r; }
int main(int argc, char** argv) {
    if (argc > 1) g_shots = argv[1];
    static MLApi api = {}; api.version = 5; ml = &api;
    ImGuiContext* ctx = ImGui::CreateContext();
    auto& io = ImGui::GetIO(); io.DisplaySize = {760, 1000}; io.IniFilename = nullptr; io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
    static ImFont* fonts[5]; int nf = 0; for (const char* f : {"arialnb", "ariblk", "arialn", "cour", "courbd"}) { std::ifstream in(std::string("C:\\Windows\\Fonts\\") + f + ".ttf", std::ios::binary); std::string* s = new std::string(std::istreambuf_iterator<char>(in), {}); fonts[nf++] = s->empty() ? nullptr : io.Fonts->AddFontFromMemoryTTF(s->data(), (int)s->size(), 17); }
    for (ImFont* f : fonts) if (!f) { puts("the fonts are not there: no pages drawn"); return 0; }
    auto& st = ImGui::GetStyle(); st.WindowRounding = 0; st.WindowBorderSize = 0; st.ItemSpacing = {6, 5}; st.Colors[ImGuiCol_WindowBg] = {0, 0, 0, 0}; st.Colors[ImGuiCol_Text] = ImGui::ColorConvertU32ToFloat4(paper::kInk);
    static ImGuiContext* c_ = ctx;
    api.ImGui = [](MLImGui* g) { ImGuiMemAllocFunc a; ImGuiMemFreeFunc f; void* u; ImGui::GetAllocatorFunctions(&a, &f, &u); *g = {}; g->context = c_; g->alloc = (decltype(g->alloc))a; g->free = (decltype(g->free))f; g->user = u; g->font_bold = fonts[0]; g->font_black = fonts[1]; g->font_regular = fonts[2]; g->font_mono = fonts[3]; g->font_mono_bold = fonts[4]; g->scale = 1; return 1; };
    api.KeyPressed = [](const char*, const char*) { return (int)std::exchange(key_, false); };
    api.KeyName = [](const char*, const char*, char* o, int n) { snprintf(o, n, "F7"); return 1; };
    api.Setting = [](const char*, const char* s, char* o, int n) { const auto i = set_.find(s); snprintf(o, n, "%s", i == set_.end() ? "" : i->second.c_str()); return (int)(i != set_.end()); };
    api.SetSetting = [](const char*, const char* s, const char* v) { set_[s] = v; return 1; };
    api.Toast = [](const char* t) { toasts_.push_back(t); }; api.Log = [](const char*, const char*, ...) {}; api.FreeMouse = [](const char*, int on) { free_ = on != 0; };

    Desk& d = desk_; d.me = "1"; d.name = "Tess"; d.begin_host("u", "g", -1); d.on = true;
    View& v = view_; v.ready = true; v.me = "1"; v.pay = true; v.now.uid = "u"; v.now.map = "Stonefall Canyon"; v.now.rows = {row("1", "Tess", 48210, 96), row("2", "Ann", 61874, 131), row("3", "Bo Lindqvist", 9120, 22)}; v.online = v.modded = {"1", "2", "3"}; v.jobs_on = v.jobs_heard = v.rule_known = true; v.ores = {"Azurite", "Ironstone"}; v.overall = v.now.rows; std::swap(v.overall[0], v.overall[1]); v.profiles["1"].id = "1"; v.profiles["1"].name = "Tess"; v.profiles["1"].money = 48210; v.profiles["1"].deeds.told = 1; v.profiles["1"].jobs = {4, 1, 1, 2, 2, 0, 12800};
    for (auto [id, n] : {std::pair{"1", "Tess"}, {"2", "Ann"}, {"3", "Bo Lindqvist"}}) { d.book.people[id].name = n; d.book.people[id].knows = true; }
    d.book.offers = {offer(1, Want::Any, Grade::Relaxed, 0, 25, 0, "", "", 9800, 0), offer(2, Want::Ore, Grade::Normal, 0, 40, 0, "Azurite", "", 23800, 60), offer(3, Want::Clean, Grade::Rush, 1, 55, 0, "", "", 21000, 45), offer(4, Want::Mix, Grade::Normal, 1, 30, 20, "Azurite", "Ironstone", 21400, 85), offer(5, Want::Loads, Grade::Relaxed, 1, 8, 12, "", "", 52000, 0), offer(6, Want::Big, Grade::Rush, 0, 21, 0, "", "", 11200, 20), offer(7, Want::Ore, Grade::Rush, 3, 190, 0, "Ironstone", "", 38000, 210, 4)};
    d.tick = 1000;
    for (int i = 0; i < 5; i++) frame();
    shot("01_small");
    key_ = true; shot("02_this_game");
    g_page = Page::Work; turn(); shot("03_board_new_player");
    g_offer = 2; shot("04_offer_open");
    std::vector<Event> ev; Ask q; auto by = [&](const char* id, const char* n, char what, int num = 0, int a = 0, int b = 0, const char* text = "", const char* who = "") { q = {}; q.id = 1; q.what = what; q.n = num; q.a = a; q.b = b; q.text = text; q.who = who; return decide(d.book, d.rule, q, id, n, 1000, 1766900000, ev); };
    g_page = Page::Company; turn(); shot("05_company_none");
    print(g_firm_name, sizeof g_firm_name, "Red Rock Haulage"); g_firm_colour = 1; g_firm_shape = 2; shot("06_company_new");
    // the mouse beside the open sheet, and Esc: one press leaves the text, the next closes the sheet, and only then the game hears it
    frame(700, 950); frame(700, 950); CHECK(g_open && free_ && io.WantCaptureMouse);
    for (float y = 200; y < 280 && !io.WantTextInput; y += 6) { frame(200, y); frame(200, y, true); frame(200, y); frame(200, y); }
    CHECK(io.WantTextInput); esc(); CHECK(!io.WantTextInput && g_open && !game_esc_ && !strcmp(g_firm_name, "Red Rock Haulage"));
    esc(); CHECK(!g_open && !free_ && !io.WantCaptureMouse && !game_esc_); esc(); CHECK(game_esc_);
    key_ = true; other_ = true; frame(); esc(); CHECK(!other_ && g_open && !game_esc_); esc(); CHECK(!g_open && !game_esc_); key_ = true; frame();
    CHECK(by("1", "Tess", 'c', 0, 1, 2, "Red Rock Haulage") == kYes && by("1", "Tess", 'i', 0, 0, 0, "", "2") == kYes && by("2", "Ann", 'y', 1) == kYes);
    d.book.people["1"].rep = 41; d.book.firms[1].rep = 96; d.book.firms[1].done = 7; d.book.firms[1].worth = 96000; d.book.firms[1].tonnes = 214; d.book.firms[1].bonus = 38400;
    CHECK(by("1", "Tess", 't', 2) == kYes && by("1", "Tess", 't', 3) == kYes && by("1", "Tess", 't', 4, 1) == kYes);
    auto sale = [&](const char* id, const char* ore, double t, double price) { Delivery s; s.tick = 2000; s.id = id; s.tonnes = t; s.money = t * price; s.ores[ore] = {s.money, t}; settle(d.book, d.rule, s, 1766900000, ev); };
    sale("1", "blue_ore_2", 23.8, 590); sale("2", "blue_ore_2", 18.2, 590); sale("2", "rusty_ore_2", 9.5, 190); sale("1", "dirt", 31, 5); note_cut(d.book, "1", 6120, 2000);
    d.book.tasks[0].left = 27 * 3600; d.book.tasks[1].left = 4 * 3600 + 700; d.book.tasks[1].round = 1; for (Bit& p : d.book.tasks[1].parts) p.round = 1;
    g_page = Page::Work; g_offer = 0; turn(); shot("07_board_working");
    g_page = Page::Company; turn(); shot("08_company");
    CHECK(by("3", "Bo Lindqvist", 'c', 0, 3, 5, "Lindqvist & Sons") == kYes); d.book.firms[2].worth = 52000; d.book.firms[2].rep = 52; g_member = "2"; g_editing = true; shot("09_company_owner");
    g_editing = false; g_member.clear();
    g_page = Page::Now; turn(); shot("10_this_game_paid");
    key_ = true; shot("11_small_working");
    // both end: a company's receipt, and one that ran out
    CHECK(by("1", "Tess", 'x', 2) == kYes); sale("1", "blue_ore_2", 12, 590); sale("2", "rusty_ore_2", 11, 190);
    CHECK(d.book.past.size() == 2 && d.book.past.back().shares.size() == 2); for (Task& t : d.book.past) { t.spilled = 1; }
    if (!d.book.past.empty()) { const Task t = d.book.past.back(); job_pop(t, t.shares[0].bonus); shot("12_receipt", 75); g_slips.clear(); }
    key_ = true; frame(); g_page = Page::Work; g_side = 1; g_past = d.book.past.empty() ? 0 : d.book.past.back().o.n; turn(); shot("13_done");
    g_side = 2; turn(); shot("14_contest"); g_side = 0; g_page = Page::Records; turn(); shot("15_records"); g_earlier = true; turn(); shot("16_earlier"); g_earlier = false;
    g_who = "1"; g_card = 1; g_badge = award_index("jobs"); turn(); shot("17_badges"); g_who.clear();
    guest_ = true; view_.guest = true; view_.jobs_on = false; g_page = Page::Work; turn(); shot("18_guest_no_jobs"); view_.jobs_on = true; shot("19_guest_board"); guest_ = false; view_.guest = false;
    // clicking: open the first offer and take it
    CHECK(by("1", "Tess", 'x', 3) == kYes); g_offer = 0; g_view_at = 0; for (int i = 0; i < 30; i++) frame();
    const size_t had = asked_.size(); bool took = false;
    for (float y = 250; y < 900 && !took; y += 7) { const int was = g_offer; frame(300, y); frame(300, y, true); frame(300, y); if (asked_.size() > had && asked_.back().what == 't') took = true; else if (g_offer != was && g_offer) y += 40; }      // under the card that opened comes its button
    CHECK(took);
    for (auto& t : toasts_) CHECK(t.size() < 200);
    printf(g_bad ? "%d FAILED\n" : "ui test passed\n", g_bad);
    return g_bad != 0;
}
