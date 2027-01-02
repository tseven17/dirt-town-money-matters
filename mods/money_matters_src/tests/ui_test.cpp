// The panel without the game: a made-up host's game, every page drawn once, and clicked through.
// ui_test.exe [folder for pictures]
#include "words.h"
#include "../game/panel.cpp"
#include "screen.h"
#include "../game/t7_words.h"
#include "../../shared/t7_lang/test_fonts.h"
#include <array>
#include <fstream>
#include <map>

static int g_bad;
#define CHECK(x) do { if (!(x)) { printf("FAIL %d: %s\n", __LINE__, #x); g_bad++; } } while (0)
static std::map<std::string, std::string> set_{{"panel", "true"}, {"animations", "true"}, {"achievement messages", "true"}, {"panel height", "4"}};
static bool key_, guest_, free_, other_, game_esc_;        // the mouse is free; another mod's window is open; the game acted on Esc
static std::vector<std::string> toasts_; static int bought_ = -1, ups_kind_; static float scale_ = 1;
static const char *why_, *key_name_ = "F7";                 // why the rules do not work, null: they do; the key that opens the panel
namespace mm {
const MLApi* ml; bool g_off; std::recursive_mutex g_lock; Store g_store; std::string g_me = "1", g_name = "Tess";
static View view_;
void fault(const char* w, unsigned long) { printf("FAIL: fault in %s\n", w); g_bad++; g_off = true; }
bool yes(const char* s, bool o) { const auto i = set_.find(s); return i == set_.end() ? o : i->second == "true"; }
bool is_guest() { return guest_; } void act(Act) {} void changed() {} void forget_board(const std::string&) {}
bool can(const char** w) { if (w) *w = why_ ? why_ : ""; return !why_; } bool upgrades_available(const char** w) { return can(w); } void upgrades_buy(int k) { bought_ = k; }
std::vector<UpgradeLine> upgrades_list() { std::vector<UpgradeLine> v;
    if (ups_kind_) { for (int i = 0; i < kUps; i++) { UpgradeLine u; u.name = TrOf(up_kind((Up)i).name); u.level = ups_kind_ == 3 ? 10 : 9; u.used = 9; u.effect = up_effect((Up)i, u.used); u.fits = true; u.here = "88888 to 133332 km/h"; if (u.level < 10) { u.next = up_effect((Up)i, 10); u.price = u.left = up_kind((Up)i).price[9]; u.can_buy = ups_kind_ == 1; if (!u.can_buy) u.why = i % 2 ? Tr("A delivery is on its way: wait until it is paid") : Tr("The record of what you bought cannot be read"); } v.push_back(u); } return v; }
    for (int i = 0; i < kUps; i++) { UpgradeLine u; u.name = TrOf(up_kind((Up)i).name); u.level = i % 4; u.used = std::min(u.level, 2); u.effect = up_effect((Up)i, u.used); u.next = up_effect((Up)i, u.level + 1); u.price = u.left = up_kind((Up)i).price[u.level]; u.can_buy = i != 3; if (i == 3) u.why = form(Tr("%s needed"), "$33,000"); u.fits = i != 4; if (!i) u.here = "481 to 529 kW"; v.push_back(u); } return v; }
bool lock_available(const char** w) { return can(w); } bool pay_available(const char** w) { return can(w); } bool respawn_available(const char** w) { return can(w); } double respawn_next() { return 88888888; }
void fill_view(View& v, bool) { v = view_; v.guest = guest_; }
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
static Row row(const char* id, const char* name, double m, double t) { Row r; r.id = id; r.name = name; r.money = m; r.tonnes = t; r.loads = 9; r.best = m / 5; r.ores["blue_ore_2"] = {m * 0.8, t * 0.6}; r.ores["dirt"] = {m * 0.2, t * 0.4}; return r; }
#include "layout_tests.inc"
int main(int argc, char** argv) {
    for (int i = 1; i < argc; i++) if (!strncmp(argv[i], "lang=", 5)) { t7lang::Use(argv[i] + 5); CHECK(t7lang::g_shelf[0].now && t7lang::g_shelf[0].now->code == std::string(argv[i] + 5)); } else g_shots = argv[i];
    printf("   in %s\n", t7lang::g_code); static std::string g_named; if (g_shots && *t7lang::g_code != 'e') { g_named = std::string(g_shots) + "\\" + t7lang::g_code; CreateDirectoryA(g_named.c_str(), nullptr); g_shots = g_named.c_str(); }
    static MLApi api = {}; api.version = 5; ml = &api;
    ImGuiContext* ctx = ImGui::CreateContext();
    auto& io = ImGui::GetIO(); io.DisplaySize = {760, 1000}; io.IniFilename = nullptr; io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
    // the game's own fonts, as it puts them together: with narrower ones these tests passed where the game had texts over each other
    if (!testfonts::Add(FONTS, 17)) { puts("the game's fonts are not there"); return 1; }
    static ImFont* fonts[5]; for (int i = 0; i < 5; i++) fonts[i] = io.Fonts->Fonts[std::array{1, 2, 0, 3, 4}[i]];
    for (ImFont* f : fonts) if (!f) { puts("the fonts are not there: no pages drawn"); return 0; }
    auto& st = ImGui::GetStyle(); st.WindowRounding = 0; st.WindowBorderSize = 0; st.ItemSpacing = {6, 5}; st.Colors[ImGuiCol_WindowBg] = {0, 0, 0, 0}; st.Colors[ImGuiCol_Text] = ImGui::ColorConvertU32ToFloat4(paper::kInk);
    static ImGuiContext* c_ = ctx;
    api.ImGui = [](MLImGui* g) { ImGuiMemAllocFunc a; ImGuiMemFreeFunc f; void* u; ImGui::GetAllocatorFunctions(&a, &f, &u); *g = {}; g->context = c_; g->alloc = (decltype(g->alloc))a; g->free = (decltype(g->free))f; g->user = u; g->font_bold = fonts[0]; g->font_black = fonts[1]; g->font_regular = fonts[2]; g->font_mono = fonts[3]; g->font_mono_bold = fonts[4]; g->scale = scale_; return 1; };
    api.KeyPressed = [](const char*, const char*) { return (int)std::exchange(key_, false); };
    api.KeyName = [](const char*, const char*, char* o, int n) { snprintf(o, n, "%s", key_name_); return 1; };
    api.Setting = [](const char*, const char* s, char* o, int n) { const auto i = set_.find(s); snprintf(o, n, "%s", i == set_.end() ? "" : i->second.c_str()); return (int)(i != set_.end()); };
    api.SetSetting = [](const char*, const char* s, const char* v) { set_[s] = v; return 1; };
    api.Toast = [](const char* t) { toasts_.push_back(t); }; api.Log = [](const char*, const char*, ...) {}; api.FreeMouse = [](const char*, int on) { free_ = on != 0; };

    View& v = view_; v.ready = true; v.me = "1"; v.pay = true; v.now.uid = "u"; v.now.map = "Stonefall Canyon"; v.now.rows = {row("1", "Tess", 48210, 96), row("2", "Ann", 61874, 131), row("3", "Bo Lindqvist", 9120, 22)}; v.online = v.modded = {"1", "2", "3"}; v.ores = {"Azurite", "Ironstone"}; v.overall = v.now.rows; std::swap(v.overall[0], v.overall[1]); v.profiles["1"].id = "1"; v.profiles["1"].name = "Tess"; v.profiles["1"].money = 48210; v.profiles["1"].deeds.told = 1;
    for (int i = 0; i < 5; i++) frame();
    shot("01_small");
    key_ = true; shot("02_this_game");
    // the mouse beside the open sheet, and Esc: it closes the sheet, and only then the game hears it
    frame(700, 950); frame(700, 950); CHECK(g_open && free_ && io.WantCaptureMouse);
    esc(); CHECK(!g_open && !free_ && !io.WantCaptureMouse && !game_esc_); esc(); CHECK(game_esc_);
    // the button OPEN of the window t7 mods: opens this one on the page with the host's rules, and never closes it
    g_page = Page::Records; panel_ask(); frame(); frame(); CHECK(g_open && free_ && g_page == Page::Now); panel_ask(); frame(); frame(); CHECK(g_open); esc(); CHECK(!g_open && !free_);
    key_ = true; other_ = true; frame(); esc(); CHECK(!other_ && g_open && !game_esc_); esc(); CHECK(!g_open && !game_esc_); key_ = true; frame();
    g_page = Page::Contest; turn(); shot("14_contest"); g_page = Page::Records; turn(); shot("15_records"); g_earlier = true; turn(); shot("16_earlier"); g_earlier = false;
    g_who = "1"; g_card = 1; g_badge = award_index("wins"); turn(); shot("17_badges"); g_who.clear();
    // the modded vehicles: free, to be bought, clicked, and as a guest
    g_page = Page::Now; turn(); shot("20_vehicles_free"); view_.lock = true; shot("21_vehicles_buy"); view_.prices = {75000, 30000, 0}; shot("22_attachments_free");
    set_.erase("buy modded vehicles"); for (float y = 150; y < 990 && !set_.count("buy modded vehicles"); y += 7) { frame(100, y); frame(100, y, true); frame(100, y); if (!g_who.empty() || g_page != Page::Now) { g_who.clear(); g_page = Page::Now; turn(); frame(); } }
    CHECK(set_["buy modded vehicles"] == "false");
    guest_ = view_.guest = true; shot("23_guest_lock"); guest_ = view_.guest = view_.lock = false;
    { auto& w = v.profiles["1"].awards; w["clean"] = {1, {1766000600}}; w["jobs"] = {2, {1766000600, 1766000700}}; g_who = "1"; g_page = Page::Records; g_card = 1; g_badge = award_index("tidy"); turn(); shot("27_badge_that_went"); g_badge = award_index("clean"); shot("28_badge_kept"); g_badge = award_index("jobs"); shot("29_job_badge_kept"); g_who.clear(); }
    // upgrades: the page, as a guest, a click that buys one, and the card's boxes
    set_["upgrades"] = "true"; view_.ups_highest = 10; { auto& p = view_.profiles["1"]; p.ups_known = true; for (int i = 0; i < 8; i++) p.ups[i] = i; }
    g_page = Page::Upgrades; turn(); shot("30_upgrades"); guest_ = view_.guest = true; shot("31_upgrades_guest"); guest_ = view_.guest = false;
    for (float y = 150; y < 990 && bought_ < 0; y += 7) { frame(100, y); frame(100, y, true); frame(100, y); if (!g_who.empty() || g_page != Page::Upgrades) { g_who.clear(); g_page = Page::Upgrades; turn(); frame(); } }
    CHECK(bought_ >= 0);
    g_who = "1"; g_card = 0; turn(); shot("32_card_upgrades"); view_.ups_highest = 3; shot("33_card_upgrades_rest"); g_who.clear();
    // a full card, the hours, a rival, a contest that runs, and the slip with what hangs under it
    { auto& p = view_.profiles["1"]; p.hours = 212; p.moved = 5200; p.account = 91250; p.best_game = 48210; p.best_sale = 9642; p.wins = 4; p.cheers = 11; p.games = 6; p.loads = 44; p.driving = "BelAZ 75710"; p.here[(int)Job::Haul] = 5200; p.here[(int)Job::Dig] = 900; p.work.mud = {5400, 310, 7, 3, 4500}; p.here_mud = {840, 0, 0, 1, 1500};
      for (int i = 0; i < 6; i++) { Machine m; m.name = "m" + std::to_string(i); m.shown = std::pair<const char*, const char*>(i % 2 ? "MJ WP25" : "Kenworth W900 with a long name", "").first; m.hours = 80 - 13 * i; m.tonnes = 900 - 100 * i; m.recoveries = i; m.type = i; p.machines.push_back(m); }
      for (int j = 0; j < kJobs; j++) p.work.all[j] = {(double)(kJobs - j) * 9000, 120, 4000};
      view_.profiles["2"] = p; view_.profiles["2"].id = "2"; view_.profiles["2"].name = "Ann"; view_.profiles["2"].hours = 90; view_.doing = Job::Haul; }
    view_.ups_highest = 10; g_who = "1"; g_page = Page::Now;
    for (auto [side, name] : {std::pair{0, "34_card"}, {2, "35_card_loads"}, {3, "36_card_hours"}, {4, "37_card_machines"}}) { g_card = side; turn(); shot(name); }
    g_who = "2"; g_card = 2; turn(); shot("38_rival"); g_card = 0; turn(); shot("39_rival_card"); g_who.clear();
    { auto& p = view_.profiles["1"]; p.awards["wins"] = {1, {1766000600}}; Contest& c = view_.contest; c.id = 1; c.minutes = 10; c.left = 272; c.by = "1"; c.rows = {row("1", "Tess", 9210, 12), row("2", "Ann", 7874, 10), row("3", "Bo Lindqvist", 910, 2)}; }
    g_page = Page::Contest; turn(); shot("40_contest_runs"); view_.contest.left = 41; view_.now.rows[0].money += 9000; view_.now.rows[0].ores["blue_ore_2"].value += 9000; g_page = Page::Now; turn(); shot("41_sold", 20); key_ = true; shot("42_small_all", 45);
    badge_pop({{award_index("wins"), 2}}, false); shot("43_badge_earned", 40); g_pops.clear(); badge_pop({{0, 1}, {1, 1}}, true); shot("44_first_badges", 40); g_pops.clear();
    io.DisplaySize = {1280, 720}; scale_ = 0.8f; view_.contest = {}; key_ = true; turn(); g_page = Page::Upgrades; turn(); shot("45_upgrades_720p");      // higher than the screen: it scrolls
    {   // the boxes with figures and the line above your best game: no text lies over another or leaves its box, from small sums to huge ones, at each size of screen
        const View was = view_; view_.contest = {}; view_.now.rows = {row("1", "Tess", 100, 1)}; g_store.boards.clear();
        for (auto [w, h, s] : {std::tuple{1280.f, 720.f, 0.8f}, {1920.f, 1080.f, 1.f}, {2560.f, 1440.f, 1.25f}, {3840.f, 2160.f, 2.f}, {1280.f, 720.f, 0.67f}})
            for (double sum : {7.0, 48210.0, 9876543.0, 88888888888.0}) for (int side : {-1, 0, 2}) {
                io.DisplaySize = {w, h}; scale_ = s; auto& p = view_.profiles["1"]; p.money = p.account = p.best_game = p.best_sale = sum; p.wins = p.cheers = p.games = (int)std::min(sum, 99999.0); p.loads = 3; view_.overall = {row("1", "Tess", sum, sum / 90)}; if (sum > 1e9) view_.overall[0].ores.clear(), view_.now.rows[0].ores.clear();
                view_.now.rows[0].money = side < 0 && sum > 100 ? sum * 2 : sum; view_.best_before = sum > 100 ? sum * (side < 0 ? 1 : 3) : 9; g_page = Page::Now; if (side < 0) g_who.clear(); else { g_who = "1"; g_card = side; }
                if (!g_open) key_ = true; turn(); g_view_at = 0; for (int i = 0; i < 60; i++) { words::seen.clear(); words::on = i == 59; frame(); } words::on = false; CHECK(g_open && !words::seen.empty());
                for (size_t i = 0; i < words::seen.size(); i++) for (size_t j = 0; j < i; j++) { const auto &a = words::seen[i], &b = words::seen[j];
                    if (a.dl == b.dl && std::min(a.ink.z, b.ink.z) - std::max(a.ink.x, b.ink.x) > 0 && std::min(a.ink.w, b.ink.w) - std::max(a.ink.y, b.ink.y) > 0) { if (g_bad++ < 20) printf("FAIL: \"%s\" lies over \"%s\" at %.0f x %.0f, %.0f\n", a.t.c_str(), b.t.c_str(), w, h, sum); } }
            }
        view_ = was; g_who.clear(); io.DisplaySize = {1280, 720}; scale_ = 0.8f;
    }
    layout_tests();
    if (!g_open) { key_ = true; frame(); frame(); } CHECK(g_open && free_); badge_pop({{0, 1}}, false); panel_close(); CHECK(!g_open && !free_ && g_pops.empty() && !g_ask); key_ = false; frame(); CHECK(!g_open && !free_); key_ = true; frame(); frame(); CHECK(g_open && free_);      // the mod's switch
    for (auto& t : toasts_) CHECK(t.size() < (*t7lang::g_code == 'e' ? 200 : 96));
    printf("   %zu texts with letters of another language\n", g_foreign.size()); CHECK(*t7lang::g_code == 'e' ? g_foreign.empty() : g_foreign.size() > 100);
    printf(g_bad ? "%d FAILED\n" : "ui test passed\n", g_bad);
    return g_bad != 0;
}
