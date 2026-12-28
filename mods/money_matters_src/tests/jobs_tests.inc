// Jobs and companies: core/jobs.cpp, no game needed.
static Market a_market() { Market m; m.ores = {{"Azurite", 600}, {"Quartz", 200}}; m.load = 20; m.best = 24; m.pace = 80; m.price = 400; return m; }
static Offer an_offer(int n, Want w, double need, double need2 = 0, const char* ore = "", const char* ore2 = "", int minutes = 0) {
    Offer o; o.n = n; o.want = w; o.need[0] = need; o.need[1] = need2; o.ore[0] = ore; o.ore[1] = ore2; o.ticks = minutes * 3600; o.left = 100000; o.rate = 50; o.worth = 20000; if (minutes) o.grade = Grade::Rush; return o;
}
static Delivery a_sale(const char* id, int tick, double t, double price = 500, const char* ore = "blue_ore_2", bool truck = false) { Delivery d; d.tick = tick; d.id = id; d.name = id; d.tonnes = t; d.money = t * price; d.ores[ore] = {t * price, t}; d.truck = truck; return d; }
static int say_yes(Book& b, const char* id, char what, int n = 0, int a = 0, const char* text = "", const char* who = "", int tick = 1000) {
    std::vector<Event> ev; Ask q; q.id = 1; q.what = what; q.n = n; q.a = a; q.text = text; q.who = who; return decide(b, {}, q, id, id, tick, 1, ev);
}
static double all_paid(const Book& b) { double v = 0; for (auto& [i, m] : b.pay.sums) v += m; return v; }

static void jobs_offers() {
    const Market m = a_market();
    for (int n = 1; n < 400; n++) {                      // the same ones after a reload, and none that cannot be done
        const Offer a = make_offer("save", n, m, 1 + n % 10, false), b = make_offer("save", n, m, 1 + n % 10, false);
        CHECK(a.want == b.want && a.need[0] == b.need[0] && a.need[1] == b.need[1] && a.ticks == b.ticks && a.rate == b.rate && a.ore[0] == b.ore[0] && a.worth == b.worth && a.left == b.left);
        CHECK(a.need[0] > 0 && a.worth > 0 && a.rate >= 25 && a.rate <= 100 && a.size >= 0 && a.size <= 3 && a.level >= 1 && a.level <= 4);
        CHECK((a.grade == Grade::Relaxed) == (a.ticks == 0) && (!a.ticks || a.ticks >= 10 * 3600));
        for (int k = 0; k < 2; k++) CHECK(a.ore[k].empty() || a.ore[k] == "Azurite" || a.ore[k] == "Quartz");
        if (a.want == Want::Mix) CHECK(a.ore[0] != a.ore[1] && a.need[1] > 0);
        if (a.want == Want::Big) CHECK(a.need[0] <= m.best);
        if (a.want == Want::Loads) CHECK(a.need[1] <= m.load && a.need[0] >= 2);
        if (a.ticks && a.want != Want::Big) {            // there is time for it at the usual pace
            const double t = a.want == Want::Loads ? a.need[0] * m.load : a.need[0] + (a.want == Want::Mix ? a.need[1] : 0);
            CHECK(t / m.pace * 216000 <= a.ticks);
        }
    }
    int same = 0;
    for (int n = 1; n < 50; n++) same += make_offer("save", n, m, 3, false).need[0] == make_offer("other", n, m, 3, false).need[0];
    CHECK(same < 25);
    Market none;                                         // a new save: no ore is known, so none is asked for
    for (int n = 1; n < 200; n++) { const Offer a = make_offer("new", n, none, 1, false); CHECK(a.want != Want::Ore && a.want != Want::Mix && a.need[0] <= 80); }
    const Offer s = make_offer("new", 1, none, 1, true);
    CHECK(s.starter && s.level == 1 && !s.ticks && (s.want == Want::Any || s.want == Want::Loads));

    Book b; b.uid = "x";
    auto ev = pass_time(b, {}, m, 100, 0, 1);
    CHECK(b.offers.size() == 6 && b.offers[0].starter && b.next == 7 && ev.size() == 1);
    for (int t = 100; t < 100 + 4 * 216000; t += 600) {  // four hours: always a starter, never too many, no number twice
        pass_time(b, {}, m, t, 0, 1);
        CHECK(!b.offers.empty() && b.offers[0].starter && b.offers.size() <= 6);
        std::set<int> n; for (auto& o : b.offers) n.insert(o.n); CHECK(n.size() == b.offers.size());
    }
    CHECK(b.next > 20 && b.next < 90 && b.offers.size() >= 4);
    JobRule off; off.on = false; Book c; pass_time(c, off, m, 5, 0, 1); CHECK(c.offers.empty());
    JobRule few; few.places = 3; Book d; pass_time(d, few, m, 5, 0, 1); CHECK(d.offers.size() == 3);

    Store st; Board bo; bo.uid = "u"; bo.map = "Quarry"; Board old; old.uid = "o"; old.map = "Quarry (save 2)"; Row r; r.id = "a"; r.ores["blue_ore_2"] = {60000, 100}; r.ores["dirt"] = {10, 50}; old.rows.push_back(r); Board other = old; other.uid = "f"; other.map = "Desert"; other.rows[0].ores = {{"rusty_ore", {40000, 100}}};
    st.boards = {bo, old, other};
    const Market k = market_of(st, st.boards[0]);
    CHECK(k.ores.size() == 1 && k.ores[0].first == ore_name("blue_ore_2").substr(0, ore_name("blue_ore_2").find(' ')) && near_(k.ores[0].second, 600));
}
static void jobs_counting() {
    std::vector<Event> ev;
    const std::string az = ore_name("blue_ore_2");
    Book b; b.uid = "x"; b.offers = {an_offer(1, Want::Ore, 30, 0, az.c_str())};
    CHECK(say_yes(b, "a", 't', 1) == kYes && b.tasks.size() == 1 && b.offers.empty());
    CHECK(say_yes(b, "a", 't', 1) == kYes && b.tasks.size() == 1);                     // asked twice
    CHECK(say_yes(b, "b", 't', 1) == kGone);
    CHECK(near_(settle(b, {}, a_sale("a", 900, 10), 1, ev), 2500));                    // sold before it was taken
    CHECK(near_(settle(b, {}, a_sale("b", 1100, 10), 1, ev), 2500));                   // someone else's
    CHECK(near_(settle(b, {}, a_sale("a", 1100, 10, 500, "dirt"), 1, ev), 2500));      // not that ore
    CHECK(progress(b.tasks[0]) == 0 && all_paid(b) == 0);
    CHECK(near_(settle(b, {}, a_sale("a", 1200, 20), 1, ev), 10000) && near_(progress(b.tasks[0]), 20));
    CHECK(near_(settle(b, {}, a_sale("a", 1300, 20), 1, ev), 5000 + 2500));            // half of it was still wanted
    CHECK(b.tasks.empty() && b.past.size() == 1 && b.past[0].end == End::Done && near_(all_paid(b), 3750) && near_(b.people["a"].rep, 15));
    CHECK(near_(settle(b, {}, a_sale("a", 1400, 20), 1, ev), 5000) && near_(all_paid(b), 3750));
    loaded(b, 1000);                                     // an older save: the job stays paid, and is not there to be done again
    CHECK(b.past.size() == 1 && near_(all_paid(b), 3750) && say_yes(b, "a", 't', 1) == kGone);

    JobRule r; r.outside = 0; Book z; z.uid = "z";
    CHECK(settle(z, r, a_sale("a", 1, 10), 1, ev) == 0); r.outside = 100; CHECK(near_(settle(z, r, a_sale("a", 1, 10), 1, ev), 5000)); r.outside = 50; r.on = false; CHECK(near_(settle(z, r, a_sale("a", 1, 10), 1, ev), 5000));

    Book two; two.uid = "2"; two.offers = {an_offer(1, Want::Any, 10), an_offer(2, Want::Ore, 10, 0, az.c_str()), an_offer(3, Want::Any, 5)};
    CHECK(say_yes(two, "a", 't', 1) == kYes && say_yes(two, "a", 't', 2) == kYes && say_yes(two, "a", 't', 3) == kFull);
    CHECK(near_(settle(two, {}, a_sale("a", 2000, 12), 1, ev), 6000));                 // each tonne for one job only: 10 for the ore, 2 for the other
    CHECK(two.tasks.size() == 1 && two.tasks[0].o.n == 1 && near_(progress(two.tasks[0]), 2) && two.past.size() == 1);

    Book l; l.uid = "l"; l.offers = {an_offer(1, Want::Loads, 2, 10), an_offer(2, Want::Big, 15)};
    say_yes(l, "a", 't', 1); say_yes(l, "a", 't', 2);
    CHECK(near_(settle(l, {}, a_sale("a", 2000, 9), 1, ev), 2250));
    settle(l, {}, a_sale("a", 2001, 12), 1, ev); CHECK(l.tasks.size() == 2 && progress(l.tasks[0]) == 1);
    settle(l, {}, a_sale("a", 2002, 16), 1, ev); CHECK(l.tasks.size() == 1 && l.past[0].o.want == Want::Big);
    settle(l, {}, a_sale("a", 2003, 12), 1, ev); CHECK(l.tasks.empty());

    Book m; m.uid = "m"; m.offers = {an_offer(1, Want::Mix, 10, 5, az.c_str(), "Dirt")}; say_yes(m, "a", 't', 1);
    Delivery d = a_sale("a", 2000, 12); d.ores["dirt"] = {60, 6}; d.money += 60; d.tonnes += 6;
    settle(m, {}, d, 1, ev); CHECK(m.tasks.empty() && near_(m.past[0].shares[0].t, 15));

    // a load-out truck: what lay in the hopper before the job was taken does not count for it
    Book h; h.uid = "h"; h.offers = {an_offer(1, Want::Any, 30)};
    add_lot(h, "a", {{"blue_ore_2", {0, 12}}}, 500); say_yes(h, "a", 't', 1); add_lot(h, "a", {{"blue_ore_2", {0, 10}}}, 1500);
    CHECK(near_(settle(h, {}, a_sale("a", 3000, 20, 500, "blue_ore_2", true), 1, ev), 8 * 500 + 12 * 250.0) && near_(progress(h.tasks[0]), 8));
    loaded(h, 2000); CHECK(progress(h.tasks[0]) == 0);   // before the truck: its ore is in the hopper again
    CHECK(near_(settle(h, {}, a_sale("a", 3000, 20, 500, "blue_ore_2", true), 1, ev), 8 * 500 + 12 * 250.0));
    CHECK(near_(settle(h, {}, a_sale("a", 3100, 20, 500, "blue_ore_2", true), 1, ev), 2.6 * 500 + 17.4 * 250.0));      // ore nobody saw going in is not for the job
}
static void jobs_time() {
    std::vector<Event> ev; const Market m = a_market();
    Book b; b.uid = "x"; pass_time(b, {}, m, 1000, 0, 1); b.offers.push_back(an_offer(50, Want::Any, 30, 0, "", "", 10)); b.people["a"].rep = 10;
    CHECK(say_yes(b, "a", 't', 50, 0, "", "", 1000) == kYes);
    int t = 1000; for (; t < 1000 + 9 * 3600; t += 60) pass_time(b, {}, m, t, 600, 1);
    CHECK(b.tasks.size() == 1);
    loaded(b, 5000); pass_time(b, {}, m, 5060, 600, 1); CHECK(b.tasks.size() == 1 && b.tasks[0].left == 10 * 3600 - 4060);      // the time it had then
    b.tasks[0].left = 3600;
    Book c = b; for (t = 5060; t < 5060 + 3900; t += 60) pass_time(c, {}, m, t, 600, 1);
    CHECK(c.tasks.size() == 1 && c.tasks[0].out > 0);    // time is up, but word of a sale can still be on its way
    { Book d = c; CHECK(near_(settle(d, {}, a_sale("a", d.tasks[0].out - 10, 30), 1, ev), 15000) && d.tasks.empty() && d.past.back().end == End::Done); }
    CHECK(near_(settle(c, {}, a_sale("a", c.tasks[0].out + 10, 30), 1, ev), 7500) && c.tasks.size() == 1);
    for (; t < 5060 + 5000; t += 60) pass_time(c, {}, m, t, 600, 1);
    CHECK(c.tasks.empty() && c.past.back().end == End::Late && near_(c.people["a"].rep, 8) && all_paid(c) == 0);
    c = b; JobRule calm; calm.deadlines = false; for (t = 5060; t < 60000; t += 60) pass_time(c, calm, m, t, 0, 1); CHECK(c.tasks.size() == 1);
    CHECK(bonus_rate(b.tasks[0].o, calm) < bonus_rate(b.tasks[0].o, {}));
    c = b; c.people["a"].rep = 0.5; CHECK(say_yes(c, "a", 'x', 50) == kYes && c.people["a"].rep == 0);      // never more than there is
    CHECK(say_yes(c, "a", 'x', 50) == kNoSuch && say_yes(c, "a", 't', 50) == kGone);
    c = b; CHECK(say_yes(c, "b", 'x', 50) == kNotYours);

    // a clean run
    Book k; k.uid = "k"; k.offers = {an_offer(1, Want::Clean, 20)}; Board bo; Row r; r.id = "a"; r.tips = 2; bo.rows = {r}; say_yes(k, "a", 't', 1);
    watch_spills(k, bo, 1, ev); settle(k, {}, a_sale("a", 2000, 15), 1, ev); CHECK(near_(progress(k.tasks[0]), 15));
    bo.rows[0].tips = 3; watch_spills(k, bo, 1, ev); CHECK(progress(k.tasks[0]) == 0 && k.tasks[0].round == 1);
    { Book q = k; Board qb = bo; qb.rows[0].tips = 2; watch_spills(q, qb, 1, ev); CHECK(near_(progress(q.tasks[0]), 15) && q.tasks[0].round == 0); }        // the spill was taken back
    settle(k, {}, a_sale("a", 2100, 15), 1, ev); bo.rows[0].dumps = 1; watch_spills(k, bo, 1, ev); CHECK(k.tasks.size() == 1 && k.tasks[0].round == 2);
    bo.rows[0].ways = 1; watch_spills(k, bo, 1, ev); CHECK(k.tasks.empty() && k.past[0].end == End::Spilled);
    Book n; n.uid = "n"; n.offers = {an_offer(1, Want::Clean, 20)}; say_yes(n, "a", 't', 1); Board e; watch_spills(n, e, 1, ev); Row f; f.id = "a"; f.tips = 1; e.rows = {f}; watch_spills(n, e, 1, ev); CHECK(n.tasks[0].round == 1);      // someone's very first spill

    // the size of a job makes the reputation, not how many
    Book s; s.uid = "s"; for (int i = 1; i <= 20; i++) { s.offers = {an_offer(i, Want::Any, 1)}; say_yes(s, "a", 't', i); settle(s, {}, a_sale("a", 2000 + i, 1), 1, ev); }
    CHECK(s.people["a"].done == 20 && near_(s.people["a"].rep, 10) && level_of(s.people["a"].rep) == 1);
}
static void jobs_firms() {
    std::vector<Event> ev;
    CHECK(clean_name("  Red   Rock \x01" "Co. ") == "Red Rock Co." && clean_name("ab").empty() && clean_name("...---").empty() && clean_name("\xE2\x80\xAE" "evil") == "evil" && clean_name("Fr\xC3\xA4" "se 3") == "Fr\xC3\xA4" "se 3");
    CHECK(clean_name(std::string(400, 'x')).size() == 24 && clean_name("<script>%n") == "scriptn" && clean_name("bad\xC3").size() == 3);
    Book b; b.uid = "x"; for (const char* p : {"a", "b", "c", "d"}) b.people[p].name = p;
    CHECK(say_yes(b, "a", 'c', 0, 2, "x") == kBadName && say_yes(b, "a", 'c', 0, 2, "Red Rock") == kYes && say_yes(b, "a", 'c', 0, 2, "Other") == kHasFirm && say_yes(b, "b", 'c', 0, 0, "red rock") == kNameTaken);
    const int f = b.firms.begin()->first;
    CHECK(say_yes(b, "b", 'y', f) == kNoSuch && say_yes(b, "a", 'i', 0, 0, "", "b") == kYes && say_yes(b, "b", 'y', f) == kYes);
    CHECK(say_yes(b, "c", 'j', f) == kYes && say_yes(b, "b", 'y', 0, 0, "", "c") == kNotYours && say_yes(b, "a", 'y', 0, 0, "", "c") == kYes && b.firms[f].members.size() == 3);
    b.offers = {an_offer(1, Want::Any, 30), an_offer(2, Want::Any, 30)}; b.offers[1].level = 2;
    CHECK(say_yes(b, "b", 't', 1, 1) == kNotYours && say_yes(b, "d", 't', 1, 1) == kNoFirm && say_yes(b, "a", 'r', 0, 2, "", "b") == kYes && say_yes(b, "b", 't', 1, 1) == kYes && say_yes(b, "a", 't', 2, 1) == kLevel);
    settle(b, {}, a_sale("a", 2000, 10), 1, ev); settle(b, {}, a_sale("b", 2000, 5), 1, ev);
    CHECK(say_yes(b, "b", 'l') == kYes && b.firms[f].members.size() == 2);             // gone, and still paid for what was brought
    settle(b, {}, a_sale("b", 2100, 5), 1, ev); settle(b, {}, a_sale("c", 2100, 40), 1, ev);
    CHECK(b.tasks.empty() && near_(b.pay.sums["a"], 1250) && near_(b.pay.sums["b"], 625) && near_(b.pay.sums["c"], 1875) && near_(all_paid(b), b.past[0].bonus) && near_(b.firms[f].rep, 15));
    CHECK(say_yes(b, "a", 'l') == kHandFirst && say_yes(b, "c", 'k', 0, 0, "", "a") == kNotYours && say_yes(b, "a", 'h', 0, 0, "", "c") == kYes && b.firms[f].members["c"].role == kOwner && b.firms[f].members["a"].role == kForeman);
    CHECK(say_yes(b, "a", 'z') == kNotYours && say_yes(b, "c", 'k', 0, 0, "", "a") == kYes && say_yes(b, "c", 'l') == kYes && b.firms.empty());

    Book o; o.uid = "o"; o.offers = {an_offer(1, Want::Any, 90)}; o.offers[0].worth = 1e6; say_yes(o, "n:Ann", 't', 1); settle(o, {}, a_sale("n:Ann", 2000, 10), 1, ev);
    rename_id(o, "n:Ann", "77"); settle(o, {}, a_sale("77", 2001, 80), 1, ev); CHECK(o.tasks.empty() && o.past[0].shares.size() == 1 && near_(o.pay.sums["77"], 11250));
}
static Book full_book() {
    Book b; b.uid = "abc"; b.pay.game = "game"; const Market m = a_market();
    for (int i = 0; i < 40; i++) { const std::string id = "765611980000000" + std::to_string(10 + i); b.people[id].name = "A player with a long name, number " + std::to_string(i); b.people[id].done = 3; b.pay.sums[id] = 12345.5; }
    pass_time(b, {}, m, 1000, 0, 1);
    int f = 0; for (auto& [id, p] : b.people) if (f < 16) { say_yes(b, id.c_str(), 'c', 0, f % 8, ("Company number " + std::to_string(f)).c_str()); f++; }
    int g = 0; for (auto& [id, p] : b.people) if (g++ >= 16) say_yes(b, id.c_str(), 'j', 1 + g % 16);
    int n = 100; std::vector<Event> ev;
    for (auto& [id, p] : b.people) if (n < 130) { b.offers.push_back(an_offer(n, Want::Any, 500)); say_yes(b, id.c_str(), 't', n); n++; settle(b, {}, a_sale(id.c_str(), 2000, 9), 1, ev); }
    for (int i = 0; i < 30; i++) { b.past.push_back(b.tasks[i % b.tasks.size()]); b.past.back().o.n = 200 + i; b.past.back().end = End::Done; b.past.back().parts.clear(); b.past.back().shares = {{"1", "A", 1, 2, 3}, {"2", "B", 1, 2, 3}}; }
    add_lot(b, "1", {{"blue_ore_2", {1, 3}}}, 900); note_cut(b, "1", 5, 900); b.decided["1"] = {{5, 1, 2}, {6, 0, -1}};
    return b;
}
static Book read_all(const std::string& t) { Book b; for (auto& f : split_lines(t, "j")) read_book_line(f, b); return b; }
static void jobs_text() {
    const Book b = full_book();
    const std::string t = write_book(b, true);
    const Book c = read_all(t);
    CHECK(write_book(c, true) == t && c.tasks.size() == b.tasks.size() && c.firms.size() == b.firms.size() && c.decided.at("1")[1].extra == -1 && c.past.size() == 30);
    std::set<std::string> here; for (auto& [id, p] : b.people) if (here.size() < 16) here.insert(id);
    const std::string s = write_book(b, false, &here);
    printf("   a full book: %zu bytes in the file, %zu in a message\n", t.size(), s.size());
    CHECK(s.size() < 40000);
    unsigned x = 7;                                      // damaged text must neither crash nor bring numbers that are none
    for (int i = 0; i < 3000; i++) {
        std::string d = t;
        for (int k = 0; k < 8; k++) { x = x * 1103515245 + 12345; const size_t at = x % d.size(); x = x * 1103515245 + 12345; if (x & 0x100000) d[at] = (char)(x >> 8); else d.erase(at, 1 + x % 40); }
        Book e = read_all(d);
        for (auto& [id, v] : e.pay.sums) CHECK(std::isfinite(v) && v >= 0);
        for (auto& j : e.tasks) CHECK(j.o.need[0] > 0 && std::isfinite(part_done(j)) && !offer_title(j.o).empty());
        std::vector<Event> ev; e.uid = "abc"; pass_time(e, {}, a_market(), e.clock + 60, 0, 1); settle(e, {}, a_sale("76561198000000010", e.clock, 9), 1, ev);
    }
}
static void jobs_tests() { jobs_offers(); jobs_counting(); jobs_time(); jobs_firms(); jobs_text(); }
