// The rule for teleporting. In tests.cpp beside lock_tests.inc.
#include "../game/respawn.h"
static void respawn_rules() {
    CHECK(tele_mode("allowed") == 0 && tele_mode("Paid") == 1 && tele_mode("no vehicles") == 2 && tele_mode("\"no_vehicles\"") == 2 && tele_mode("OFF") == 3 && tele_mode("") == 0 && tele_mode("banana") == 0);
    for (int i = 0; i < 4; i++) CHECK(tele_mode(tele_word(i)) == i);
    CHECK(whole_number("$1,500", 7) == 1500 && whole_number("20.9", 7) == 20 && whole_number("", 7) == 7 && whole_number("0", 7) == 0 && whole_number("99999999999999", 7) == 1000000000);
    const RespawnRule r{kTelePaid, 500, 50, 20};
    CHECK(respawn_price(r, 0) == 500 && respawn_price(r, 1) == 750 && respawn_price(r, 2) == 1130 && respawn_price(r, 3) == 1690 && respawn_price(r, 40) == 1e6 && respawn_price({1, 0, 50, 20}, 9) == 0 && respawn_price({1, 500, 0, 20}, 9) == 500);
    CHECK(sane({9, -5, 999, -1}) == (RespawnRule{3, 0, 300, 0}));
    for (int why : {2, 3}) for (int mode = 0; mode < 4; mode++) CHECK(!key_refused(mode, why, true) && !key_refused(mode, why, false));     // off the map: always
    CHECK(!key_refused(0, 1, true) && !key_refused(1, 1, true) && key_refused(2, 1, true) && !key_refused(2, 1, false) && key_refused(3, 1, true) && key_refused(3, 1, false));
    Move m{.moves = true, .field = true};
    CHECK(!move_refused(0, m) && !move_refused(1, m) && move_refused(2, m) && move_refused(3, m));
    m.back = true; CHECK(!move_refused(0, m) && move_refused(1, m) && move_refused(3, m));      // for money it comes from anywhere, but is not sent back from there: ordering it anew would cost nothing
    m.task = true; CHECK(!move_refused(1, m) && !move_refused(3, m));
    CHECK(!move_refused(1, {.moves = true, .back = true, .station = true}));
    CHECK(!move_refused(3, {.moves = true}) && move_refused(3, {.moves = true, .station = true}) && !move_refused(3, {.station = true, .field = true}));
    Climb c; c.paid(); c.paid(); CHECK(c.steps == 2);
    for (int i = 0; i < 1199; i++) c.play(r, 1);
    CHECK(c.steps == 2); c.play(r, 1); CHECK(c.steps == 1); c.play({1, 500, 50, 0}, 1e9); CHECK(c.steps == 1);
    Store a, b; a.respawn = r; CHECK(read_message(write_message(nullptr, {}, &a), b) && b.respawn == r);
    a.respawn = {}; CHECK(read_message(write_message(nullptr, {}, &a), b) && b.respawn == RespawnRule{});
    CHECK(read_message(std::string(write_message(nullptr, {}, &a)) + "J\t77\t-4\t9999\t5\n", b) && b.respawn == (RespawnRule{3, 0, 300, 5}));
}
static void respawn_exe(const uint8_t* g) {
    using namespace respawn_at;
    auto has = [&](uint32_t at, std::initializer_list<int> want) { int i = 0; for (int c : want) if (g[at + i++] != (uint8_t)c) { fails++; printf("FAIL respawn bytes at %X\n", at); return; } };
    auto call = [&](uint32_t site, uint32_t target) { if (g[site] != 0xE8 || rel(g, site) != target) { fails++; printf("FAIL respawn call %X\n", site); } };
    call(kAskCall, kAsk);
    has(kAskCall + 5, {0x83, 0xF8, 0x02});                           // 2: cancel
    has(0x9742C0, {0xC7, 0x84, 0x24, 0xDC, 0x0A, 0, 0, 3});          // why: 3 the station fell off, 2 this player did
    has(0x978A1E, {0xC7, 0x84, 0x24, 0xDC, 0x0A, 0, 0, 2});
    has(0x974FDA, {0x83, 0xBC, 0x24, 0xDC, 0x0A, 0, 0, 1});          // 1 the player asked
    has(0x12BC0E3, {0x83, 0xFB, 0x03});                              // the window's cancel: 2, or 3 when the station is lost
    call(0xD5A884, kAway); call(0xD5A806, kClass); call(0xD5A81C, kTaskHolds);
    has(0xD7785E, {0x80, 0xBC, 0x24, 0x22, 1, 0, 0, 0});             // request + 0x42: to the station
    has(0x13616D5, {0xC6, 0x84, 0x24, 0x82, 2, 0, 0, 1});            // RESPAWN sets it
    has(0x1361873, {0xC6, 0x84, 0x24, 0x80, 2, 0, 0, 0});            // DESPAWN: bring is 0
    auto disp = [&](uint32_t at, uint32_t end, uint32_t want) { for (; at + 4 <= end; at++) { uint32_t v; memcpy(&v, g + at, 4); if (v == want) return true; } return false; };
    CHECK(disp(0xD5AA22, 0xD5AA2A, kFee) && disp(0xD5A897, 0xD5A89F, kFreeWithin) && disp(0xD5AA57, 0xD5AA5F, kPaid));
}
