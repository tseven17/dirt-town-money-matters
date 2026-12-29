// The purchase lock. In tests.cpp: #include "lock_tests.inc" above main, lock_rules(); next to the other groups, and
// lock_exe(g); at the end of exe().
#include "../core/lock_rules.cpp"
#include "../game/lock.h"

static void lock_rules() {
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
    o = no; o.modded = false; CHECK(may_order(o));
    o = no; o.known = false; CHECK(may_order(o));
    o = no; o.owned = true; CHECK(may_order(o));
    CHECK(refusal("Big dozer", 130000) == "Buy Big dozer first: $130,000, in the station's SHOP tab" && refusal(std::string(400, 'x'), 1e8).size() < 127);
    const Prices p{1, 2, 3}; CHECK(p.of(0) == 1 && p.of(2) == 2 && p.of(1) == 3 && p.of(3) == 0 && p.of(-1) == 0 && Prices().attachment < Prices().trailer && Prices().trailer < Prices().vehicle);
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
    has(0xD7A8CD, {0x80, 0x7E, 0x40, 0});                            // a request: 0 is send back
    has(0xD7A89F, {0x8B, 0x46, 0x48});                               // which machine
    has(0xD7A8A8, {0x0F, 0xB6, 0x46, 0x4C});                         // new
    call(kBuyCall, kBuy);
    call(0xD556D8, 0xEF1E0);                                         // a purchase asks the finder for its row
    has(0xD55871, {0x0F, 0x87});                                     // and waits for a delivery that is not paid
    has(0xD55C68, {0xBE, 1, 0, 0, 0}); has(0xD55B00, {0x89, 0xF0});  // al: bought
    for (uint32_t c : kShopCalls) call(c, kShop);
    has(0x136DDD3, {0x48, 0x8B, 0x30, 0x48, 0x8B, 0x40, 0x08});      // the board reads pointer and count, and keeps the rows
    has(0x136DDF9, {0x4C, 0x8B, 0x66, 0x08, 0x4C, 0x8B, 0x2E});      // a row begins with its id
    has(0xD55B44, {0x4E, 0x40}); has(0xE9303, {0x41, 0x40});         // its price
    for (uint32_t c : kListedCalls) call(c, kListed);
    has(0x136DAEC, {0x84, 0xC0});                                    // only al counts
    for (uint32_t c : kNoneCalls) call(c, kTranslate);
    points(0x13727DC, 7, 0x1E56D88); points(0x13737E8, 7, 0x1E56DC8);
    has(0xD7A87C, {0x48, 0x8B, 0x56, 0x20});                         // a request's attachment
    call(0x1364447, kDefaultTool); call(0x13643EC, kRegistry);
    has(0xD50E8F, {0xB8, 0xFF, 0xFF, 0xFF, 0xFF});                   // none: -1
    call(0xD77896, kWorn); call(0xD778CE, kRowOf);
    points(0xEEFE0, 7, 0x2094470);                                   // the shop's list
    has(0xEF1F6, {0x48, 0x8B, 0x30, 0x48, 0x8B, 0x40, 0x08});        // is pointer, count
    has(0x136DDF0, {0x48, 0x83, 0xC6, 0x48});                        // of rows of 0x48
    call(0xD5751A + 12, kCatalog);
    has(0x583975, {0x41, 0xB8, 0x40, 0x04, 0, 0});                   // the catalog: 0x22 rows of 0x20 are the game's own
    has(0xD575B0, {0x41, 0x80, 0x7F, 0x18, 0x03});                   // the kind
    call(0xD4ABF1, kFind);
    has(0xD4ABDF, {0x48, 0x8D, 0x89, 0x70, 0x14, 1, 0});             // what the player owns
    has(0xD55821, {0x48, 0x8D, 0x97, 0x78, 0x14, 1, 0});             // and its end
    call(0xD7782C, kMine);
    has(0xD77808, {0x41, 0x8B, 0x92, 0x14, 0x5C, 1, 0});             // the player's number
    points(0x47ACCF, 7, kModsAge);
}
