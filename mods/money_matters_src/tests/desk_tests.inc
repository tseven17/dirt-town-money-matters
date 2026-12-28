// A host's game and its guests' games, each with its own desk and account, and what they tell each other.
struct Seat {
    Desk d; double account = 0, on_disk = 0; std::string id;
    std::vector<std::string> said;
    void hear_news() { for (auto& n : d.news) said.push_back(n.text); d.news.clear(); }
    void pay() { account += d.due(true); hear_news(); }
    bool told(const char* what) const { for (auto& s : said) if (s.find(what) != std::string::npos) return true; return false; }
};
struct Crew {
    Seat host, a, b;
    std::vector<Seat*> guests;
    Store store; Board board; JobRule rule;
    int tick = 1000; long long clock = 1700000000;
    std::map<std::string, std::string> here{{"1", "Hal"}};
    size_t most = 0;
    Ores prices{{"blue_ore_2", {500, 1}}, {"dirt", {10, 1}}};
    Crew() {
        host.id = host.d.me = "1"; host.d.name = "Hal"; host.d.begin_host("save", "sums", -1); host.d.rule = rule; host.d.on = true;
        a.id = a.d.me = "2"; b.id = b.d.me = "3"; a.d.name = "Ann"; b.d.name = "Bo";
        board.uid = "save"; board.rows.resize(3); for (int i = 0; i < 3; i++) board.rows[i].id = std::to_string(i + 1);
        step(); host.pay();
    }
    void join(Seat& s) { s.d.begin_guest(); guests.push_back(&s); here[s.id] = s.d.name; }
    void leave(Seat& s) { s.d.end(); s.pay(); std::erase(guests, &s); here.erase(s.id); }
    void step(int seconds = 1, bool link = true) {
        for (int i = 0; i < seconds; i++) {
            tick += 60; clock++;
            host.d.pass(tick, clock, here, store, &board);
            for (Seat* g : guests) g->d.pass(tick - 7, clock, {}, store, nullptr);
            if (link) talk();
            host.pay(); for (Seat* g : guests) g->pay();
        }
    }
    void talk() {
        std::set<std::string> ids; for (auto& [i, n] : here) ids.insert(i);
        for (Seat* g : guests) host.d.hear_guest(g->d.say({}), g->id, g->d.name, clock, prices);
        const std::string t = host.d.say(ids); most = std::max(most, t.size());
        for (Seat* g : guests) g->d.hear_host(t, clock);
    }
    void sell(Seat& s, double t, const char* ore = "blue_ore_2", bool seen = true, double lie = 0) {       // what main.cpp does around the game's booking
        const double price = prices[ore].value;
        Delivery d; d.tick = tick; d.id = s.id; d.name = s.d.name; d.tonnes = t; d.money = t * price; d.ores[ore] = {d.money, t};
        const double k = s.d.keep(clock), paid = d.money * k;
        s.account += paid;
        Delivery told = d; if (lie > 0) { told.ores.clear(); told.ores["blue_ore_2"] = {lie * 500, lie}; }
        s.account += s.d.own_sale(told, paid, k < 1, clock);
        if (&s != &host && seen) { d.ores.clear(); d.tick = tick; host.d.peer_sale(d, &prices); }
        s.hear_news();
    }
    void take(Seat& s, int n, int firm = 0) { Ask q; q.what = 't'; q.n = n; q.a = firm; s.d.ask(q, clock); step(2); }
    void offer(Offer o) { host.d.book.offers.push_back(o); }
};
static void desk_tests() {
    const std::string az = ore_name("blue_ore_2");
    {   // alone
        Crew c; c.sell(c.host, 10); CHECK(near_(c.host.account, 2500) && c.host.told("outside a job"));
        c.offer(an_offer(500, Want::Ore, 20, 0, az.c_str())); c.take(c.host, 500);
        c.sell(c.host, 10); CHECK(near_(c.host.account, 7500)); c.sell(c.host, 10); c.step();
        CHECK(near_(c.host.account, 2500 + 10000 + 2500) && c.host.told("Job done"));
        c.step(50); CHECK(near_(c.host.account, 15000));
        // the game is loaded again from before the job: it is not paid twice
        const std::string file = c.host.d.write();
        Desk n; CHECK(n.read(file)); n.me = "1"; n.name = "Hal"; n.begin_host("save", "other", 1200); n.rule = c.rule; n.on = true; c.host.d = n; c.tick = 1200; c.step(5);
        CHECK(near_(c.host.account, 15000) && c.host.d.book.past.size() == 1 && c.host.d.book.pay.game == "sums" && c.host.d.total().done == 1);
        c.host.d.on = false; c.sell(c.host, 10); CHECK(near_(c.host.account, 20000));
        c.host.d.on = true; c.host.d.real = false; c.sell(c.host, 10); CHECK(near_(c.host.account, 25000));       // the editor's test drive
    }
    {   // two guests
        Crew c; c.join(c.a); c.join(c.b);
        c.sell(c.a, 10); CHECK(near_(c.a.account, 5000));                               // the host has not said a word yet: in full
        c.step(3); CHECK(near_(c.a.account, 5000));
        c.sell(c.a, 10); c.step(2); CHECK(near_(c.a.account, 7500) && c.a.told("outside a job") && near_(c.host.account, 0) && near_(c.b.account, 0));
        c.offer(an_offer(500, Want::Ore, 20, 0, az.c_str())); c.take(c.a, 500);
        CHECK(c.a.told("Job taken") && c.host.d.book.tasks.size() == 1 && c.a.d.book.tasks.size() == 1);
        c.sell(c.a, 10); CHECK(near_(c.a.account, 10000)); c.step(2); CHECK(near_(c.a.account, 12500));
        c.sell(c.a, 1000, "dirt", true, 1000); c.step(2);                               // dirt that it calls azurite
        CHECK(near_(progress(c.host.d.book.tasks[0]), 10) && near_(c.a.account, 17500));
        c.sell(c.a, 10, "blue_ore_2", false); c.step(60);                               // a sale the host never saw: paid in full, counts for nothing
        CHECK(near_(progress(c.host.d.book.tasks[0]), 10) && near_(c.a.account, 22500));
        // the connection breaks: full pay after a while, and nothing twice when it comes back
        c.sell(c.a, 10); c.step(60, false); CHECK(near_(c.a.account, 27500));
        c.step(5); CHECK(near_(c.a.account, 30000) && c.host.d.book.tasks.empty() && c.a.told("Job done"));      // the job's bonus, and the sale is not paid again
        c.step(200); CHECK(near_(c.a.account, 30000));
        // leaving with a sale on its way
        c.sell(c.b, 10); c.leave(c.b); CHECK(near_(c.b.account, 5000)); c.join(c.b); c.step(60); CHECK(near_(c.b.account, 5000));
        // the host stops talking: sales are paid in full at once
        c.step(25, false); c.sell(c.b, 10); CHECK(near_(c.b.account, 10000));
    }
    {   // a company
        Crew c; c.join(c.a); c.join(c.b); c.step(3);
        Ask q; q.what = 'c'; q.text = "Red Rock"; q.a = 3; q.b = 1; c.a.d.ask(q, c.clock); c.step(2);
        CHECK(c.b.d.book.firms.size() == 1 && c.b.d.book.firms.begin()->second.name == "Red Rock");
        q = {}; q.what = 'i'; q.who = "3"; c.a.d.ask(q, c.clock); c.step(2); q = {}; q.what = 'y'; q.n = c.b.d.book.firms.begin()->first; c.b.d.ask(q, c.clock); c.step(2);
        CHECK(firm_of(c.host.d.book, "3") && c.host.d.book.firms.begin()->second.members.size() == 2);
        c.offer(an_offer(500, Want::Any, 40)); c.take(c.a, 500, 1); CHECK(c.b.told("took a job for the company"));
        c.sell(c.b, 10); c.step(2); CHECK(near_(c.b.account, 5000));
        c.leave(c.b);                                    // their share waits for them
        c.sell(c.a, 30); c.step(3); CHECK(near_(c.a.account, 15000 + 3750) && near_(c.b.account, 5000));
        c.join(c.b); c.step(3); CHECK(near_(c.b.account, 6250)); c.step(30); CHECK(near_(c.b.account, 6250));
        // the host's game crashes and goes on from an earlier save
        const std::string file = c.host.d.write(); Desk n; CHECK(n.read(file)); n.me = "1"; n.name = "Hal"; n.begin_host("save", "x", 1100); n.on = true; c.host.d = n; c.tick = 1100;
        c.step(30); CHECK(near_(c.b.account, 6250) && near_(c.a.account, 18750));
    }
    {   // a host with the version before: nobody holds anything back
        Crew c; c.a.d.begin_guest(); c.a.d.hear_host("MoneyMatters 1\nN\tx\n", c.clock); CHECK(!c.a.d.on && c.a.d.keep(c.clock) == 1); c.sell(c.a, 10, "blue_ore_2", false); CHECK(near_(c.a.account, 5000));
        // and a guest without the mod, or with the version before: their truck part is not cut
        Delivery d = a_sale("9", c.tick, 10); CHECK(near_(c.host.d.part_of_truck(d, 1), 5000)); d.id = "1"; CHECK(near_(c.host.d.part_of_truck(d, 1), 2500));
        // a crash with a sale on its way: paid with the next start
        c.join(c.b); c.step(3); c.sell(c.b, 10); CHECK(near_(c.b.account, 2500)); const std::string file = c.b.d.write(); Desk n; CHECK(n.read(file)); n.me = "3"; c.b.d = n; c.b.pay(); CHECK(near_(c.b.account, 5000)); c.b.pay(); CHECK(near_(c.b.account, 5000));
        Desk e; CHECK(!e.read("rubbish") && !e.read("") && e.read("MoneyMattersJobs 1\n"));
    }
    {   // a full save's message; damaged ones
        Crew c; c.join(c.a); c.step(3); const std::string g = c.host.d.book.pay.game; c.host.d.book = full_book(); c.host.d.book.pay.game = g; c.step(3); CHECK(c.most < 40000 && c.a.d.on && c.a.d.book.firms.size() == 16);
        const std::string t = c.host.d.say({"1", "2"}), s = c.a.d.say({}) + "ja\t99999999999999999\tc\t1\t99\t-5\t" + std::string(3000, 'x') + "\t2\njq\t5\t1e300\tnan\t-1\n";
        unsigned x = 3;
        for (int i = 0; i < 2000; i++) for (int side = 0; side < 2; side++) {
            std::string d = side ? s : t; if (d.empty()) continue;
            for (int k = 0; k < 6; k++) { x = x * 1103515245 + 12345; d[x % d.size()] = (char)(x >> 16); }
            if (side) c.host.d.hear_guest(d, "2", "Ann", c.clock, c.prices); else { Desk e; e.me = "2"; e.begin_guest(); e.hear_host(d, c.clock); CHECK(std::isfinite(e.due())); }
        }
        CHECK(c.host.d.book.firms.size() <= 16 && std::isfinite(c.host.account));
    }
}
