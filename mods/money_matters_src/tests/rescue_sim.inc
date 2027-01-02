// Pay for a rescue from the mud, with the whole mod: as host (who pulls whom, every way not to be paid), and as the guest who is paid
namespace mud_ {
    static double x[4], z[4]; static uintptr_t table[0x60], body[4][4], list[4]; static int sims[4]; static uint8_t rope[3][rope_at::kSize]; static uint8_t box_[16], world_[0xA8], solver_[0xC0], lines_[2 * rope_at::kLine]; static double parts_[2]; static uintptr_t solver_box; static int drives, level_; static t7offers::MudMachine mine_;
    static void* where(double* o, uintptr_t m) { const int i = (int)((m - (uintptr_t)body) / sizeof body[0]); o[0] = x[i]; o[1] = 0; o[2] = z[i]; return o; }
    static List& ropes() { uintptr_t b = site; if (rope_at::kBox) { at<uintptr_t>(site, rope_at::kBox) = (uintptr_t)box_; b = (uintptr_t)box_; } return at<List>(b, rope_at::kRopes); }
    static void tie(int a, int kind, int b, float length = 8) {      // a's drum (4) or eye (1) to b's eye
        memset(rope, 0, sizeof rope); const uintptr_t r = (uintptr_t)rope[1]; at<uint8_t>(r, rope_at::kState) = at<uint8_t>(r + rope_at::kOtherEnd, rope_at::kState) = 2;
        at<uint8_t>(r, rope_at::kKind) = (uint8_t)kind; at<uint8_t>(r + rope_at::kOtherEnd, rope_at::kKind) = 1; at<int>(r, rope_at::kMachine) = a; at<int>(r + rope_at::kOtherEnd, rope_at::kMachine) = b; at<int>(r, rope_at::kSolved) = 1;
        parts_[0] = 1; parts_[1] = length - 1; at<uintptr_t>(site, rope_at::kSolver) = (uintptr_t)world_; solver_box = (uintptr_t)solver_; at<uintptr_t>((uintptr_t)world_, 0xA0) = rope_at::kSolverBox ? (uintptr_t)&solver_box : solver_box;
        at<uintptr_t>(solver_box, rope_at::kLines) = (uintptr_t)lines_; at<List>((uintptr_t)lines_ + rope_at::kLine, rope_at::kParts) = {(uintptr_t)parts_, 2};
        ropes() = {(uintptr_t)rope, 3};
    }
    static const t7offers::MudOffer offer = {sizeof offer, [] { return level_; }, [](double px, double, t7offers::MudSpot* o) { o->soft = px < 6 ? 0.8f : 0; return true; }, [](uintptr_t, t7offers::MudMachine* o) { *o = mine_; return true; }, [](uintptr_t, float) {}};
    static void set() { for (auto& f : table) f = (uintptr_t)(void*)+[]() -> uint64_t { return 0; }; table[off::kPosSlot / 8] = (uintptr_t)(void*)&where; for (int i = 0; i < 4; i++) { body[i][0] = (uintptr_t)table; list[i] = (uintptr_t)body[i]; x[i] = i * 10; z[i] = 0; } at<List>(site, off::kMachines) = {(uintptr_t)list, 4}; at<List>(site, off::kSimulators) = {(uintptr_t)sims, 4}; level_ = 2; drives = -1; ropes() = {}; }
}
static std::vector<Act> told_(uint64_t to) { std::vector<Act> v; for (auto& s : out_) if (s.to == to) for (auto& a : s.s.acts) if (a.kind == 'r') v.push_back(a); return v; }
static void rescues() {
    using namespace mud_;
    const auto had = api_.Controlled; api_.Controlled = [](uintptr_t) -> uintptr_t { return drives < 0 ? 0 : list[drives]; };
    t7offers::test_links.mud = &offer; for (const char* s : {"only who delivers is paid", "pay for rescues", "rescue pay"}) ini_.erase(s);
    session(0, 4); load("m.save", 50); at<int>(site, off::kTick) = 60; set(); run(700);
    auto says = [](int g) { Store m; m.version = kSpeaks; m.pay.game = "guest"; m.pay.on = true; Profile p; p.id = std::to_string(100 + g); hear(100 + g, write_message(nullptr, {&p}, &m)); };
    auto stuck = [](int g, int machine) { Store m; Act a; a.kind = 'm'; a.from = "x"; a.n = machine; a.minutes = 20; m.acts.push_back(a); hear(100 + g, write_message(nullptr, {}, &m)); };
    says(1); says(2); run(300);                          // Ann and Bo have the mod, Cy has not
    // machine 0 is stuck; the one on the other end is moved along with it
    auto pull = [&](int victim, int other, bool moves = true) { out_.clear(); toasts_.clear(); x[0] = 0; if (victim) stuck(victim, 0); run(300); for (int i = 0; i < 9; i++) { x[0] += 1; if (moves) x[other] += 1; run(260); } run(700); };
    sims[0] = 1; sims[1] = 0; sims[2] = 2; sims[3] = 3;
    auto paid_ = [](const char* id) { const PayList l = pay_list(true); const auto i = l.sums.find(id); return i == l.sums.end() ? 0.0 : i->second; };
    const double cash = money();
    auto nothing_ = [&] { return told_(101).empty() && told_(102).empty() && !paid_("101") && !paid_("102") && !paid_("103") && money() == cash && toasts_.empty(); };
    tie(0, 1, 2); ini_["pay for rescues"] = "false"; pull(1, 2); CHECK(nothing_()); ini_.erase("pay for rescues");
    t7offers::test_links.mud = nullptr; pull(1, 2); CHECK(nothing_()); t7offers::test_links.mud = &offer;       // without Mud Town
    level_ = 0; pull(1, 2); CHECK(nothing_()); level_ = 2;                                                  // and with its mud off
    ropes() = {}; pull(1, 2); CHECK(nothing_());                                                             // no rope
    tie(0, 1, 2); pull(1, 2, false); CHECK(nothing_());                                                      // a slack chain to a machine that stands
    sims[2] = 1; pull(1, 2); CHECK(nothing_()); sims[2] = 2;                                                 // the player's own other machine
    pull(2, 2); CHECK(nothing_());                                                                           // Bo says that Ann's machine is his
    pull(0, 2); CHECK(nothing_());                                                                           // nobody was stuck
    tie(0, 1, 1); pull(1, 1); CHECK(nothing_());                                                             // a machine that nobody drives: the host's game has it, the host did nothing
    tie(0, 1, 3); pull(1, 3); CHECK(nothing_());                                                             // Cy has no mod that could take the money
    ropes() = {1, 3}; pull(1, 2); CHECK(nothing_() && !g_off);                                               // nonsense where the ropes are
    turn(0); step(); tie(0, 1, 2); pull(1, 2); CHECK(nothing_()); turn(1); run(300); says(1); says(2); run(300);
    // Bo pulls Ann out with a chain
    ini_["only who delivers is paid"] = "false";         // that rule is for deliveries
    tie(0, 1, 2); pull(1, 2); CHECK(told_(101).size() == 1 && told_(102).size() == 1 && told_(103).empty()); if (!told_(102).empty()) { const Act a = told_(102)[0]; CHECK(a.from == "102" && a.name == "Bo" && a.to == "101" && a.to_name == "Ann" && a.n == 1500); }
    CHECK(near_(paid_("102"), 1500) && !paid_("101") && money() == cash && toasts_ == "Bo pulled Ann out of the mud");
    { int word = -1, sum = -1, i = 0; for (auto& s : out_) { if (s.to == 102) { for (auto& a : s.s.acts) if (a.kind == 'r') word = i; if (const auto p = s.s.pay.sums.find("102"); sum < 0 && p != s.s.pay.sums.end() && p->second > 0) sum = i; } i++; } CHECK(word >= 0 && sum > word); }      // what it is for comes before the money
    { const Store f = on_disk(); const Board* in = nullptr; for (auto& o : f.boards) if (o.save == "m.save") in = &o; CHECK(in && near_(in->pay.sums.count("102") ? in->pay.sums.at("102") : 0, 1500)); }
    pull(1, 2); CHECK(told_(102).empty() && near_(paid_("102"), 1500));                                       // the same machine and the same two: not again so soon
    // the other way round, in another machine: still the same two
    x[1] = 0; sims[1] = 2; sims[2] = 1; tie(1, 1, 2); out_.clear(); stuck(2, 1); run(300); for (int i = 0; i < 9; i++) { x[1] += 1; x[2] += 1; run(260); } run(300); CHECK(told_(101).empty() && !paid_("101"));
    // the host pulls Ann out with a winch: the host's machine stands still, its line gets shorter. Another machine, the last one rests
    ini_["rescue pay"] = "2500"; ini_.erase("only who delivers is paid"); sims[1] = 1; sims[2] = 0; drives = 2; tie(2, 4, 1, 15); out_.clear(); toasts_.clear(); x[1] = 0; stuck(1, 1); run(300); drives = -1;      // the remote: out of the seat
    for (int i = 0; i < 9; i++) { x[1] += 1; parts_[1] -= 1; run(260); } run(300);
    CHECK(near_(money(), cash + 2500) && toasts_ == "You pulled Ann out of the mud: $2,500" && told_(101).size() == 1 && g_store.profiles[g_me].work.mud.rescues == 1 && near_(current()->work.mud.earned, 2500) && here() == 0);
    // the host is stuck and Bo helps. The host's own game tells it after 15 s
    sims[1] = 1; sims[2] = 2; sims[3] = 0; x[3] = 0; drives = 3; out_.clear(); toasts_.clear(); mine_ = {sizeof mine_}; mine_.stuck = 1; tie(3, 1, 2); const ULONGLONG t = GetTickCount64(); rescue_stuck(site, list[3], true, false, t); rescue_stuck(site, list[3], true, false, t + 15000); run(300); mine_.stuck = 0;
    for (int i = 0; i < 9; i++) { x[3] += 1; x[2] += 1; run(260); } run(300); CHECK(toasts_ == "Bo pulled you out of the mud" && near_(paid_("102"), 4000) && near_(money(), cash + 2500));
    menu(); drives = -1; ini_.erase("rescue pay");
    // as a guest: what the host says, and the money. Not taken for a truck's, nothing twice
    session(1, 3); load("", -1); at<int>(site, off::kTick) = 9000; out_.clear(); set();
    Store m; m.version = kSpeaks; m.pay.game = "rg"; m.pay.on = true; m.pay.run = 5; m.pay.from["100"] = 0; m.pay.joined["100"] = 0; m.pay.sums["100"] = 0; Board b; b.uid = "rescuehost"; b.map = "Valley"; b.created = now() - 100; b.last = now(); b.rows = {{"100", "Me", 0, 0}, {"200", "Host", 50, 1}};
    auto host_says = [&] { b.last = now(); hear(200, write_message(&b, {}, &m)); };
    auto word = [](const char* from, const char* to, int n) { Store s; Act a; a.kind = 'r'; a.from = from; a.name = "Me"; a.to = to; a.to_name = "Bo"; a.n = n; s.acts.push_back(a); hear(200, write_message(nullptr, {}, &s)); };
    run(300); host_says(); run(300); toasts_.clear(); const double c = money(); const int was = g_store.profiles[g_me].work.mud.rescues;
    word("100", "102", 1500); m.pay.sums["100"] = 1500; host_says(); host_says(); run(300); CHECK(near_(money(), c + 1500) && toasts_ == "You pulled Bo out of the mud: $1,500" && g_store.profiles[g_me].work.mud.rescues == was + 1 && near_(current()->work.mud.earned, 1500));
    toasts_.clear(); m.pay.sums["100"] = 1700; host_says(); run(300); CHECK(near_(money(), c + 1700) && toasts_ == "Load-out truck sold. Your part: $200");
    toasts_.clear(); hear(101, [] { Store s; Act a; a.kind = 'r'; a.from = "100"; a.n = 99999; s.acts.push_back(a); return write_message(nullptr, {}, &s); }()); run(200); CHECK(toasts_.empty());      // only the host's word counts
    out_.clear(); drives = 1; mine_.stuck = 0; run(300); { const ULONGLONG u = GetTickCount64() + 100000; rescue_stuck(site, list[1], true, true, u); rescue_stuck(site, list[1], true, true, u + 15000); rescue_stuck(site, list[1], true, true, u + 16000); }
    { int n = 0; for (auto& s : out_) for (auto& a : s.s.acts) if (a.kind == 'm') { n++; CHECK(s.to == 200 && a.n == 1 && a.minutes == 15); } CHECK(n == 1); }      // stuck: the host hears it, once
    menu(); at<List>(site, off::kMachines) = {}; at<List>(site, off::kSimulators) = {}; ropes() = {}; api_.Controlled = had; t7offers::test_links = {}; CHECK(!g_off);
}
