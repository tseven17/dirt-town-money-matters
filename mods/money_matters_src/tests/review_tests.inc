// Faults an independent review of 1.5 found: money that got lost or came twice when a file went back, a game crashed or word came late.
#include "../core/save_watch.h"
static void review_tests() {
    {   // the text made later is the same, after whatever happened to a board in between
        Store s; const Ores ore{{"blue_ore_2", {500, 1}}};
        auto same = [&](const std::string& open) { CHECK(store_later(s, open, "me")() == write_store(s)); };
        for (int i = 0; i < 6; i++) { Board& b = start_game(s, "v" + std::to_string(i % 4), "Valley", i < 4 ? -1 : 50, i + 1, "u" + std::to_string(i)); for (int k = 0; k < 9; k++) add_sale(b, k % 2 ? "me" : "7", "Bo", 100 + k, 1, k * 10, 5, ore); same(b.uid); }
        s.profiles["me"].name = "Me"; s.profiles["7"].name = "Bo"; same("u1"); same("");
        s.profiles["me"].money = 5; Profile card; card.id = "7"; card.name = "Bob"; s.profiles["7"] = card; same("");
        Board& back = start_game(s, "v1", "Valley", 20, 9, "x"); same(back.uid); add_sale(back, "me", "Me", 1, 1, 30, 5); same(back.uid); take_slot(s, back, "v2"); same(back.uid); same("");
        start_game(s, "v2", "Valley", -1, 9, "y"); same("y"); find_board(s, "u0")->loose_money = 7; same("");
        Board h; h.uid = "h"; h.map = "Lake"; h.rows.push_back({"7", "Bo", 10, 1}); CHECK(take_host_board(s, h, "Bo", "7")); same(""); h.rows[0].money = 20; CHECK(take_host_board(s, h, "Bo", "7")); same("");
    }
    SaveWatch w; w.begun("a.save"); CHECK(w.ended(false).empty() && w.ended(true).empty()); w.begun("b.save"); CHECK(w.ended(true) == "b.save" && w.ended(true).empty()); w.begun("c.save"); w.forget(); CHECK(w.ended(true).empty());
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
