// The files of a player who comes from 1.4.1 (files_141, written with that version's own code): nothing in them changes, is counted again or is lost.
static std::string old_file(const char* name) {
    std::string t, p = __FILE__;
    CHECK(read_file(std::wstring(p.begin(), p.begin() + p.find_last_of("/\\") + 1) + L"files_141\\" + std::wstring(name, name + strlen(name)), t));
    std::erase(t, '\r');
    return t;
}
static void old_files() {
    std::string was = old_file("scores.txt"), want = was;
    auto swap = [&](const std::string& a, const std::string& b) { const size_t i = want.find(a); CHECK(i != std::string::npos); if (i != std::string::npos) want.replace(i, a.size(), b); };
    // the three lines on which of the game's logs were read are not needed any more
    for (const char* k : {"L\t", "N\t", "N\t"}) { const size_t i = want.find(std::string("\n") + k) + 1; want.erase(i, want.find('\n', i) + 1 - i); }
    swap("\t1500.0000\t700.0000\t134110000000000000\n", "\t1500.0000\n");             // the game wrote that account down when it was closed
    // two new games were closed before the mod had seen their first save: each has it, and the older game in one of them is history
    swap("aa03\t\t", "aa03\tC:/p/saves/stonefall.save\t"); swap("\tC:/p/saves/stonefall.save\t0\t0", "\t\t0\t0");
    swap("aa02\tC:/p/saves/valley.2.save\t", "aa02\t\t"); swap("\t\tC:/p/saves/valley.2.save\t0\t0", "\t\t\t0\t0"); swap("aa04\t\t", "aa04\tC:/p/saves/valley.2.save\t");
    swap("E\tg1\n", "E\tg1\t0\n");                                                 // 1.5 numbers the starts of the host's game
    // 2.0 writes no spills one by one (P), no Steam level (0 in its place) and no place in a run of loads (a board's last three)
    { std::string out; for (size_t at = 0; at < want.size();) { const size_t end = want.find('\n', at) + 1; std::string l = want.substr(at, end - at); at = end;
        if (l.starts_with("P\t")) continue;
        auto tab = [&](int n) { size_t i = 0; while (n--) i = l.find('\t', i + 1); return i; };
        if (l.starts_with("B\t")) l.erase(tab(13), l.size() - 1 - tab(13));
        if (l.starts_with("F\t")) l.replace(tab(14) + 1, tab(15) - tab(14) - 1, "0");
        out += l; }
      want = out; }
    Store s, again;
    CHECK(read_store(was, s));
    const std::string now = write_store(s);
    CHECK(now == want);
    if (now != want) for (size_t i = 0; i < std::min(now.size(), want.size()); i++) if (now[i] != want[i]) { printf("%.200s\n---\n%.200s\n", now.c_str() + (i < 60 ? 0 : i - 60), want.c_str() + (i < 60 ? 0 : i - 60)); break; }
    CHECK(read_store(now, again) && write_store(again) == now);
    const char *me = "76561198000000123", *bo = "76561198000000456";
    const Row all = overall_of(s, me);
    CHECK(near_(all.money, 32817.75) && all.tips == 1 && near_(all.lost, 4.5) && near_(overall_of(s, bo).money, 99999));
    Profile& p = s.profiles[me];
    CHECK(near_(p.hours, 166.5) && p.awards["hours"].step == 2 && p.awards["clean"].when[0] == 1766000600 && p.deeds.told == 1 && p.deeds.run_best == 11);
    CHECK(s.taken.unsaved.empty() && !s.taken.lost() && s.taken.due({"g77", true, {{me, 1500}}}, me) == 0 && near_(s.taken.due({"g77", true, {{me, 1600}}}, me), 100));
    // the saves go on with their boards, as before
    CHECK(start_game(s, "C:/p/saves/valley.save", "Valley", 70000, 1766600000, "x").uid == "aa01" && start_game(s, "C:/p/saves/valley.2.save", "Valley (save 2)", 900, 1766600000, "x").uid == "aa04" && start_game(s, "C:/p/saves/stonefall.save", "Stonefall Canyon", 900, 1766600000, "x").uid == "aa03");
    CHECK(near_(overall_of(s, me).money, 32817.75) && s.boards.size() == 5);
    // what was bought
    UpRecord u; CHECK(read_ups(old_file("upgrades.txt"), u) && u.level[(int)Up::Engine] == 4 && u.level[(int)Up::Starter] == 1 && up_drop_unsaved(u).empty() && u.level[(int)Up::Starter] == 1);
    std::vector<std::string> gone; const std::string l = settle_unlocks(old_file("unlocks.txt"), false, true, gone);
    CHECK(gone.empty() && read_unlocks(l) == (std::set<std::string>{"mj_wp25", "big_truck"}) && l.find("unsaved") == std::string::npos);
}
