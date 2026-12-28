// Badges, shown names, and what of a card goes into the file and to others.
#include "awards.h"
#include <set>

static Badge badge_(const Profile& p, const char* id, bool own = true) { return badges_of(p, own)[award_index(id)]; }

static void awards() {
    std::set<std::string> ids;
    for (auto& k : award_kinds()) {
        CHECK(ids.insert(k.id).second && strlen(k.id) < 20 && strchr("$thkn", k.unit) && k.at[0] > 0);
        for (int s = 1; s < k.steps(); s++) CHECK(k.at[s] > k.at[s - 1]);
        for (int s = 1; s <= k.steps(); s++) CHECK(award_text(k, s).find('#') == std::string::npos && award_text(k, s).size() < 80);
    }
    CHECK(award_kinds().size() == 46 && award_index("nonsense") == -1);
    CHECK(award_text(award_kinds()[award_index("earned")], 2) == "Earn $1,000,000 in all games together" && award_text(award_kinds()[award_index("shared")], 1) == "Deliver in a game with others" &&
          award_text(award_kinds()[award_index("cheered")], 1) == "Be cheered on once" && award_text(award_kinds()[award_index("crew")], 1) == "Play with someone else" && award_text(award_kinds()[award_index("dig")], 1) == "Dig for 1 hour");
    CHECK(award_progress(award_kinds()[award_index("tonnes")], 412.7, 2) == "412 of 1,000 t" && award_progress(award_kinds()[award_index("hours")], 9.97, 1) == "9.9 of 10 hours" && award_progress(award_kinds()[award_index("first")], 7, 1) == "1 of 1");
    // a new player has nothing, and nothing divides by nothing
    { Profile n; CHECK(best_first(badges_of(n, true)).empty() && next_goals(badges_of(n, true)).size() == award_kinds().size() - 1 && give_awards(n, 5).empty() && n.deeds.told && n.awards.empty()); }
    // the first time everything that is proven is given, without a date; later ones have theirs
    Profile p; p.id = "1"; p.name = "Ann"; p.money = 2e5; p.loads = 120; p.tonnes = 412; p.hours = 60; p.best_sale = 8000; p.maps = 2;
    p.machines = {{"dozer", 51, 1, 0}, {"mj_wp25", 8, 0, 12, "MJ WP25", 0}, {"x", 0.5, 0, 0}};
    const auto first = give_awards(p, 1000);
    CHECK(first.size() == 9 && p.awards["earned"].step == 1 && p.awards["loads"].step == 2 && p.awards["loads"].when[1] == 0 && p.awards["friend"].step == 2 && p.awards["oops"].step == 1 && p.awards["maps"].step == 1);
    CHECK(give_awards(p, 2000).empty());
    p.money = 1e6; auto more = give_awards(p, 3000);
    CHECK(more.size() == 1 && more[0].step == 2 && p.awards["earned"].when[0] == 0 && p.awards["earned"].when[1] == 3000 && badge_(p, "earned").when == 3000);
    CHECK(near_(badge_(p, "tonnes").part, (412 - 100) / 900.0) && badge_(p, "tonnes").next == 1000 && badge_(p, "first").next == 0);
    // earned stays earned: a board was removed, an older save loaded
    p.money = 10; p.loads = 1; CHECK(give_awards(p, 4000).empty() && badge_(p, "earned").step == 2 && badge_(p, "loads").step == 2 && badge_(p, "earned").part == 0);
    p.money = 1e6; CHECK(give_awards(p, 4100).empty());                      // and is not given twice
    // jumping two steps at once is one badge
    p.best_game = 3e5; more = give_awards(p, 5000); CHECK(more.size() == 1 && more[0].step == 2 && p.awards["game"].when[0] == 5000 && p.awards["game"].when[1] == 5000);
    CHECK(best_first(badges_of(p, true))[0].when == 5000 && best_first(badges_of(p, true))[0].step == 2);

    // the file and the message: everything comes back; a card goes out without what is only for its own game
    p.ups_known = true; p.ups[0] = 2; p.ups[4] = 10; p.work.add(Job::Dig, "mj_wp25", {4000, 12, 0}); for (int i = 0; i < 9; i++) p.work.add(Job::Travel, "m" + std::to_string(i), {10. + i, 0, 100}); p.work.add(Job::Foot, "", {50, 0, 60});
    p.here[(int)Job::Dig] = 77; p.types = {{0, 8}, {2, 51}}; p.deeds.run = 3; p.deeds.run_best = 12; p.deeds.cheering = 4; p.deeds.upright_best = 2.5; p.deeds.recoveries = 12;
    Store s; s.profiles["1"] = p;
    Board& bd = start_game(s, "C:/a.save", "Valley", -1, 1, "u1"); bd.work.add(Job::Push, "dozer", {500, 30, 200});
    Store t; CHECK(read_store(write_store(s), t) && write_store(t) == write_store(s));
    const Profile& q = t.profiles["1"];
    CHECK(q.machines.size() == 3 && q.machines[1].shown == "MJ WP25" && q.machines[1].type == 0 && q.awards.at("earned").when[1] == 3000 && q.ups_known && q.ups[4] == 10 && q.deeds.run_best == 12 && q.deeds.told && q.deeds.recoveries == 12);
    CHECK(near_(q.work.all[0].s, 4000) && q.work.by[(int)Job::Travel].size() == 9 && near_(q.work.all[(int)Job::Foot].m, 60) && near_(q.types.at(2), 51) && t.boards.size() == 1 && near_(t.boards[0].work.all[(int)Job::Push].t, 30));
    const std::string msg = write_message(&s.boards[0], {&s.profiles["1"]});
    Store m; CHECK(read_message(msg, m) && m.profiles["1"].here[0] == 77 && !m.profiles["1"].deeds.told && m.profiles["1"].work.by[(int)Job::Travel].size() == 3 && near_(m.profiles["1"].work.all[(int)Job::Travel].s, p.work.all[(int)Job::Travel].s) && !m.boards[0].work.any());
    CHECK(badge_(m.profiles["1"], "earned", false).step == 2 && badge_(m.profiles["1"], "earned", false).when == 3000 && badge_(m.profiles["1"], "clean", false).step == 0);
    // what an older version does with it: it reads the first fields and skips the letters it does not know. What it sends back has none of this
    {   std::string old; std::istringstream in(msg); for (std::string l; std::getline(in, l);) { if (l[0] == 'A' || l[0] == 'K' || l[0] == 'D' || l[0] == 'Y' || l[0] == 'y' || l[0] == 'Z') continue; if (l[0] == 'M' && l[1] == '\t') { size_t i = 0; for (int f = 0; f < 5; f++) i = l.find('\t', i + 1); l = l.substr(0, i); } old += l + "\n"; }
        Store o; CHECK(read_message(old, o)); const Profile& c = o.profiles["1"];
        CHECK(c.machines.size() == 3 && machine_name(c.machines[1]) == "Mj Wp25" && machine_name(c.machines[0]) == "Dozer" && !c.ups_known && !c.work.any() && c.awards.empty());
        CHECK(badge_(c, "earned", false).step == 2 && badge_(c, "earned", false).when == 0 && badge_(c, "hours", false).step == 1 && parts_of(c.work, c.hours).size() == 1 && trade_of(c).empty()); }       // its figures still prove what they prove
    // a message made to do harm: steps, levels, seconds and names out of all bounds
    {   Store h; std::string bad = "MoneyMatters 1\nF\t5\tEve\t1\t1\t1\t1\t1\nA\tearned\t99\t-5\t1\t1\nA\tnonsense\t3\t1\t1\t1\nK\t99\t-4\t1\t1\t1\t1\t1\t1\nY\t99\t5\t5\t5\nY\t0\t-5\tnan\t1e300\nY\t-1\t5\t5\t5\ny\t0\tx\tinf\t0\t0\nD\t-3\t5\nZ\t1\nM\ta\t1\t1\t1\t" + std::string(190, 'n') + "\t7777\n";
        for (int i = 0; i < 500; i++) bad += "A\tz" + std::to_string(i) + "\t1\t1\t1\t1\n";
        CHECK(read_message(bad, h)); const Profile& e = h.profiles["5"];
        CHECK(e.awards.at("earned").step == 3 && e.awards.size() <= 100 && e.ups[0] == 10 && e.ups[1] == 0 && e.work.all[0].s == 0 && e.work.all[0].m == 0 && e.types.empty() && e.machines[0].shown.size() == 60);
        CHECK(badges_of(e, false).size() == award_kinds().size() && class_name(e.machines[0].type)); }
    // sixteen full cards fit in a message
    {   Store many; std::vector<const Profile*> all; for (int i = 0; i < 16; i++) { Profile f = p; f.id = std::to_string(i); for (auto& k : award_kinds()) f.awards[k.id] = {3, {1766800000, 1766800000, 1766800000}}; for (int n = 0; n < 300; n++) f.machines.push_back({"some_long_machine_name_" + std::to_string(n), 1, 1, 1, "Some long machine name", 3}); many.profiles[f.id] = f; }
        for (auto& [id, f] : many.profiles) all.push_back(&f);
        const std::string x = fit_message(&s.boards[0], all, nullptr, 127 * 1024); Store r; CHECK(x.size() <= 127 * 1024 && read_message(x, r) && r.profiles.size() == 16 && r.profiles["9"].awards.size() == award_kinds().size() && !r.profiles["9"].machines.empty()); printf("sixteen full cards: %zu bytes\n", x.size()); }

    { Profile m = p; m.id = "7"; m.account = 5; m.maps = 3; m.seen = 99; Store r; CHECK(read_message(write_message(nullptr, {&m}), r) && r.profiles["7"].seen == 0 && r.profiles["7"].maps == 0 && r.profiles["7"].games == m.games); }      // what no page shows is not sent
    // names: a new reading of the logbook has none; the mod may be gone by then
    { Profile n; n.machines = {{"mj_wp25", 9}, {"dozer", 2}, {"lost_mod_thing", 1}}; keep_names(p.machines, n.machines);
      CHECK(machine_name(n.machines[0]) == "MJ WP25" && n.machines[0].type == 0 && machine_name(n.machines[2]) == "Lost Mod Thing" && machine_name(n, "mj_wp25") == "MJ WP25" && machine_name(n, "who_knows") == "Who Knows"); }
    // two mods on one base are two machines, each with its own hours
    { Profile n; n.machines = {{"excavator", 3}, {"mj_wp25", 5}, {"mj_wp20", 4}}; sort_machines(n.machines); CHECK(n.machines.size() == 3 && n.machines[0].name == "mj_wp25" && n.machines[1].name == "mj_wp20"); }
    { Profile n; for (int i = 0; i < 142; i++) n.machines.push_back({"m" + std::to_string(i), 1}); sort_machines(n.machines); CHECK(n.machines.size() == 142); }      // all of them, not the first 40

    // loads in a row
    { Deeds d; Board a, b; a.uid = "a"; b.uid = "b"; auto see = [&](Board& o, int loads, int spills) { o.rows = {{"1", "Ann", 5, 1}}; o.rows[0].loads = loads; o.rows[0].dumps = spills; watch_clean(d, o, "1"); };
      see(a, 50, 2); CHECK(d.run == 0); see(a, 55, 2); CHECK(d.run == 5); see(a, 56, 3); CHECK(d.run == 1 && d.run_best == 5); see(a, 56, 2); CHECK(d.run == 6 && d.run_best == 6);       // that dump was a stockpile
      see(a, 53, 2); CHECK(d.run == 3); see(b, 9, 0); CHECK(d.run == 3); see(b, 10, 0); CHECK(d.run == 4 && d.run_best == 6);
      see(a, 53, 2); CHECK(d.run == 4);                  // back in the first save: nothing new there
      Board n; watch_clean(d, n, "1"); see(n, 1, 0); CHECK(d.run == 5); }                // the first load of a new game counts too
    {   // ten loads, the game is closed, a save from before them is loaded and they are driven again: still ten. The log's sales count for no run
        Store s1; s1.profiles["1"].id = "1"; Board* o = &start_game(s1, "s", "Valley", -1, 1, "x"); auto drive = [&](Store& s) { for (int i = 1; i <= 10; i++) add_sale(*o, "1", "Ann", 5, 1, 100 * i, 1); watch_clean(s.profiles["1"].deeds, *o, "1"); s.profiles["1"].deeds.told = 1; };
        drive(s1); CHECK(s1.profiles["1"].deeds.run == 10);
        Store s2; CHECK(read_store(write_store(s1), s2)); o = &start_game(s2, "s", "Valley", 50, 2, "y"); drive(s2); CHECK(s2.profiles["1"].deeds.run == 10 && s2.profiles["1"].deeds.run_best == 10);
        Board h; h.uid = "h"; h.rows = {{"1", "Ann", 5, 1}}; h.clean = {0, 0, 9}; take_host_board(s2, h, "Bo", "2"); CHECK(find_board(s2, "h")->clean.loads == -1); find_board(s2, "h")->clean = {4, 1, 2}; take_host_board(s2, h, "Bo", "2"); CHECK(find_board(s2, "h")->clean.loads == 4);       // its host has no say in it
        Board m; m.uid = "m"; m.clean = {7, 7, 7}; Store r; CHECK(read_message(write_message(&m, {}), r) && r.boards[0].clean.loads == -1);
    }
    { Deeds d; watch_upright(d, 100, 5); CHECK(d.upright_best == 0); watch_upright(d, 112, 5); watch_upright(d, 113, 6); watch_upright(d, 115, 6); CHECK(near_(d.upright_best, 12)); watch_upright(d, 3, 6); CHECK(near_(d.upright_best, 12)); }
    { Store c; Board& x = start_game(c, "s", "Valley", -1, 1, "x"); add_sale(x, "1", "Ann", 5, 1, 1, 1); add_sale(x, "2", "Bo", 5, 1, 1, 1); add_sale(x, "n:Bo", "Bo", 5, 1, 1, 1); Board& y = start_game(c, "s2", "Valley", -1, 1, "y"); add_sale(y, "1", "Ann", 5, 1, 1, 1);
      Deeds d; count_company(c, "1", d); CHECK(d.crew == 1 && d.shared == 1);
      add_sale(y, "2", "Bobby", 5, 1, 1, 1); d = {}; count_company(c, "1", d); CHECK(d.crew == 1 && d.shared == 2);        // a new name is the same friend
      add_sale(y, "3", "Bobby", 5, 1, 1, 1); d = {}; count_company(c, "1", d); CHECK(d.crew == 2); }                       // and two friends of one name are two
    // hours in a host's game where nothing was sold yet are still there after another game
    { Store c; Board h; h.uid = "h"; take_host_board(c, h, "Bo", "2"); find_board(c, "h")->work.add(Job::Dig, "a", {60}); start_game(c, "s", "Valley", -1, 1, "x"); drop_empty(c); CHECK(find_board(c, "h") && c.boards.size() == 1); }
    // however big the message, a player's game (128 KB each, 256 KB in two seconds) takes in all of them
    for (size_t n = 1000; n <= 128 * 1024; n += 1000) CHECK((2000 / send_pause(n) + 1) * n <= 256 * 1024);
    CHECK(send_pause(2000) == 500 && send_pause(128 * 1024) < 5000);
    // work in a save that sold nothing yet is kept; as a guest it goes over to the host's board
    { Store c; Board& x = start_game(c, "s", "Valley", -1, 1, "x"); x.work.add(Job::Dig, "a", {60}); Store r; CHECK(read_store(write_store(c), r) && r.boards.size() == 1 && near_(r.boards[0].work.all[0].s, 60)); CHECK(near_(start_game(r, "s", "Valley", 5, 2, "z").work.all[0].s, 60));
      Board h; h.uid = "h"; h.rows = {{"9", "Host", 5, 1}}; CHECK(take_host_board(r, h, "Host", "9")); find_board(r, "h")->work.add(Job::Haul, "b", {30}); h.work.add(Job::Dig, "x", {1e6}); CHECK(take_host_board(r, h, "Host", "9") && near_(find_board(r, "h")->work.all[(int)Job::Haul].s, 30) && find_board(r, "h")->work.all[0].s == 0); }
    { Profile n; CHECK(trade_of(n).empty()); n.work.add(Job::Haul, "a", {3600}); n.work.add(Job::Empty, "a", {1800}); n.work.add(Job::Dig, "b", {4000}); CHECK(trade_of(n) == "Hauler"); }
}
