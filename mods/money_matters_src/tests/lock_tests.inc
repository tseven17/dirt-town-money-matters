// The purchase lock. In tests.cpp: #include "lock_tests.inc" above main, lock_rules(); next to the other groups, and
// lock_exe(g); at the end of exe().
#include "../core/lock_rules.cpp"
#include "../game/lock.h"

static double priced(double t, double kw, bool cut = false, bool grade = false, bool bed = false) { return lock_price({t, kw, kw > 0, cut, grade, bed}); }
static void lock_rules() {
    CHECK(priced(26, 447, true, true) == 130000 && priced(1.2, 20, true) == 8000 && priced(50, 1000, true, false, true) == 230000);
    CHECK(priced(10, 150) == 37000 && priced(3, 0) == 8000 && priced(20, 0) == 21000 && priced(1e300, 1e300) == 1e8);
    Stats s;
    CHECK(item_stats("# a dozer\r\n[[body]]\r\nname = \"mass = 9\"\r\nmass = 20_000 # kg\r\nshape = [\r\n  [1, 2], # ]\r\n  [3, 4],\r\n]\r\n"
                     "[[body]]\nmass = 6000.0\ncut = { width = 3 }\n[[engine]]\npower = 447e3\n[[track_pair]]\nx = 1\n[[grade_hold]]\n", s));
    CHECK(near_(s.tonnes, 26) && near_(s.kw, 447) && s.cut && s.grade && s.tracked && !s.bed && lock_tagline(s) == "26 t, 447 kW, tracked, digs, grade hold");
    CHECK(item_stats("[[body]]\nmass = 3000\ncut = false\n[[container]]\n", s) && !s.cut && lock_tagline(s) == "3 t, no engine, bed");
    CHECK(item_stats("[[body]]\nmass = 9000\n[road_drive]\nengine_torque = 1000\nrated_rpm = 2000\n", s) && std::fabs(s.kw - 167.55) < 0.1);
    CHECK(!item_stats("", s) && !item_stats("[[body]]\nmass = \"heavy\"\n", s) && !item_stats("[other]\nmass = 5\n", s));
    for (const char* bad : {"[", "[[body]]\nmass", "[[body]]\nmass = [", "a = \"\"\"", "a = \"\\", "a = '", "= = =\n]"}) item_stats(bad, s);

    auto v = items_of("format = 2\nid = \"pack\"\n[[item]]\nid = \"a\"\nfile = \"a.toml\"\n[[item]]\nid = 'b'\nfile = 'sub/b.toml'\n"
                      "[[item]]\nid = \"c\"\nfile = \"../c.toml\"\n[[item]]\nid = \"d\"\nfile = \"C:/d.toml\"\n[other]\nid = \"e\"\n");
    CHECK(v.size() == 2 && v[0].id == "a" && v[1].file == "sub/b.toml");

    std::string r = add_unlocks("", {"a"}, true); r = add_unlocks(r, {"b"}, false);
    CHECK(read_unlocks(r) == (std::set<std::string>{"a", "b"}) && add_unlocks(r, {"a"}, false) == r);
    {   // paid for good once the game has written the account; else gone with the next start
        std::vector<std::string> gone;
        const std::string same = settle_unlocks(r, false, false, gone);
        CHECK(gone.empty() && same == r && read_unlocks(same).size() == 2 && same.ends_with("\na # unsaved 1\nb\n") && settle_unlocks(r, true, false, gone).ends_with("\na\nb\n"));
        CHECK(read_unlocks(settle_unlocks(r, false, true, gone)) == (std::set<std::string>{"b"}) && gone.size() == 1 && gone[0] == "a"); gone.clear();
        CHECK(settle_unlocks("x # mine\ny", false, true, gone) == "x # mine\ny" && gone.empty() && settle_unlocks("", false, true, gone).empty());
    }
    {   // a file that cannot be written is tried again, with all that was to go in
        std::vector<std::string> gone; Unlocks u; std::string file = "old # unsaved 1\n"; u.begin(true); CHECK(!u.idle());
        std::string t = u.next(file, true, gone); CHECK(gone.size() == 1 && !u.idle() && !u.waiting && u.known); gone.clear();          // held
        t = u.next(file, true, gone); CHECK(gone.size() == 1 && read_unlocks(t).empty()); u.written(file = t); CHECK(u.idle());         // the next try still takes it back
        u.unsaved = {"a"}; u.written(file = u.next(file, true, gone)); CHECK(u.waiting && file.ends_with("\na # unsaved 1\n"));
        CHECK(u.account()); u.next(file, true, gone); CHECK(u.saved && u.waiting && !u.idle());                                          // held as the game writes the account
        u.begin(true); gone.clear(); u.written(file = u.next(file, true, gone)); CHECK(gone.empty() && file.ends_with("\na\n") && u.idle() && !u.account());
        u.unsaved = {"b"}; u.next(file, true, gone); u.begin(true); u.written(file = u.next(file, true, gone)); CHECK(!read_unlocks(file).count("b"));      // neither file nor account ever had it
    }
    CHECK(read_unlocks(add_unlocks("mine # kept\r\nx", {"y"}, true)) == (std::set<std::string>{"mine", "x", "y"}));

    // refused only when everything is known and says so
    const Order no{true, true, false, true, true, false};
    CHECK(!may_order(no) && may_order({}));
    Order o = no; o.on = false; CHECK(may_order(o));
    o = no; o.bring = false; CHECK(may_order(o));
    o = no; o.here = true; CHECK(may_order(o));
    o = no; o.priced = false; CHECK(may_order(o));
    o = no; o.known = false; CHECK(may_order(o));
    o = no; o.owned = true; CHECK(may_order(o));
    CHECK(refusal("Big dozer", 130000) == "Buy Big dozer in the shop first: $130,000" && refusal(std::string(400, 'x'), 1e8).size() < 127);
}

static void lock_exe(const uint8_t* g) {
    using namespace lock_at;
    auto call = [&](uint32_t site, uint32_t target) { if (g[site] != 0xE8 || rel(g, site) != target) { fails++; printf("FAIL lock call %X\n", site); } };
    auto has = [&](uint32_t at, std::initializer_list<int> want) {
        int i = 0;
        for (int c : want) if (g[at + i++] != (uint8_t)c) { fails++; printf("FAIL lock bytes at %X\n", at); return; }
    };
    // an instruction of n bytes that ends in the distance to an address
    auto points = [&](uint32_t at, int n, uint32_t to) { int32_t d; memcpy(&d, g + at + n - 4, 4); if (at + n + d != to) { fails++; printf("FAIL lock address at %X\n", at); } };
    call(kOrderCall, kOrder);
    call(kBuyCall, kBuy);
    has(kBuyCall + 5, {0x84, 0xC0});                                 // the shop's answer is al
    has(0xD7A8CD, {0x80, 0x7E, 0x40, 0});                            // a request: 0 is send back
    has(0xD7A89F, {0x8B, 0x46, 0x48});                               // which machine
    has(0xD7A8A8, {0x0F, 0xB6, 0x46, 0x4C});                         // new
    call(0xEF1F1, kShop);
    points(0xEEFE0, 7, 0x2094470);                                   // the shop's list
    has(0xEF1F6, {0x48, 0x8B, 0x30, 0x48, 0x8B, 0x40, 0x08});        // is pointer, count
    has(0x136DDF0, {0x48, 0x83, 0xC6, 0x48});                        // of rows of 0x48
    has(0xD55B40, {0xC4, 0xC1, 0x4A, 0x5A, 0x4E, 0x40});             // with the price at +0x40
    call(0xD5751A + 12, kCatalog);
    has(0x583975, {0x41, 0xB8, 0x40, 0x04, 0, 0});                   // the catalog: 0x22 rows of 0x20 are the game's own
    has(0xD575B0, {0x41, 0x80, 0x7F, 0x18, 0x03});                   // the kind
    call(0xD4ABF1, kFind);
    has(0xD4ABDF, {0x48, 0x8D, 0x89, 0x70, 0x14, 1, 0});             // what the player owns
    has(0xD55821, {0x48, 0x8D, 0x97, 0x78, 0x14, 1, 0});             // and its end
    call(0xD7782C, kMine);
    has(0xD77808, {0x41, 0x8B, 0x92, 0x14, 0x5C, 1, 0});             // the player's number
    call(0xEF095, kNew);
    points(0x49A295, 7, kMods);
    points(0x47ACCF, 7, kModsAge);
    has(0x47A9F8, {0x48, 0x6B, 0x79, 0x38, 0x70, 0x48, 0x8B, 0x59, 0x30});     // the mods' items
    has(0x479037, {0x48, 0x69, 0x71, 0x08, 0xE8, 0, 0, 0});          // the mods
    has(0x479053, {0x4C, 0x8B, 0x4B, 0x60});                         // a mod's folder
}
