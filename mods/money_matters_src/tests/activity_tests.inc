// What the hours went into: made-up play, look by look, against what the detector books.
#include "activity.h"
#include "machine_types.h"

namespace {
struct Play {                                            // a player's game, 5 looks a second
    Detector d;
    Work all, here;
    Look l;
    Play(const char* machine, Trade t) { l.seated = true; l.machine = machine; l.index = 1; l.trade = t; l.s = 1000; look(); }
    Job look() { const Job j = d.look(l, all, here); l.turned = l.filled = false; return j; }
    // seconds of: speed m/s, tonnes cut a second, hands on the controls
    Job go(double seconds, double speed = 0, double cut = 0, bool hands = true) {
        Job j = Job::None;
        for (int i = 0; i < (int)std::lround(seconds * 5); i++) {
            l.s += 0.2; l.at[0] += speed * 0.2; l.t += cut * 0.2; l.turned = hands && i % 5 == 0; l.pressed = hands && speed != 0;
            j = look();
        }
        return j;
    }
    double s(Job j) const { return all.all[(int)j].s; }
    double sum() const { double v = 0; for (auto& a : all.all) v += a.s; return v; }
};
bool about(double a, double b, double by) { return std::fabs(a - b) <= by; }
}  // namespace

static void activity() {
    {   // digging on the spot, swinging and dumping on a heap: all of it is digging
        Play p("excavator", Trade::Digger);
        for (int i = 0; i < 10; i++) { p.go(5, 0, 0.3); p.go(12); }
        CHECK(about(p.s(Job::Dig), 170, 1) && p.s(Job::Load) == 0 && about(p.all.all[(int)Job::Dig].t, 15, 0.1) && p.all.by[(int)Job::Dig].count("excavator"));
        CHECK(p.go(30, 0, 0, false) == Job::Idle && about(p.s(Job::Idle), 20, 3));       // hands off: ten seconds of it still belong to the job
        CHECK(about(p.sum(), p.l.s - 1000, 0.3));        // nothing twice, nothing lost
    }
    {   // the same, but each bucket goes into a truck: loading, with the time it took to dig it. Moving up in between is part of it
        Play p("mj_wp25", Trade::Digger);
        for (int i = 0; i < 10; i++) { p.go(5, 0, 0.3); p.go(6); p.l.filled = true; p.go(6); }
        CHECK(p.s(Job::Load) > 150 && p.s(Job::Dig) < 15 && about(p.all.all[(int)Job::Load].t, 15, 0.2) && about(p.sum(), 170, 1));
        CHECK(p.all.by[(int)Job::Load]["mj_wp25"].s > 150 && about(p.here.all[(int)Job::Load].s, p.s(Job::Load), 1e-6));
        // a truck next to it that someone else fills while this one does nothing changes nothing
        Play q("excavator", Trade::Digger); q.go(5, 0, 0.3); q.go(40, 0, 0, false); const double had = q.s(Job::Load); q.l.filled = true; q.go(1, 0, 0, false); CHECK(had == 0 && q.s(Job::Load) == 0);
    }
    {   // a loader drives into the heap, reverses and turns to the truck
        Play p("large_loader", Trade::Digger);
        for (int i = 0; i < 6; i++) { p.go(4, 1, 0.5); p.go(5, -2); p.go(5, 2); p.l.filled = true; p.go(6, -2); }
        CHECK(p.s(Job::Load) > 100 && p.s(Job::Travel) < 5);
        p.go(60, 5); CHECK(about(p.s(Job::Travel), 50, 8) && p.all.all[(int)Job::Travel].m > 200);     // then it drives away
    }
    {   // a dozer: forward with ground, back without
        Play p("dozer", Trade::Dozer);
        for (int i = 0; i < 6; i++) { p.go(10, 1.5, 2); p.go(8, -2.5); }
        CHECK(about(p.s(Job::Push), 108, 1) && about(p.all.all[(int)Job::Push].t, 120, 1) && about(p.all.all[(int)Job::Push].m, 6 * 35, 12));
        p.go(100, 3); CHECK(about(p.s(Job::Travel), 88 + 4, 6));                 // blade up, on the way
    }
    { Play p("motorgrader_160m", Trade::Grader); p.go(30, 2, 0.4); CHECK(p.s(Job::Grade) > 28 && p.s(Job::Dig) == 0); p.l.bed = true; p.go(10, 2, 0.4); CHECK(p.s(Job::Dig) > 9); }       // with a bed it is a scraper
    {   // a roller: vibrating, not vibrating, and on the road to the next job
        Play p("tandemwalze", Trade::Roller);
        p.l.vibrates = true; p.go(60, 1.5); p.l.vibrates = false; p.go(60, 1.5); p.go(60, 5);
        CHECK(about(p.s(Job::Roll), 60, 2) && about(p.s(Job::RollStill), 60, 8) && about(p.s(Job::Travel), 60, 8));
        p.l.vibrates = true; p.go(60, 0, 0, false); CHECK(p.s(Job::Roll) < 78 && p.s(Job::Idle) > 40);       // shaking on the spot packs nothing new
    }
    {   // a hauler: waits, is loaded, drives, tips, drives back
        Play p("hauler", Trade::Hauler);
        p.l.bed = true; p.look();
        p.go(20, 0, 0, false);
        for (int i = 0; i < 8; i++) { p.l.bed_t += 3; p.go(5, 0, 0, false); }
        p.go(100, 8); for (int i = 0; i < 8; i++) { p.l.bed_t -= 3; p.go(1); }
        p.go(80, 10);
        CHECK(about(p.s(Job::Haul), 40 + 100 + 8, 6) && about(p.s(Job::Empty), 80, 4) && about(p.all.all[(int)Job::Haul].t, 24, 0.1) && about(p.all.loaded_m(), 800, 20) && about(p.s(Job::Idle), 20, 3));
        // ore that rolls about in the bed on a rough road is not loaded again and again
        p.l.bed_t = 20; p.go(1); const double t = p.all.all[(int)Job::Haul].t;
        for (int i = 0; i < 50; i++) { p.l.bed_t = i % 2 ? 20 : 18.5; p.go(0.4, 6); }
        CHECK(about(p.all.all[(int)Job::Haul].t, t, 0.01));
        // the load dragging on the ground cuts a little: still hauling
        p.go(10, 5, 0.2); CHECK(p.s(Job::Dig) == 0 && p.s(Job::Push) == 0);
    }
    { Play p("hauler", Trade::Hauler); p.l.bed = true; p.l.bed_t = 22; p.l.index = 2; p.look(); p.go(20, 8); CHECK(about(p.all.all[(int)Job::Haul].t, 0, 0.01) && p.s(Job::Haul) > 19); }      // a save loaded with a full bed: driven, not loaded
    { Play p("truck", Trade::Any); p.l.pulls = true; p.go(60, 6); p.l.pulls = false; p.go(60, 6); CHECK(about(p.s(Job::Tow), 60, 1) && about(p.s(Job::Travel), 60, 1)); }
    { Play p("feeder", Trade::Plant); p.l.plant = true; p.go(60, 0, 0, false); p.l.plant = false; p.go(60, 0, 0, false); CHECK(about(p.s(Job::Plant), 70, 2) && about(p.s(Job::Idle), 50, 2)); }
    {   // sitting still with the engine on is said as it is. A machine pushed by another is not driven, a spinning wheel gets nowhere
        Play p("truck", Trade::Any); p.go(600, 0, 0, false); CHECK(p.s(Job::Idle) > 595);
        p.go(60, 2, 0, false); CHECK(p.s(Job::Travel) == 0);
        for (int i = 0; i < 300; i++) { p.l.at[0] += i % 2 ? 0.15 : -0.15; p.l.turned = p.l.pressed = true; p.l.s += 0.2; p.look(); }
        CHECK(p.s(Job::Travel) < 6 && p.s(Job::Other) > 50 && p.all.driven_m() < 5);
    }
    {   // straight on for a minute with one key held. A modded machine has its W and S among its own controls, from 20 on
        Play p("mj_wp25", Trade::Any); float f[57] = {}; f[23] = 1; CHECK(hands_on(f, 57)); f[23] = 0; f[5] = f[15] = 1; CHECK(!hands_on(f, 57)); f[0] = -1; CHECK(hands_on(f, 57));      // the parking brake is no hand
        for (int i = 0; i < 300; i++) { p.l.s += 0.2; p.l.at[0] += 1; p.l.turned = i == 0; p.l.pressed = true; p.look(); }
        CHECK(p.s(Job::Travel) > 58 && about(p.all.driven_m(), 300, 3)); }
    {   // a crane's arm: the controls are used and nothing else is known
        Play p("crane", Trade::Any); p.go(60); CHECK(p.s(Job::Other) > 58); }
    {   // paused, in a menu, engine off: the logbook stands still and so does this. Whatever the clock on the wall does
        Play p("excavator", Trade::Digger); p.go(10, 0, 0.3); const double had = p.sum();
        for (int i = 0; i < 100; i++) CHECK(p.look() == Job::None);
        CHECK(p.sum() == had);
        p.l.s += 4000; p.look(); CHECK(p.sum() == had);  // a jump of the clock is nobody's work
        p.l.s -= 9000; p.look(); CHECK(p.sum() == had);  // nor is another save's logbook
        p.go(5, 0, 0.3); CHECK(about(p.sum(), had + 5, 0.01));
    }
    {   // another speed of the game: 4 seconds pass between two looks. The metres are still metres a second of the game's
        Play p("hauler", Trade::Hauler); p.l.bed = true; p.l.bed_t = 20;
        for (int i = 0; i < 20; i++) { p.l.s += 4; p.l.at[2] += 32; p.l.pressed = p.l.turned = true; p.look(); }
        CHECK(p.s(Job::Haul) > 78 && about(p.all.loaded_m(), 640, 1));
    }
    {   // put back on its wheels 400 m away: not driven there
        Play p("truck", Trade::Any); p.go(10, 5); const double m = p.all.driven_m(); p.l.at[0] += 400; p.l.s += 0.2; p.look(); p.go(1); CHECK(p.all.driven_m() < m + 1); }
    {   // from one seat into another: no second is booked to both
        Play p("dozer", Trade::Dozer); p.go(20, 1.5, 2);
        p.l.machine = "truck"; p.l.index = 7; p.l.trade = Trade::Any; p.l.s = 5; p.l.t = 0; p.l.at[0] = 900; p.look(); p.go(20, 5);
        CHECK(about(p.all.by[(int)Job::Push]["dozer"].s, 20, 0.3) && about(p.all.by[(int)Job::Travel]["truck"].s, 20, 0.3) && p.all.by[(int)Job::Push].size() == 1 && about(p.sum(), 40, 0.3));
        // two of a kind have one page in the logbook, but are two machines on the map
        p.l.index = 8; p.l.at[0] = 0; p.look(); p.go(5, 5); CHECK(p.all.driven_m() < 30 + 100 + 26);
    }
    {   // on foot: beside the hours, and only while walking about
        Play p("walker", Trade::Any); p.l.seated = false; p.look(); p.go(60, 1.5); CHECK(about(p.s(Job::Foot), 60, 1) && about(p.all.all[(int)Job::Foot].m, 90, 3) && p.all.seated() == 0);
        p.go(600, 0, 0, false); CHECK(p.s(Job::Foot) < 95);
    }
    {   // the bar: what is from before is said, the parts add up to the hours shown, and a logbook that was deleted does no harm
        Work w; w.add(Job::Dig, "a", {3600, 5, 0}); w.add(Job::Idle, "a", {1800}); w.add(Job::Foot, "", {999});
        auto v = parts_of(w, 10); double s = 0, share = 0; for (auto& p : v) { s += p.s; share += p.share; }
        CHECK(v.size() == 3 && v[0].job == (int)Job::Dig && v.back().job == kJobs && about(s, 36000, 0.01) && about(share, 1, 1e-9));
        CHECK(parts_of(w, 0.5).size() == 2 && about(parts_of(w, 0.5)[0].share, 2 / 3.0, 1e-9) && parts_of(Work(), 0).empty() && parts_of(Work(), 5).size() == 1 && parts_of(w, 1.5001).size() == 2);
        Work x = w; x.add(w); CHECK(about(x.all[0].s, 7200, 1e-6) && about(x.by[0]["a"].t, 10, 1e-6));
    }
    CHECK(!file_matters("tandemwalze", "Tandem Roller", 0) && !file_matters("man_dump", "MAN dump truck", 0) && file_matters("mj_wp25", "MJ WP25", 0) && !file_matters("mj_wp25", "MJ WP25", 2));      // whose own file is read, and whose is not
    // the classes, on the machines of the user's own logbook that the old word lists put in the wrong place
    struct { const char *id, *name; int want; } k[] = {{"tandemwalze", "Tandem Roller", 5}, {"compactor", "Compactor", 5}, {"mj_wp25", "MJ WP25", -1}, {"excavator", "Excavator", 0}, {"motorgrader_160m", "Motor Grader 160M", 4}, {"dozer", "Crawler dozer", 2},
        {"hauler", "Hauler", 3}, {"feeder", "Feeder", 7}, {"bagger288", "Bagger 288", 8}, {"dirtbike", "Dirtbike", 11}, {"large_loader", "Large loader", 1}, {"cz_line_striper", "Line Striper", 6}};
    for (auto& e : k) if (e.want >= 0 && class_of(e.id, e.name) != e.want) { fails++; printf("FAIL class of %s: %s\n", e.id, class_name(class_of(e.id, e.name))); }
}
