// core/rescue_rules.h: who is paid for pulling whom out of the mud, and who is not
static void rescues() {
    { StuckWatch w; int told = 0; for (uint64_t ms = 1000; ms < 15900; ms += 250) told += w.look(7, true, ms); CHECK(!told);      // 15 s first
      CHECK(w.look(7, true, 16000) == 15 && !w.look(7, true, 16250) && w.look(7, true, 36000) == 35);      // then once, and again after 20 s
      w.look(7, false, 36250); CHECK(!w.look(7, true, 36500) && !w.look(7, true, 51000) && w.look(7, true, 51500));
      CHECK(!w.look(8, true, 52000) && !w.look(8, true, 66000) && !w.look(0, true, 90000)); }        // another machine begins anew
    struct Step { double x; bool firm; Hitch h; };
    auto go = [](std::initializer_list<Step> steps, int* who = nullptr) { Rescue r(3, 1, 0, 0, 0); uint64_t ms = 0; for (const Step& s : steps) { const auto is = r.look(s.x, 0, s.firm, s.h, ms += 250); if (is != Rescue::Open) { if (who) *who = r.rescuer(); return is; } } return Rescue::Open; };
    auto chain = [](int p, double x, int m = 5) { return Hitch{p, m, x, 0, 0}; };
    auto winch = [](int p, double line, int m = 5) { return Hitch{p, m, 50, 0, line}; };
    int who = -1;
    CHECK(go({{0, false, chain(2, 10)}, {2, false, chain(2, 12)}, {4.5, false, chain(2, 14.5)}, {6, true, chain(2, 16)}}, &who) == Rescue::Done && who == 2);
    CHECK(go({{0, false, chain(2, 10)}, {2, true, chain(2, 12)}, {3.5, true, chain(2, 13.5)}}) == Rescue::Open);               // not far enough yet
    who = -1; CHECK(go({{0, false, winch(2, 20)}, {3, false, winch(2, 17)}, {5, true, winch(2, 15)}}, &who) == Rescue::Done && who == 2);      // a winch: that machine stands still
    CHECK(go({{0, false, chain(2, 10)}, {2, false, chain(2, 10)}, {5, true, chain(2, 10)}}) == Rescue::Over);                  // on a slack chain to a parked machine it got out by itself
    CHECK(go({{0, false, winch(2, 20)}, {2, false, winch(2, 20)}, {5, true, winch(2, 20)}}) == Rescue::Over);                  // and beside a winch that did not wind
    CHECK(go({{0, false, {}}, {2, false, {}}, {5, true, {}}}) == Rescue::Over);                                               // no rope at all
    CHECK(go({{0, false, chain(2, 10)}, {8, false, chain(2, 18)}, {16, false, chain(2, 26)}, {21, false, chain(2, 31)}}) == Rescue::Done);      // mud without an end
    CHECK(go({{0, false, chain(2, 10)}, {40, true, chain(2, 50)}}) == Rescue::Over);                                         // brought back to the station
    who = -1; CHECK(go({{0, false, chain(2, 10)}, {6, false, chain(2, 16)}, {6, false, {}}, {7, false, {}}, {8, true, {}}}, &who) == Rescue::Done && who == 2);      // the last bit on its own
    who = -1; CHECK(go({{0, false, chain(2, 10)}, {3, false, chain(2, 13)}, {3, false, chain(4, 9, 6)}, {9, false, chain(4, 15, 6)}, {10, true, chain(4, 16, 6)}}, &who) == Rescue::Done && who == 4);     // two in turn: who pulled it furthest
    CHECK(go({{0, false, chain(2, 10)}, {1, false, chain(2, 11)}, {0, false, chain(2, 10)}, {1, false, chain(2, 11)}, {0, false, chain(2, 10)}, {1, true, chain(2, 11)}}) == Rescue::Open);      // to and fro is not out
    { Rescue r(3, 1, 0, 0, 0); CHECK(r.look(0, 0, false, {}, kRescueEnds + 1) == Rescue::Over); }
    { Rescue r(3, 1, 0, 0, 0); CHECK(r.look(NAN, 0, false, {}, 1) == Rescue::Over); }
    { RescuePause p; const auto ab = RescuePause::pair("76561", "76562"); CHECK(ab == RescuePause::pair("76562", "76561") && ab != RescuePause::pair("76561", "76563"));      // whoever pulls
      CHECK(!p.rests(ab, 5)); p.begin(ab, 5); CHECK(p.rests(ab, 6) && p.rests(ab, kRescuePause) && !p.rests(ab, kRescuePause + 6));
      for (uint64_t i = 1; i <= 60; i++) p.begin(i, 10 + i); CHECK(p.rests(ab, 100)); }
    Store s; Profile& p = s.profiles["1"]; p.id = "1"; p.work.mud = {740, 61.5, 3, 4, 6000}; p.here_mud = {1, 0, 0, 2, 3000};      // the count on the card: in the file and for the others
    Store f; CHECK(read_store(write_store(s), f) && f.profiles["1"].work.mud.rescues == 4 && near_(f.profiles["1"].work.mud.earned, 6000));
    CHECK(read_message(write_message(nullptr, {&p}), f) && f.profiles["1"].here_mud.rescues == 2 && near_(f.profiles["1"].here_mud.earned, 3000));
    p.work.mud = {0, 0, 0, 1, 1500}; CHECK(read_store(write_store(s), f) && f.profiles["1"].work.mud.rescues == 1);       // who was never in mud
    p.work.mud = {740, 61.5, 3, 4, 6000}; std::string old = write_store(s); const size_t cut = old.find("\t4\t6000.0000"); CHECK(cut != old.npos); old.erase(cut, 12); CHECK(read_store(old, f) && f.profiles["1"].work.mud.times == 3 && !f.profiles["1"].work.mud.rescues);      // from before 2.8
}
