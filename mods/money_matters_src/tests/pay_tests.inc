// Only who delivers is paid. In tests.cpp beside respawn_tests.inc.
#include "../game/pay.h"
static void pay_rules() {
    CHECK(share_of(false, true, false, 3) == Share::Game && share_of(false, false, false, 3) == Share::Game && share_of(true, true, false, 1) == Share::Game && share_of(true, true, true, 1) == Share::Game);
    CHECK(share_of(true, true, false, 2) == Share::All && share_of(true, true, true, 2) == Share::None && share_of(true, false, false, 2) == Share::None);
    // alone with a hopper that someone who left has filled: not the host's money
    CHECK(share_of(true, true, true, 1, true) == Share::None && share_of(true, true, true, 0, true) == Share::None && share_of(false, true, true, 1, true) == Share::Game && share_of(true, true, false, 1, true) == Share::Game);
    {   // what a guest who left has coming, and how far this player was paid, are still there after a restart
        Store s, r; Board& b = start_game(s, "v", "Valley", -1, 1, "u"); add_sale(b, "1", "Ann", 5, 1, 1, 1); b.pay = {"g1", false, {{"2", 300}, {"3", 7}}}; s.taken.sums = {{"g1 2", 100}, {"g2 2", 9}}; s.taken.unsaved = {{"g2 2", {4, 133000000000000007ull}}}; s.marks = {{"2", "run.a"}};
        CHECK(read_store(write_store(s), r) && r.boards[0].pay.game == "g1" && r.boards[0].pay.sums == b.pay.sums && r.taken.sums == s.taken.sums && r.taken.unsaved.size() == 1 && r.taken.unsaved["g2 2"].before == 4 && r.taken.unsaved["g2 2"].date == 133000000000000007ull && r.marks == s.marks);
        PayTaken back{r.taken}; CHECK(back.due({"g1", true, r.boards[0].pay.sums}, "2") == 200);
        CHECK(write_message(&r.boards[0], {}).find("g1") == std::string::npos);
    }
    {   // paid, but the game never wrote the account: due again with the next start; written: paid for good
        PayTaken p; uint64_t d = 7; PayList m{"a", true, {{"me", 10}}, {{"me", 4}}};
        CHECK(p.due(m, "me", &d) == 6); m.sums["me"] = 30; CHECK(p.due(m, "me", &d) == 20 && p.unsaved.size() == 1);
        p.settle(7, false); CHECK(p.due(m, "me", &d) == 0); PayTaken q = p;
        p.settle(7, true); CHECK(p.unsaved.empty() && p.due(m, "me", &d) == 26);
        q.settle(8, true); CHECK(q.unsaved.empty() && q.due(m, "me", &d) == 0);
        Store w, v; w.pay = m; CHECK(read_message(write_message(nullptr, {}, &w), v) && v.pay.joined == m.joined);
    }
    PayTaken t; PayList l{"a", true, {{"me", 500}, {"you", 9}}};
    CHECK(t.due(l, "me") == 0); l.sums["me"] = 800; CHECK(t.due(l, "me") == 300 && t.due(l, "me") == 0);
    CHECK(t.due({}, "me") == 0); l.sums["me"] = 700; CHECK(t.due(l, "me") == 0); l.sums["me"] = 900; CHECK(t.due(l, "me") == 100);     // an old message in between
    CHECK(t.due({"b", true, {}}, "me") == 0 && t.due({"b", true, {{"me", 40}}}, "me") == 40);       // another game: from its beginning
    CHECK(t.due({"b", true, {{"me", NAN}}}, "me") == 0 && t.due({"b", true, {{"me", 1e15}}}, "me") == 0 && t.due({"b", true, {{"me", 50}}}, "") == 0);
    Store a, b; a.pay = {"x1", true, {{"765", 1234.5}, {"n:Bob", 2}}};
    CHECK(read_message(write_message(nullptr, {}, &a), b) && b.pay.on && b.pay.game == "x1" && b.pay.sums == a.pay.sums);
    a.pay = {}; CHECK(read_message(write_message(nullptr, {}, &a), b) && !b.pay.on && b.pay.game.empty());
}
static void pay_exe(const uint8_t* g) {
    using namespace pay_at;
    for (uint32_t c : {kOwnCall, kPeerCall}) if (g[c] != 0xE8 || rel(g, c) != kShare) { fails++; printf("FAIL pay call %X\n", c); }
    auto disp = [&](uint32_t at, uint32_t want) { uint32_t v; memcpy(&v, g + at, 4); if (v != want) { fails++; printf("FAIL pay bytes at %X\n", at); } };
    disp(0xF57171, kCrewCount); disp(0xF571B7, kMoney); disp(0xF571BF, kMoney); disp(0xF571C7, kEarned); disp(0xFAA355, kMoney); disp(0xFAA35D, kEarned);
}
