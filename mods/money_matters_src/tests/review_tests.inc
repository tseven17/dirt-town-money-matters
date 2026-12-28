// Faults an independent review of 1.5 found: money that got lost or came twice when a file went back, a game crashed or word came late.
#include "../core/save_watch.h"
static void write_account(Seat& s) { s.on_disk = s.account; s.d.account(true); }           // the game does, now and then, and the mod sees it
static void start_again(Seat& s, const std::string* jobs_file) {                 // the game was closed or crashed: the account is as it was written last. null: the jobs file is gone
    Desk n; if (jobs_file) CHECK(n.read(*jobs_file));
    n.me = s.id; n.name = s.d.name; s.said.clear();
    s.d = n; s.account = s.on_disk; s.d.account(false);
}
static void host_again(Crew& c, const std::string& file, int tick) {
    Desk n; CHECK(n.read(file)); n.me = "1"; n.name = "Hal"; n.begin_host("save", "other", tick, c.clock); n.rule = c.rule; n.on = true; c.host.d = n; c.tick = tick;
}
static void crash(Crew& c, int tick) {                                          // the host's game: its save, and its account, are the last ones written
    const std::string file = c.host.d.write(); start_again(c.host, &file);
    c.host.d.begin_host("save", "other", tick, c.clock); c.host.d.rule = c.rule; c.host.d.on = true; c.tick = tick; c.step(2);
}
static void after_crash_tests() {
    const std::string az = ore_name("blue_ore_2");
    {   // the ore comes back and so does the job; it is done once more and paid once
        Crew c; Offer o = an_offer(500, Want::Ore, 20, 0, az.c_str(), "", 60); o.grade = Grade::Rush; c.offer(o); c.take(c.host, 500); c.sell(c.host, 10); c.step(5);
        write_account(c.host); const int save = c.tick; const double had = c.host.account, left = c.host.d.book.tasks[0].left, bonus = 10000.0 * c.host.d.book.tasks[0].o.rate / 100; CHECK(near_(had, 5000));
        c.step(60); c.sell(c.host, 10); c.step(5); CHECK(near_(c.host.account, 10000 + bonus) && c.host.d.book.past.size() == 1);
        for (int i = 0; i < 3; i++) {                    // as often as it crashes
            crash(c, save); CHECK(near_(c.host.account, 5000) && c.host.d.book.tasks.size() == 1 && c.host.d.book.past.empty() && near_(progress(c.host.d.book.tasks[0]), 10));
            CHECK(std::fabs(c.host.d.book.tasks[0].left - left) <= 2 * 60 && c.host.d.total().done == 0 && c.host.d.total().rush == 0 && c.host.d.total().rep == 0 && c.host.d.total().bonus == 0);
            c.sell(c.host, 10); c.step(5); CHECK(near_(c.host.account, 10000 + bonus) && c.host.d.total().done == 1 && c.host.d.total().rush == 1);
        }
        // the account was written: loading the older save changes nothing, the job stays done and is not paid again
        write_account(c.host); CHECK(c.host.d.write().find("jP\t") == std::string::npos);
        crash(c, save); CHECK(near_(c.host.account, 10000 + bonus) && c.host.d.book.tasks.empty() && c.host.d.book.past.size() == 1);
    }
    {   // two jobs, and only the second is lost; a crash after a save that has the job's ore leaves it done, and pays it
        Crew c; c.offer(an_offer(500, Want::Any, 10)); c.take(c.host, 500); c.sell(c.host, 10); c.step(2); write_account(c.host); const int save = c.tick; const double had = c.host.account;
        c.offer(an_offer(501, Want::Any, 10)); c.take(c.host, 501); c.sell(c.host, 10); c.step(2); const double all = c.host.account;
        crash(c, save - 60); CHECK(near_(c.host.account, had) && c.host.d.book.tasks.size() == 1 && c.host.d.book.tasks[0].o.n == 501 && c.host.d.book.past.size() == 1);
        c.sell(c.host, 10); c.step(2); CHECK(near_(c.host.account, all));
        const double bonus = c.host.d.book.past.back().bonus; crash(c, c.tick); CHECK(near_(c.host.account, had + bonus) && c.host.d.book.tasks.empty() && c.host.d.book.past.size() == 2);
    }
    {   // done by two: the other's account has its bonus, so it stays done and nobody is paid twice
        Crew c; c.join(c.a); c.step(3); Ask q; q.what = 'c'; q.text = "Red Rock"; c.host.d.ask(q, c.clock); c.step(2); q = {}; q.what = 'i'; q.who = "2"; c.host.d.ask(q, c.clock); c.step(2);
        q = {}; q.what = 'y'; q.n = c.a.d.book.firms.begin()->first; c.a.d.ask(q, c.clock); c.step(2); write_account(c.host); const int save = c.tick;
        c.offer(an_offer(500, Want::Any, 20)); c.take(c.host, 500, 1); c.sell(c.a, 10); c.step(2); c.sell(c.host, 10); c.step(3); const double guest = c.a.account; CHECK(c.host.d.book.past.size() == 1);
        crash(c, save); c.step(5); CHECK(c.host.d.book.tasks.empty() && c.host.d.book.past.size() == 1 && near_(c.a.account, guest));
        // alone for the company: the company's record goes back too
        c.offer(an_offer(502, Want::Any, 10)); c.take(c.host, 502, 1); write_account(c.host); const int then = c.tick; const Firm f = c.host.d.book.firms.begin()->second;
        c.step(); c.sell(c.host, 10); c.step(2); const double all = c.host.account; CHECK(c.host.d.book.firms.begin()->second.done == f.done + 1);
        crash(c, then); const Firm& g = c.host.d.book.firms.begin()->second; CHECK(g.done == f.done && near_(g.rep, f.rep) && near_(g.bonus, f.bonus) && c.host.d.book.tasks.size() == 1);
        c.sell(c.host, 10); c.step(2); CHECK(near_(c.host.account, all));
    }
}
static void review_tests() {
    after_crash_tests();
    SaveWatch w; w.begun("a.save"); CHECK(w.ended(false).empty() && w.ended(true).empty()); w.begun("b.save"); CHECK(w.ended(true) == "b.save" && w.ended(true).empty()); w.begun("c.save"); w.forget(); CHECK(w.ended(true).empty());
    const std::string az = ore_name("blue_ore_2");
    {   // 1: the host's game crashed before it wrote its file, after a guest was paid: what comes from then on is paid
        Crew c; c.join(c.a); c.step(3); c.offer(an_offer(500, Want::Any, 1000)); c.take(c.a, 500);
        const std::string file = c.host.d.write();
        c.sell(c.a, 10); c.step(2); CHECK(near_(c.a.account, 5000));
        const std::string late = c.host.d.say({"1", "2"});
        host_again(c, file, c.tick); c.step(3); CHECK(near_(c.a.account, 5000));
        c.sell(c.a, 40); c.step(3); CHECK(near_(c.a.account, 25000));
        // word from before the crash comes late, more than once: nothing twice, nothing lost
        for (int i = 0; i < 3; i++) { c.a.d.hear_host(late, c.clock); c.a.pay(); c.step(); } CHECK(near_(c.a.account, 25000));
        c.sell(c.a, 10); c.step(3); CHECK(near_(c.a.account, 30000));
        // the host starts again with a file that is all right: nothing is paid again
        for (int i = 0; i < 3; i++) { host_again(c, c.host.d.write(), c.tick); c.step(3); } CHECK(near_(c.a.account, 30000));
        write_account(c.a); const std::string mine = c.a.d.write(); start_again(c.a, &mine); c.leave(c.a); c.join(c.a); c.step(3); CHECK(near_(c.a.account, 30000));
    }
    {   // 1: the guest's jobs file is gone, the scores file is not
        Crew c; c.join(c.a); c.step(3); c.sell(c.a, 10); c.step(60, false); CHECK(near_(c.a.account, 5000)); write_account(c.a);
        c.leave(c.a); start_again(c.a, nullptr); c.join(c.a); c.step(3); c.sell(c.a, 10); c.step(60, false); CHECK(near_(c.a.account, 10000));
        c.step(60); CHECK(near_(c.a.account, 10000));
    }
    {   // 3: who comes back without the mod is paid in full; who left with it is not, until then
        Crew c; c.join(c.a); c.step(3); CHECK(near_(c.host.d.part_of_truck(a_sale("2", c.tick, 10), 1), 2500));
        c.leave(c.a); c.step(3); CHECK(near_(c.host.d.part_of_truck(a_sale("2", c.tick, 10), 1), 2500));
        c.here["2"] = "Ann"; c.step(3); CHECK(near_(c.host.d.part_of_truck(a_sale("2", c.tick, 10), 1), 5000) && near_(c.host.d.nobodys(100, "2"), 100));
        host_again(c, c.host.d.write(), c.tick); CHECK(!c.host.d.knowing().count("2"));
        Desk e; e.me = "2"; e.begin_guest(); e.real = false; CHECK(e.say({}).find("jk") == std::string::npos);       // the editor's test drive knows of none
    }
    {   // 3: a sale in time whose word is late is waited for: the job is done, not out of time
        Crew c; c.join(c.a); c.step(3); Offer o = an_offer(500, Want::Any, 10, 0, "", "", 10); o.ticks = 30 * 60; c.offer(o); c.take(c.a, 500);
        c.sell(c.a, 10); c.step(70, false); CHECK(c.host.d.book.tasks.size() == 1); c.step(60, false); CHECK(c.host.d.book.tasks.empty() && c.host.d.book.past.back().end == End::Done);
    }
    {   // 4: the price changes between the sale and its word
        Crew c; c.join(c.a); c.step(3); c.offer(an_offer(500, Want::Ore, 100, 0, az.c_str())); c.take(c.a, 500);
        c.sell(c.a, 10); c.prices["blue_ore_2"].value = 900; c.step(2); CHECK(near_(progress(c.host.d.book.tasks[0]), 10));
        c.sell(c.a, 10); c.step(2); CHECK(near_(progress(c.host.d.book.tasks[0]), 20));
    }
    {   // 5: paid without word, the host is back, the guest's game crashes before the account is written: once more, not twice
        Crew c; c.join(c.a); c.step(3); c.offer(an_offer(500, Want::Any, 1000)); c.take(c.a, 500); write_account(c.a); CHECK(near_(c.a.account, 0));
        c.sell(c.a, 10); c.step(60, false); CHECK(near_(c.a.account, 5000)); c.step(3); CHECK(near_(c.a.account, 5000));
        const std::string mine = c.a.d.write(); c.leave(c.a); start_again(c.a, &mine); c.join(c.a); c.step(5);
        CHECK(near_(c.a.account, 2500));                 // the other half was the game's own pay, lost with the account
        c.sell(c.a, 10); c.step(3); CHECK(near_(c.a.account, 7500)); write_account(c.a);
        const std::string then = c.a.d.write(); c.leave(c.a); start_again(c.a, &then); c.join(c.a); c.step(5); CHECK(near_(c.a.account, 7500));
    }
    {   // 6: more saves than the file holds: those with nothing in them go first, then the oldest
        Desk d; d.me = "1"; long long t = 1000;
        auto uid = [](int i) { return std::to_string(i * 7919 % 10007) + "u"; };
        for (int i = 0; i < 900; i++) { d.begin_host(uid(i), "g" + std::to_string(i), -1, t += 100); d.on = true; if (i % 2) { d.book.people["1"].done = 1; d.book.pay.sums["1"] = i; } }
        d.end(); Desk r; CHECK(r.read(d.write()));
        size_t new_ones = 0, empty = 0; for (int i = 400; i < 900; i++) if (const auto k = r.kept.find(uid(i)); i % 2) new_ones += k != r.kept.end() && k->second.pay.sums["1"] == i;
        for (auto& [u, b] : r.kept) empty += b.pay.sums.empty();
        CHECK(new_ones == 250 && empty <= 20 && r.kept.size() <= 330 && d.kept.size() <= 330);
    }
    std::vector<Event> ev; const Market m = a_market();
    {   // 7: an older save brings the time back with the progress, and a newer one takes it again
        Book b; b.uid = "x"; pass_time(b, {}, m, 1000, 0, 1); b.offers.push_back(an_offer(50, Want::Any, 30, 0, "", "", 30)); CHECK(say_yes(b, "a", 't', 50, 0, "", "", 1000) == kYes);
        int t = 1000; for (; t <= 1000 + 25 * 3600; t += 60) pass_time(b, {}, m, t, 0, 1); t -= 60;
        settle(b, {}, a_sale("a", t, 9), 1, ev); CHECK(near_(b.tasks[0].left, 5 * 3600));
        Book o = b; loaded(o, 4600); CHECK(progress(o.tasks[0]) == 0 && near_(o.tasks[0].left, 29 * 3600));
        loaded(o, t); CHECK(near_(o.tasks[0].left, 5 * 3600));                      // no time won by going there and back
        loaded(o, t + 6 * 3600); CHECK(o.tasks[0].out == t + 5 * 3600);
        loaded(o, 4600); CHECK(!o.tasks[0].out && near_(o.tasks[0].left, 29 * 3600));
        loaded(b, 500); CHECK(near_(b.tasks[0].left, 30 * 3600));                   // from before it was taken: all of it, never more
    }
    {   // 8: tipped into the load-out in time, sold by the truck later
        Book b; b.uid = "x"; pass_time(b, {}, m, 1000, 0, 1); b.offers.push_back(an_offer(50, Want::Any, 20, 0, "", "", 10)); say_yes(b, "a", 't', 50, 0, "", "", 1000);
        int t = 1000; for (; t < 1000 + 9 * 3600; t += 60) pass_time(b, {}, m, t, 0, 1);
        add_lot(b, "a", {{"blue_ore_2", {0, 12}}}, t); for (; t < 1000 + 11 * 3600; t += 60) pass_time(b, {}, m, t, 0, 1);
        CHECK(b.tasks.size() == 1 && b.tasks[0].out > 0); add_lot(b, "a", {{"blue_ore_2", {0, 12}}}, t);
        Book c = b; CHECK(near_(settle(c, {}, a_sale("a", t + 60, 24, 500, "blue_ore_2", true), 1, ev), 12 * 500 + 12 * 250.0) && near_(progress(c.tasks[0]), 12));      // not what came after it
        pass_time(c, {}, m, t + 120, 0, 1); CHECK(c.tasks.empty() && c.past.back().end == End::Late);        // nothing more can come
        for (; t < 1000 + 21 * 3600; t += 60) pass_time(b, {}, m, t, 0, 1); CHECK(b.tasks.empty());         // no truck came: not for ever
        Book q; q.uid = "q"; q.tasks = {Task{an_offer(1, Want::Any, 9, 0, "", "", 10), "a"}}; q.tasks[0].tick = 10; add_lot(q, "a", {{"dirt", {0, 1}}}, 100); q.tasks[0].out = 200; add_lot(q, "a", {{"dirt", {0, 1}}}, 300); CHECK(q.lots.size() == 2);
    }
    {   // Steam names a player late: what is theirs under the first name stays theirs, the company too
        Book b; b.uid = "x"; pass_time(b, {}, m, 1000, 0, 1); b.offers.push_back(an_offer(50, Want::Any, 10));
        CHECK(say_yes(b, "n:Tess", 'c', 0, 1, "Red Rock") == kYes && say_yes(b, "n:Tess", 't', 50, 1) == kYes); settle(b, {}, a_sale("n:Tess", 1100, 10), 1, ev); CHECK(b.past.size() == 1);
        Firm& f = b.firms.begin()->second; f.invited["n:Bo"] = f.asking["n:Bo"] = "Bo";
        rename_id(b, "n:Tess", "7"); rename_id(b, "n:Bo", "8");
        CHECK(firm_of(b, "7") && !firm_of(b, "n:Tess") && f.members.size() == 1 && f.members["7"].role == kOwner && f.invited.count("8") && f.asking.count("8") && f.invited.size() == 1 && f.asking.size() == 1);
        CHECK(b.past[0].who == "7" && b.past[0].shares[0].id == "7" && b.past[0].parts[0].id == "7");
    }
    {   // the trucks' sums and the first word of a game that is not known yet
        PayTaken t; PayList l{"g", true, {{"me", 900}}, {{"me", 100}}, 10, {{"me", 100}}};
        CHECK(t.due(l, "me") == 800); l.run = 11; l.sums["me"] = l.from["me"] = l.joined["me"] = 400; CHECK(t.due(l, "me") == 0); l.sums["me"] = 650; CHECK(t.due(l, "me") == 250 && t.due(l, "me") == 0);
        PayList old = l; old.run = 10; old.sums["me"] = 5000; CHECK(t.due(old, "me") == 0 && t.due(l, "me") == 0); old.run = 12; old.from.clear(); CHECK(t.due(old, "me") == 0);
        l.run = 13; l.from["me"] = 650; l.sums["me"] = 700; CHECK(t.due(l, "me") == 50);
        // a crash after the sum went back: only what was really lost comes again
        PayTaken p; PayList s{"g", true, {{"me", 900}}, {{"me", 800}}, 1, {{"me", 0}}}; CHECK(p.due(s, "me", true) == 100);
        s = {"g", true, {{"me", 600}}, {{"me", 400}}, 2, {{"me", 400}}}; CHECK(p.due(s, "me", true) == 200 && p.lost() && p.due(s, "me", true) == 300);
        Store a, b; a.pay = l; CHECK(read_message(write_message(nullptr, {}, &a), b) && b.pay.run == 13 && b.pay.from["me"] == 650);
        a = {}; a.taken = t; CHECK(read_store(write_store(a), b) && b.taken.sums == t.sums && b.taken.runs == t.runs);
        PayTaken full; for (int i = 0; i < 700; i++) { PayList g{"g" + std::to_string(i), true, {{"me", 5}}, {{"me", 0}}, i + 1, {}}; g.from["me"] = 0; full.due(g, "me"); } CHECK(full.sums.size() <= 500 && full.sums.count("g699 me") && !full.sums.count("g1 me"));
    }
}
