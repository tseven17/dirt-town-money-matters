// Runs the scoreboard's core, and checks the call sites and code the DLL relies on in the real dirttown.exe, mapped as
// data (its startup code never runs). Usage: tests.exe <dirttown.exe>
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <cstring>
#include <fstream>
#include <sstream>
#include "addresses.h"
#include "scores.h"
#include "watch.h"
#include "one_game.h"
#include "plain.h"
#include "read_file.h"
using namespace mm;
static int fails;
#define CHECK(x) do { if (!(x)) { fails++; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)
static bool near_(double a, double b) { return std::fabs(a - b) < 0.01; }
static double money(const Board& b, const char* id) { for (auto& r : b.rows) if (r.id == id) return r.money; return -1; }

static void games() {
    Store s;
    const std::string v1 = "C:/p/saves/valley.save", v2 = "C:/p/saves/valley.2.save";
    Board* a = &start_game(s, v1, "Valley", -1, 100, "a");
    add_sale(*a, "1", "Ann", 1000, 10, 50, 101);
    add_sale(*a, "2", "Bo", 3000, 20, 60, 102);
    CHECK(ranked(*a)[0].name == "Bo");
    // a second Valley game has a board of its own
    Board* b = &start_game(s, v2, "Valley", -1, 200, "b");
    CHECK(b->uid == "b" && b->rows.empty());
    add_sale(*b, "1", "Ann", 500, 5, 10, 201);
    // the first one again: it goes on where it was, less what was sold after the save (tick 55)
    a = &start_game(s, v1, "Valley", 55, 300, "x");
    CHECK(a->uid == "a" && money(*a, "1") == 1000 && money(*a, "2") == 0);
    add_sale(*a, "2", "Bo", 3000, 20, 60, 302);
    a = &start_game(s, v1, "Valley", 60, 303, "x");
    CHECK(a->uid == "a" && money(*a, "2") == 3000);
    // overall counts every map and game
    CHECK(near_(overall_of(s, "1").money, 1500) && near_(overall_of(s, "2").money, 3000));
    // the slot deleted and started over: a new board, the old one stays to look at and in the overall
    Board* c = &start_game(s, v1, "Valley", -1, 400, "c");
    CHECK(c->uid == "c" && c->rows.empty() && s.boards.size() == 3 && find_board(s, "a")->save.empty());
    c = &start_game(s, v1, "Valley", 5, 401, "d");
    CHECK(near_(overall_of(s, "1").money, 1500));
    CHECK(map_from_save(v1) == "1" && map_from_save(v2) == "2" && map_from_save("C:/a.b/saves/workshop-3856605479.save") == "1");
}

static void trucks() {
    Board b;
    add_truck(b, 1000, 10, 1, 1);                        // nobody seen filling it
    CHECK(b.rows.empty() && b.loose_money == 1000);
    add_fed(b, "1", "Ann", 3000, 30); add_fed(b, "2", "Bo", 1000, 10);
    add_truck(b, 2000, 20, 2, 2);
    CHECK(near_(money(b, "1"), 1500) && near_(money(b, "2"), 500) && b.loose_money == 1000);
    CHECK(near_(b.hopper["1"].value, 1500));
    add_truck(b, 2000, 20, 3, 3);
    CHECK(near_(money(b, "1"), 3000) && near_(money(b, "2"), 1000) && b.hopper.empty());
    add_fed(b, "2", "Bo", 400, 4);                       // a bucket on top of what lay there: only its worth is Bo's
    add_truck(b, 2000, 20, 4, 4);
    CHECK(near_(money(b, "2"), 1500) && near_(b.loose_money, 2500));
    double all = b.loose_money; for (auto& r : b.rows) all += r.money;
    CHECK(near_(all, 7000));                             // never more or less than was sold
    add_truck(b, NAN, 1, 5, 5); add_sale(b, "1", "Ann", INFINITY, 1, 5, 5); add_sale(b, "1", "Ann", -5, 1, 5, 5);
    CHECK(near_(money(b, "1"), 3000));
    add_sale(b, "n:Cy", "Cy", 70, 1, 6, 6); add_fed(b, "n:Cy", "Cy", 5, 1);
    rename_id(b, "n:Cy", "3");
    CHECK(money(b, "3") == 70 && money(b, "n:Cy") == -1 && b.hopper.count("3") && b.sales.back().id == "3");
}

static void text() {
    Store s;
    Board& b = start_game(s, "C:/p/saves/valley.save", "Val\tley%", -1, 5, "u1");
    add_sale(b, "1", "A\nnn %41 \xC3\xA9", 12.5, 1.25, 7, 8);
    add_fed(b, "1", "", 9, 2);
    Profile p; p.id = "2"; p.name = "Bo"; p.money = 90000; p.tonnes = 4; p.hours = 3; p.machines = {{"dozer", 2, 5, 1}};
    s.profiles["2"] = p;
    Store t;
    CHECK(read_store(write_store(s), t) && t.boards.size() == 1 && t.boards[0].save == b.save && t.boards[0].map == "Valley%");
    CHECK(t.boards[0].rows[0].name == "Ann %41 \xC3\xA9" && t.boards[0].rows[0].money == 12.5 && t.boards[0].sales[0].tick == 7);
    CHECK(t.boards[0].hopper["1"].value == 9 && t.profiles["2"].machines[0].hours == 2);
    CHECK(near_(overall_of(t, "2").money, 90000));       // a friend's own count, solo included
    // what goes to other players names no path of yours
    std::string m = write_message(&b, {&p});
    CHECK(m.find("saves") == std::string::npos && read_message(m, t) && t.boards[0].save.empty() && t.profiles.size() == 1);
    CHECK(!read_message("", t) && !read_message("junk", t) && !read_message(m.substr(0, m.size() - 3), t));
    for (size_t i = 0; i < m.size(); i++) { std::string x = m; x[i] = (char)(x[i] ^ 0x15); read_message(x, t); }
    CHECK(read_message("MoneyMatters 1\nB\tq\t\tV\t\t1\t1\t1\tnan\t-5\nR\t1\tA\tinf\t1e99\n", t) && t.boards[0].rows[0].money == 0);
    // a host's board replaces the last one it sent, never one of yours
    Store g; Board h; h.uid = "h"; h.rows = {{"1", "Ann", 5, 1}};
    CHECK(take_host_board(g, h, "Bo") && (h.rows[0].money = 9, take_host_board(g, h, "Bo")) && g.boards.size() == 1 && g.boards[0].rows[0].money == 9);
    g.boards[0].kind = Kind::Mine;
    CHECK(!take_host_board(g, h, "Bo"));
    // a row from before the Steam id was known counts for the same player
    Store n; Board& nb = start_game(n, "s", "V", -1, 1, "n1");
    add_sale(nb, "n:Bo", "Bo", 10, 1, 1, 1); n.profiles["2"] = p; n.profiles["2"].money = 0;
    CHECK(overall(n).size() == 1 && overall(n)[0].id == "2" && overall(n)[0].money == 10);
    CHECK(money_text(0) == "$0" && money_text(999.6) == "$1,000" && money_text(1234567) == "$1,234,567" && pretty("cat_d8l") == "Cat D8l");
}

static void names() {
    CHECK(std::string(title_of(0).name) == "Greenhorn" && std::string(title_of(166).name) == "Foreman" && title_of(166).to == 200 && !title_of(5000).next);
    CHECK(map_label("rakaia_gorge", "x/a.3.save") == "Rakaia Gorge (save 3)");
}

static void ores() {
    Board b;
    add_fed(b, "1", "Ann", 3000, 5, {{"blue_ore_2", {3000, 5}}});
    add_fed(b, "2", "Bo", 1000, 6, {{"rusty_ore", {990, 5}}, {"dirt", {10, 1}}});
    auto made = add_truck(b, 4000, 11, 5, 5, {{"blue_ore_2", {3000, 5}}, {"rusty_ore", {990, 5}}, {"dirt", {10, 1}}});
    CHECK(made.size() == 2 && near_(b.rows[0].ores["blue_ore_2"].tonnes, 5) && near_(b.rows[1].ores["rusty_ore"].value, 990) && b.loose_ores.empty());
    CHECK(b.rows[0].loads == 1 && near_(b.rows[0].best, 3000) && ore_lines(ores_of(b))[0].name == "Azurite");
    add_truck(b, 200, 1, 6, 6, {{"rusty_ore", {200, 1}}});                    // nobody's
    CHECK(near_(b.loose_ores["rusty_ore"].tonnes, 1));
    // a guest's sale has no ores until its own game says so, and only once
    add_sale(b, "2", "Bo", 600, 1, 7, 7);
    Sale told{0, "2", 600.001, 1, {{"blue_ore_2", {600, 1}}}};
    CHECK(name_ores(b, told) && !name_ores(b, told) && near_(b.rows[1].ores["blue_ore_2"].tonnes, 1));
    // text, and taken back by a load
    Store s; b.uid = "u"; b.save = "sv"; s.boards.push_back(b);
    Store t;
    CHECK(read_store(write_store(s), t) && near_(t.boards[0].rows[1].ores["blue_ore_2"].value, 600) && t.boards[0].rows[1].loads == 2 && near_(t.boards[0].sales[0].ores["blue_ore_2"].tonnes, 5));
    Board& u = start_game(t, "sv", "V", 5, 9, "x");
    CHECK(!u.rows[1].ores.count("blue_ore_2") && u.rows[1].loads == 1 && near_(u.rows[1].best, 1000) && u.loose_ores.empty());
    // a line of the game's sale: the four bytes after the material's number are leftovers (the bug that lost most ores in 1.0)
    alignas(8) unsigned char raw[16]; memset(raw, 0xCD, 16); raw[0] = 9; raw[1] = raw[2] = raw[3] = 0; const double tn = 24.41; memcpy(raw + 8, &tn, 8);
    const SalePart part = *(const SalePart*)raw;
    CHECK(part.material == 9 && part.tonnes == 24.41);
    { Store v1, v2; v1.version = kSpeaks; CHECK(read_message(write_message(nullptr, {}, &v1), v2) && v2.version == kSpeaks && read_message("MoneyMatters 1\n", v2) && v2.version == 0); }
    // contests
    Contest c; c.id = 7; c.minutes = 10; c.left = 600; c.goal = Goal::Ore; c.ore = "Azurite";
    for (auto& m : made) score(c, m);
    score(c, told, true);
    CHECK(standings(c)[0].id == "1" && near_(standings(c)[0].money, 5) && near_(standings(c)[1].money, 1));
    c.goal = Goal::Load; c.rows.clear(); score(c, made[0]); score(c, made[1]); score(c, told, true); score(c, {0, "2", 9000, 1});
    CHECK(standings(c)[0].id == "2" && near_(standings(c)[0].money, 9000));
    c.left = 0; score(c, {0, "2", 99999, 1}); CHECK(near_(standings(c)[0].money, 9000));
    // what goes over the wire
    Store more; more.contest = c; more.own = {told}; more.acts = {{'c', "1", "An\tn", "2", "Bo", "", 1, 0}};
    const std::string m = write_message(nullptr, {}, &more);
    CHECK(read_message(m, t) && t.contest.id == 7 && t.contest.goal == Goal::Load && t.contest.rows.size() == 2 && t.own.size() == 1 && near_(t.own[0].ores["blue_ore_2"].tonnes, 1) && t.acts.size() == 1 && t.acts[0].n == 1);
    for (size_t i = 0; i < m.size(); i++) for (int k : {0x15, 0x03, 0x39}) { std::string x = m; x[i] = (char)(x[i] ^ k); read_message(x, t); }
}

static void second_review() {
    // a guest counted by itself, later the host's own board comes for the same time: the host's money stands once, the guest's stays
    Store g; Board h; h.uid = "h"; h.created = 1; h.last = 100; h.rows = {{"2", "Bo", 1000, 5}}; take_host_board(g, h, "Bo", "2");
    Board y; y.uid = "y"; y.kind = Kind::Seen; y.host_id = "2"; y.created = 10; y.last = 50; y.rows = {{"2", "Bo", 1000, 5}, {"1", "Ann", 300, 1}}; g.boards.push_back(y);
    CHECK(near_(overall_of(g, "2").money, 1000) && near_(overall_of(g, "1").money, 300) && stands_twice(g, y));
    g.boards[0].rows.push_back({"1", "Ann", 300, 1}); CHECK(near_(overall_of(g, "1").money, 300)); g.boards[0].rows[1].money = 100; CHECK(near_(overall_of(g, "1").money, 400));      // named there too: once
    g.boards[1].last = 200; CHECK(near_(overall_of(g, "2").money, 2000));                    // another time
    // a message that would be too long to be read is cut to what matters
    Board big; big.uid = "b"; for (int i = 0; i < 256; i++) { Row r{"7656119800000" + std::to_string(1000 + i), std::string(60, 'x'), 1000.0 + i, 1}; for (int k = 0; k < 12; k++) r.ores["some_kind_of_ore_" + std::to_string(k)] = {1, 1}; big.rows.push_back(r); }
    Profile p; p.id = "1"; p.name = "Ann"; for (int i = 0; i < 40; i++) p.machines.push_back({std::string(190, '%'), 1, 1, 1});
    Store more, r; more.pay = {"g", true, {{"1", 5}}};
    CHECK(write_message(&big, {&p, &p, &p}, &more).size() > 127 * 1024);
    for (size_t most : {127 * 1024, 60 * 1024, 20 * 1024}) {
        const std::string t = fit_message(&big, {&p}, &more, most);
        CHECK(t.size() <= most && read_message(t, r) && r.boards.size() == 1 && r.boards[0].rows[0].money == 1255 && r.pay.on && r.profiles["1"].name == "Ann");
    }
}
static void after_review() {
    // the game writes a new game's save over an older one: the board goes with it, the older one is history
    Store s, u;
    Board* a = &start_game(s, "v", "Valley", -1, 100, "a");
    add_sale(*a, "1", "Ann", 20000, 10, 9000, 101);
    u = s;
    Store t;
    Board& nb = start_game(s, "", "Valley", -1, 200, "b"); take_slot(s, nb, "v"); add_sale(nb, "1", "Ann", 5, 1, 10, 201);
    CHECK(read_store(write_store(s), t) && t.boards.size() == 2 && t.boards[0].save.empty() && t.boards[1].save == "v");
    CHECK(start_game(t, "v", "Valley", 300, 300, "c").uid == "b" && near_(overall_of(t, "1").money, 20005));
    CHECK(start_game(u, "v", "Valley", 9500, 300, "c").uid == "a" && u.boards.size() == 1);        // left before it was written: the older board goes on
    // a load takes back what went into the hopper after the save
    add_fed(u.boards[0], "1", "Ann", 5, 5); u.boards[0].fed = 9600;
    CHECK(start_game(u, "v", "Valley", 9500, 300, "c").hopper.empty());
    // nobody gets more ore than was sold
    Board o; add_sale(o, "2", "Bo", 600, 1, 1, 1);
    Sale lie{0, "2", 600, 1, {{"blue_ore_2", {6e8, 999999}}}};
    CHECK(name_ores(o, lie) && lie.ores["blue_ore_2"].tonnes <= 1.001 && lie.ores["blue_ore_2"].value <= 600.1);
    // only the host a board came from can change it
    Store g; Board h; h.uid = "h"; h.rows = {{"1", "Ann", 5, 1}};
    CHECK(take_host_board(g, h, "Bo", "2") && !take_host_board(g, h, "Cy", "3") && take_host_board(g, h, "Bo", "2"));
    { Store f; Board x; x.uid = "x"; x.rows = {{"1", "Ann", 500, 1}}; take_host_board(f, x, "Bo", "2");
      Board y; y.uid = "y"; y.kind = Kind::Seen; y.save = "x"; y.rows = {{"1", "Ann", 100, 1}}; f.boards.push_back(y);
      Store f2; CHECK(read_store(write_store(f), f2) && take_host_board(f2, x, "Bo", "2") && f2.boards.size() == 1 && overall(f2)[0].money == 500); }
    // many boards and cards of others never push out your own
    for (int i = 0; i < 900; i++) { h.uid = "h" + std::to_string(i); h.last = i; take_host_board(g, h, "Bo", "2"); g.profiles["0" + std::to_string(i)].seen = i; }
    g.profiles["9me"].id = "9me"; start_game(g, "s", "V", -1, 1, "mine");
    { Store k = g; trim_store(k, "9me", "h0"); CHECK(find_board(k, "h0") && k.boards.size() == 401); }       // the one in use stays
    trim_store(g, "9me");
    CHECK(find_board(g, "mine") && g.boards.size() == 401 && g.profiles.size() == 400 && g.profiles.count("9me") && find_board(g, "h899") && !find_board(g, "h1"));
    // ore that never arrived, as versions before 2.0 counted it
    Store q; Board* w = &start_game(q, "v", "Valley", -1, 1, "w");
    add_sale(*w, "n:Bo", "Bo", 5, 1, 1, 1); rename_id(*w, "n:Bo", "2");
    {   // 1.x's figures of ore that never arrived stay in the file, also the oldest of them, and go nowhere else
        Row& r = w->rows[0]; r.tips = 1; r.dumps = 2; r.lost = 18; r.lost_worth = 9600; r.ways = 3;
        const std::string f = write_store(q); CHECK(read_store(f, t) && t.boards[0].rows[0].tips == 1 && t.boards[0].rows[0].dumps == 2 && near_(t.boards[0].rows[0].lost, 18) && t.boards[0].rows[0].ways == 3 && write_store(t) == f);
        std::string old = f; const size_t at = old.find("\nR"), end = old.find('\n', at + 1), tab = old.rfind('\t', end); old.erase(tab, end - tab);      // as 1.3 wrote it
        CHECK(read_store(old, t) && t.boards[0].rows[0].tips == 1 && t.boards[0].rows[0].ways == 0);
    }
    // long save paths, letters cut whole, a message of nothing but line ends
    Store p; start_game(p, std::string(600, 'x'), "V", -1, 1, "p").loose_money = 5;
    CHECK(read_store(write_store(p), t) && t.boards[0].save.size() == 600);
    CHECK(clip("a\xC3\xA9", 2) == "a" && clip("abc", 3) == "abc" && read_message("MoneyMatters 1\n" + std::string(100000, '\n'), t));
}

static uint32_t rel(const uint8_t* g, uint32_t site) { int32_t r; memcpy(&r, g + site + 1, 4); return site + 5 + r; }
#include "lock_tests.inc"
#include "account_tests.inc"
#include "upgrade_tests.inc"
#include "respawn_tests.inc"
#include "pay_tests.inc"
#ifdef T7_STAGING5
#include "staging5_tests.inc"
#else
static void exe(const char* path) {
    auto g = (const uint8_t*)LoadLibraryExA(path, nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!g) { fails++; printf("cannot map the exe (%lu)\n", GetLastError()); return; }
    using namespace rva;
    for (auto [site, target] : {std::pair{kSellPoint, kBookSale}, {kSellTruck, kBookSale}, {kPeerSaleCall, kPeerSale}, {kNetCalls[0], kNetPass}, {kNetCalls[1], kNetPass}})
        if (g[site] != 0xE8 || rel(g, site) != target) { fails++; printf("FAIL call %X\n", site); }
    auto has = [&](uint32_t at, std::initializer_list<int> want) {
        int i = 0;
        for (int c : want) if (g[at + i++] != (uint8_t)c) { fails++; printf("FAIL bytes at %X\n", at); return; }
    };
    has(0x10C9974, {0x4C, 0x8B, 0x82, 0xC8, 0x5D, 0, 0});            // the slot's path at site+0x5DC0
    int volumes = 0;                                     // the selling check asks for a load's contents the way we do
    for (uint32_t i = 0xF58830; i < 0xF58830 + 0x600; i++) volumes += g[i] == 0xE8 && rel(g, i) == kLoadVolumes;
    if (!volumes) { fails++; printf("FAIL the selling check\n"); }
    lock_exe(g);
    respawn_exe(g);
    pay_exe(g);
    account_exe(g);
    upgrade_exe(g);
    has(0x1168D0E, {0x41, 0x8B, 0x97, 0xE4, 0x2B, 0, 0});            // the tick it was loaded at
    has(0xFCF2E5, {0x49, 0x8B, 0x96, 0x78, 0x5C, 0, 0});             // the site's title
    has(0xF5716E, {0x48, 0x8B, 0x81, 0x30, 0x63, 1, 0});             // the crew's count
    has(0x1009CE0, {0x48, 0x8B, 0x91, 0x98, 0x59, 1, 0});            // the feeder
    has(0x11D689E, {0x48, 0x8B, 0x81, 0x60, 0x57, 1, 0});            // the machines
    // what both builds have alike, as the game's own code has it: where, which
    static_assert(off::kCellSize == 1 << 5);             // its shl
    for (auto [at, is] : {std::pair{0xF57190u, off::kSaleMoney}, {0xF571E8u, off::kSaleTonnes}, {0x102D123u, off::kCrewSize}, {0x102D149u, off::kCrewName}, {0x3AE684u, off::kCells - 0x108}, {0x3AE677u, 5u}, {0x3AE6B9u, off::kCellSoil}, {0x3AE80Au, off::kCellWide - 0x108}, {0x3AE810u, off::kCellLong - 0x108}})
        if (g[at] != is) { fails++; printf("FAIL %X is %X, not %X\n", at, g[at], is); }
    has(0x1009FC4, {0x48, 0x81, 0xC1, 8, 1, 0, 0}); CHECK(rel(g, 0x1009FCB) == 0x3AE670);          // what those of the soil count from: 0x108 in a load
    {   // the logbook as the game itself counts in it, and how a wheel meets the ground: a plain one, a roller's drum
        using namespace act_at;
        auto disp = [&](uint32_t at, uint32_t want) { if (*(const uint32_t*)(g + at) != want) { fails++; printf("FAIL offset at %X\n", at); } };
        disp(0x11EBB17, kBook); disp(0x11EBB10, kBookRoot); disp(0x11EBD83, kBookCount); disp(0x11EBA82, kBookOn);
        disp(0x11EBACE, kDriven); disp(0x11EBAC1, kSeat); disp(0x11EBB09, kKeys); disp(0x977066, kInputs);
        auto slot = [&](uint32_t table, uint32_t want) { if (*(const uint64_t*)(g + table + kContactSlot) - ((const IMAGE_NT_HEADERS*)(g + ((const IMAGE_DOS_HEADER*)g)->e_lfanew))->OptionalHeader.ImageBase != want) { fails++; printf("FAIL slot %X\n", table); } };
        slot(0x1F3F870, 0x1BE5E80); slot(0x1F43720, 0xCCAD80);
        has(kTranslate, {0x53, 0x48, 0x83, 0xEC, 0x50});
    }
    CHECK(std::fabs(*(const float*)(g + kStepLength) - 1 / 60.f) < 1e-7f);
    has(0xC28CFF - 0xD, {0x80, 0xBD, 0xBC, 0x1B, 0, 0, 0});          // the net pass is the function we read
}
#endif

#include "activity_tests.inc"
#include "award_tests.inc"
#include "review_tests.inc"
static void one_game() {                                 // the scores file is one game's at a time, and free again after it
    const std::wstring p = (std::filesystem::temp_directory_path() / ("mm_test_" + std::to_string(GetCurrentProcessId()) + ".lock")).wstring();
    HANDLE a = nullptr, b = nullptr;
    CHECK(hold_alone(p, a) && a && hold_alone(p, a) && !hold_alone(p, b) && !b);
    CloseHandle(a);
    CHECK(hold_alone(p, b) && b);                        // the empty file stays, only who has it open counts
    CloseHandle(b); DeleteFileW(p.c_str());
    CHECK(hold_alone(L"C:\\no such folder\\x.lock", a = nullptr) && !a);        // no folder: nobody else can have it
}
static void files() {                                    // read_file.h
    const std::wstring p = (std::filesystem::temp_directory_path() / ("mm_test_" + std::to_string(GetCurrentProcessId()) + ".txt")).wstring();
    std::string t = "old";
    CHECK(!read_file(p, t) && GetLastError() == ERROR_FILE_NOT_FOUND && t.empty());
    for (size_t n : {0, 5, 65536, 200001}) {
        std::string s(n, 0);
        for (size_t i = 0; i < n; i++) s[i] = (char)(i * 7);      // every byte, line ends and zeros too
        { std::ofstream f(p.c_str(), std::ios::binary); f << s; }
        CHECK(read_file(p, t) && t == s);
    }
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(read_file(p, t) && t.size() == 200001);        // open in the game, which lets others read
    CHECK(LockFile(h, 100000, 0, 10, 0) && !read_file(p, t) && GetLastError() == ERROR_LOCK_VIOLATION);       // half a file is no file
    CloseHandle(h);
    h = CreateFileW(p.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(!read_file(p, t) && GetLastError() == ERROR_SHARING_VIOLATION);
    CloseHandle(h);
    DeleteFileW(p.c_str());
}
#include "old_files_tests.inc"
#include "rescue_rules.h"
#include "rescue_tests.inc"
static void orders() {                                   // the same order as the library's stable sort, for every length, with many equal ones and a broken number
    unsigned seed = 7; auto next = [&] { return seed = seed * 1103515245 + 12345, (seed >> 16) & 0x7fff; };
    for (int n = 0; n < 300; n++) {
        std::vector<std::pair<std::string, double>> a, b;
        for (int i = 0; i < n; i++) a.push_back({"thing number " + std::to_string(i), (int)(next() % (n % 7 ? 9 : 30000)) - 4.0});
        b = a; largest_first(a, [](auto& e) { return e.second; });
        std::stable_sort(b.begin(), b.end(), [](auto& x, auto& y) { return x.second > y.second; });
        CHECK(a == b);
    }
    std::vector<double> v = {1, NAN, -2, 5, NAN}; largest_first(v, [](double d) { return d; });
    CHECK(v.size() == 5 && v[0] == 5 && v[1] == 1 && v[2] != v[2] && v[3] != v[3] && v[4] == -2);
    std::vector<Badge> w(5); w[0].step = 1; w[0].when = 90; w[1].step = 3; w[1].when = 10; w[2].step = 3; w[2].when = 20; w[3].step = 0; w[4].step = 3; w[4].when = 20;
    for (int i = 0; i < 5; i++) { w[i].figure = i; for (size_t k = 0; k < award_kinds().size(); k++) if (award_kinds()[k].steps() == 3) { w[i].kind = (int)k; break; } }
    w = best_first(w); CHECK(w.size() == 4 && w[0].figure == 2 && w[1].figure == 4 && w[2].figure == 1 && w[3].figure == 0);
}
static void all() {
    orders(); games(); trucks(); text(); names(); old_files(); ores(); after_review(); second_review(); lock_rules(); upgrade_rules(); respawn_rules(); pay_rules(); activity(); awards(); review_tests();
    { Store a, b; a.upgrades = 10; CHECK(read_message(write_message(nullptr, {}, &a), b) && b.upgrades == 10); a.upgrades = 0; CHECK(read_message(write_message(nullptr, {}, &a), b) && b.upgrades == 0); }
    {   // the price of a modded vehicle; a host before 2.0 says none
        Store a, b; a.lock = true; a.price = 40000; CHECK(read_message(write_message(nullptr, {}, &a), b) && b.lock && b.price == 40000 && b.trailer == 0);
        a.trailer = 7; a.tool = 5; CHECK(read_message(write_message(nullptr, {}, &a), b) && b.trailer == 7 && b.tool == 5 && read_message("MoneyMatters 1\nV\t1\t9\n", b) && b.price == 9 && b.trailer < 0 && b.tool < 0);
        a.price = 0; CHECK(read_message(write_message(nullptr, {}, &a), b) && b.price == 0 && read_message("MoneyMatters 1\nV\t1\nU\t10\n", b) && b.lock && b.price < 0 && b.upgrades == 10); }
}
int main(int argc, char** argv) {
    all(); one_game(); files(); rescues();
    // the game or another of its mods can set a language that writes 1,5: the files and messages stay the same (plain.h)
    char t[16];
    CHECK(setlocale(LC_ALL, "de-DE"));
    snprintf(t, sizeof t, "%.1f", 1.5); CHECK(!strcmp(t, "1,5"));
    all();
    setlocale(LC_ALL, "C");
    if (argc > 1) exe(argv[1]);
    printf(fails ? "%d check(s) failed\n" : "all tests passed\n", fails);
    return fails != 0;
}
