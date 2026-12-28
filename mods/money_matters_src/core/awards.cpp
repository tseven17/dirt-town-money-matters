#include "awards.h"
#include "plain.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>

namespace mm {
const char* group_name(int g) {
    static const char* const n[kGroups] = {"Deliveries", "Money", "Ores and soil", "Machines and hours", "Work done", "Playing together", "Contests", "No mishaps", "Upgrades and machines", "Out and about", "Jobs and companies"};
    return g >= 0 && g < kGroups ? n[g] : "";
}
const std::vector<AwardKind>& award_kinds() {
    using enum Group;
    static const std::vector<AwardKind> v = {
        {"first", Deliver, "First load", "Deliver a load", 'n', {1}},
        {"loads", Deliver, "Regular run", "Deliver # loads", 'n', {10, 100, 1000}},
        {"tonnes", Deliver, "Heavy haulage", "Deliver #", 't', {100, 1000, 10000}},
        {"bigload", Deliver, "Full to the brim", "Deliver one load worth #", '$', {2500, 7500, 12500}},
        {"earned", Money, "Big earner", "Earn # in all games together", '$', {1e5, 1e6, 1e7}},
        {"game", Money, "Boom town", "Earn # in one save", '$', {5e4, 2.5e5, 1e6}},
        {"bank", Money, "Rainy day fund", "Have # in the bank", '$', {1e5, 5e5, 2e6}},
        {"iron", Ores, "Rust belt", "Deliver # of ironstone", 't', {50, 500, 5000}},
        {"azurite", Ores, "Into the blue", "Deliver # of azurite", 't', {50, 500, 5000}},
        {"quartz", Ores, "Crystal clear", "Deliver # of quartz or quartz gravel", 't', {50, 500, 5000}},
        {"soil", Ores, "Groundwork", "Deliver # of dirt, sand, gravel or rock", 't', {50, 500, 5000}},
        {"kinds", Ores, "Mixed load", "Deliver # different materials", 'n', {3, 5, 7}},
        {"hours", Machines, "Clocked in", "Spend # in machines", 'h', {10, 100, 500}},
        {"allround", Machines, "All-rounder", "Spend an hour or more in # different machines", 'n', {3, 6, 10}},
        {"friend", Machines, "Old friend", "Spend # in one machine", 'h', {10, 50, 200}},
        {"moved", Machines, "Earth mover", "Move # of ground with your machines", 't', {1000, 50000, 500000}},
        {"oops", Machines, "Rubber side down", "Have your machines recovered # times", 'n', {10, 50, 200}},
        {"dig", Group::Work, "Digger", "Dig for #", 'h', {1, 10, 50}},
        {"load", Group::Work, "Loading crew", "Load trucks and hoppers for #", 'h', {1, 10, 50}},
        {"push", Group::Work, "Blade hand", "Push ground for #", 'h', {1, 10, 50}},
        {"roll", Group::Work, "Steamroller", "Compact ground for #", 'h', {1, 10, 50}},
        {"haul", Group::Work, "Long haul", "Drive # with a loaded bed", 'k', {10, 100, 1000}},
        {"trades", Group::Work, "Jack of all trades", "Do # kinds of work for ten minutes each", 'n', {3, 5, 7}},
        {"crew", Together, "Good company", "Play with # different people", 'n', {1, 5, 15}},
        {"shared", Together, "Team player", "Deliver in # games with others", 'n', {1, 5, 20}},
        {"cheered", Together, "Crowd favourite", "Be cheered on # times", 'n', {1, 10, 50}},
        {"cheering", Together, "Good sport", "Cheer others on # times", 'n', {1, 10, 50}},
        {"wins", Contests, "Champion", "Win # contests against others", 'n', {1, 5, 25}},
        {"races", Contests, "Contender", "Deliver in # contests", 'n', {1, 10, 50}},
        {"clean", Clean, "Not a crumb", "Deliver # loads in a row without losing one", 'n', {10, 30, 100}},
        {"upright", Clean, "Shiny side up", "Spend # in machines without one being recovered", 'h', {2, 10, 40}},
        {"levels", Upgrades, "Workshop regular", "Buy # upgrade levels", 'n', {1, 15, 50}},
        {"tuned", Upgrades, "Finely tuned", "Bring one upgrade to level #", 'n', {3, 6, 10}},
        {"eight", Upgrades, "Full service", "Bring all eight upgrades to level #", 'n', {1, 3, 6}},
        {"fleet", Upgrades, "Full yard", "Own # kinds of machines and tools", 'n', {10, 16, 24}},
        {"maps", Explore, "Surveyor", "Earn money on # maps", 'n', {2, 3, 5}},
        {"games", Explore, "New ground", "Deliver in # different saves or sessions", 'n', {3, 10, 30}},
        {"driven", Explore, "Road trip", "Drive # in machines", 'k', {10, 100, 1000}},
        {"walked", Explore, "Boots on the ground", "Walk #", 'k', {1, 5, 25}},
        {"jobs", Jobs, "Signed and sealed", "Finish # jobs", 'n', {1, 10, 50}},
        {"bonus", Jobs, "Extra on top", "Earn # in job bonuses", '$', {1e4, 1e5, 1e6}},
        {"rush", Jobs, "Against the clock", "Finish # rush jobs in time", 'n', {1, 10, 30}},
        {"tidy", Jobs, "Clean sheet", "Finish # clean runs", 'n', {1, 5, 20}},
        {"joint", Jobs, "Many hands", "Finish # jobs for a company", 'n', {1, 10, 50}},
        {"name", Jobs, "A good name", "Reach level # with your own jobs", 'n', {2, 5, 8}},
        {"firm", Jobs, "Going concern", "Be in a company of level #", 'n', {2, 5, 8}},
    };
    return v;
}
int award_index(const std::string& id) {
    const auto& k = award_kinds();
    for (int i = 0; i < (int)k.size(); i++) if (id == k[i].id) return i;
    return -1;
}

double award_figure(const Profile& p, int kind) {
    const std::string id = award_kinds()[kind].id;
    auto ore = [&](std::initializer_list<const char*> names) { double t = 0; for (auto& o : ore_lines(p.ores)) for (const char* n : names) if (o.name == n) t += o.tonnes; return t; };
    auto hours = [&](Job j) { return p.work.all[(int)j].s / 3600; };
    if (id == "first") return p.loads > 0 || p.money > 0;
    if (id == "loads") return p.loads;
    if (id == "tonnes") return p.tonnes;
    if (id == "bigload") return p.best_sale;
    if (id == "earned") return p.money;
    if (id == "game") return p.best_game;
    if (id == "bank") return p.account;
    if (id == "iron") return ore({"Ironstone"});
    if (id == "azurite") return ore({"Azurite"});
    if (id == "quartz") return ore({"Quartz", "Quartz gravel"});
    if (id == "soil") return ore({"Dirt", "Topsoil", "Duff", "Sand", "Gravel", "Rock"});
    if (id == "kinds") { int n = 0; for (auto& o : ore_lines(p.ores)) n += o.tonnes >= 1; return n; }       // a tonne at least, not the dirt in between
    if (id == "hours") return p.hours;
    if (id == "allround") return (double)std::count_if(p.machines.begin(), p.machines.end(), [](const Machine& m) { return m.hours >= 1; });
    if (id == "friend") return p.machines.empty() ? 0 : p.machines[0].hours;
    if (id == "moved") return p.moved;
    if (id == "oops") { int n = 0; for (auto& m : p.machines) n += m.recoveries; return n; }
    if (id == "dig") return hours(Job::Dig) + hours(Job::Load);            // what is loaded was dug
    if (id == "load") return hours(Job::Load);
    if (id == "push") return hours(Job::Push);
    if (id == "roll") return hours(Job::Roll);
    if (id == "haul") return p.work.loaded_m() / 1000;
    if (id == "trades") { int n = 0; for (Job j : {Job::Dig, Job::Load, Job::Push, Job::Grade, Job::Roll, Job::Haul, Job::Tow, Job::Plant}) n += p.work.all[(int)j].s >= 600; return n; }
    if (id == "crew") return p.deeds.crew;
    if (id == "shared") return p.deeds.shared;
    if (id == "cheered") return p.cheers;
    if (id == "cheering") return p.deeds.cheering;
    if (id == "wins") return p.wins;
    if (id == "races") return p.deeds.races;
    if (id == "clean") return p.deeds.run_best;
    if (id == "upright") return p.deeds.upright_best;
    if (id == "jobs") return p.jobs.done;
    if (id == "bonus") return p.jobs.bonus;
    if (id == "rush") return p.jobs.rush;
    if (id == "tidy") return p.jobs.clean;
    if (id == "joint") return p.jobs.together;
    if (id == "name") return p.jobs.level;
    if (id == "firm") return p.jobs.firm;
    int all = 0, most = 0, least = 100;
    for (int l : p.ups) { all += l; most = std::max(most, l); least = std::min(least, l); }
    if (id == "levels") return all;
    if (id == "tuned") return most;
    if (id == "eight") return least;
    if (id == "fleet") return p.deeds.owned;
    if (id == "maps") return p.maps;
    if (id == "games") return p.games;
    if (id == "driven") return p.work.driven_m() / 1000;
    if (id == "walked") return p.work.all[(int)Job::Foot].m / 1000;
    return 0;
}

static std::string number(char unit, double v, bool named) {
    if (unit == '$') return money_text(v);
    std::string s = unit == 'n' || v >= 100 || v == std::floor(v) ? money_text(std::floor(v + 1e-9)).substr(1) : "";
    if (s.empty()) { char t[32]; print(t, sizeof t, "%.1f", std::floor(v * 10 + 1e-9) / 10); s = t; }        // 9.97 is not 10 yet
    if (!named || unit == 'n') return s;
    return s + (unit == 't' ? " t" : unit == 'k' ? " km" : v == 1 ? " hour" : " hours");
}
std::string award_text(const AwardKind& k, int step) {
    std::string s = k.how;
    const size_t i = s.find('#');
    const double v = k.at[std::clamp(step, 1, k.steps()) - 1];
    if (i == std::string::npos) return s;
    s.replace(i, 1, number(k.unit, v, true));
    if (k.unit == 'n' && v == 1)                         // "1 games", "1 times"
        for (auto [many, one] : std::initializer_list<std::pair<const char*, const char*>>{{"1 different people", "someone else"}, {"1 games", "a game"}, {"1 times", "once"}, {"1 contests", "a contest"}, {"1 upgrade levels", "an upgrade level"}, {"1 jobs", "a job"}, {"1 rush jobs", "a rush job"}, {"1 clean runs", "a clean run"}})
            if (const size_t a = s.find(many); a != std::string::npos) s.replace(a, strlen(many), one);
    return s;
}
std::string award_progress(const AwardKind& k, double v, int step) {
    const double to = k.at[std::clamp(step, 1, k.steps()) - 1];
    return number(k.unit, std::min(v, to), false) + " of " + number(k.unit, to, true);
}
const char* step_name(const AwardKind& k, int step) { static const char* const n[] = {"", "bronze", "silver", "gold"}; return k.steps() == 1 ? "" : n[std::clamp(step, 0, 3)]; }

static int step_at(const AwardKind& k, double v) {
    int s = 0;
    while (s < k.steps() && v + 1e-9 >= k.at[s]) s++;
    return s;
}
std::vector<Badge> badges_of(const Profile& p, bool own) {
    std::vector<Badge> v;
    const auto& kinds = award_kinds();
    for (int i = 0; i < (int)kinds.size(); i++) {
        const AwardKind& k = kinds[i];
        Badge b;
        b.kind = i; b.figure = award_figure(p, i); b.step = step_at(k, b.figure);
        if (const auto a = p.awards.find(k.id); a != p.awards.end()) {
            const int s = std::clamp(a->second.step, 0, k.steps());
            if (s >= b.step) { b.step = s; if (s) b.when = a->second.when[s - 1]; }
        }
        if (b.step < k.steps()) {
            const double from = b.step ? k.at[b.step - 1] : 0;
            b.next = k.at[b.step];
            b.part = std::clamp((b.figure - from) / (b.next - from), 0.0, 0.999);
        }
        if (!own && !b.step) b.part = 0;                 // half of these figures stay with their own game
        v.push_back(b);
    }
    return v;
}
std::vector<Badge> best_first(std::vector<Badge> v) {
    std::erase_if(v, [](const Badge& b) { return !b.step; });
    auto rank = [](const Badge& b) { return award_kinds()[b.kind].id == std::string("oops") ? 0 : award_kinds()[b.kind].steps() == 1 ? 1 : b.step; };       // a single step is a beginning, and falling over is nothing to lead with
    std::stable_sort(v.begin(), v.end(), [&](const Badge& a, const Badge& b) { return rank(a) != rank(b) ? rank(a) > rank(b) : a.when > b.when; });
    return v;
}
std::vector<Badge> next_goals(std::vector<Badge> v) {
    std::erase_if(v, [](const Badge& b) { return b.next <= 0 || std::string("oops") == award_kinds()[b.kind].id; });      // nobody aims for that one
    std::stable_sort(v.begin(), v.end(), [](const Badge& a, const Badge& b) { return a.part > b.part; });
    return v;
}
std::vector<Earned> give_awards(Profile& p, long long now) {
    std::vector<Earned> made;
    const auto& kinds = award_kinds();
    const bool first = !p.deeds.told;
    for (int i = 0; i < (int)kinds.size(); i++) {
        const int s = std::min(step_at(kinds[i], award_figure(p, i)), kinds[i].steps());
        if (!s) continue;
        Award& a = p.awards[kinds[i].id];
        if (s <= a.step) continue;
        for (int n = a.step; n < s; n++) a.when[n] = first ? 0 : now;
        a.step = s;
        made.push_back({i, s});
    }
    p.deeds.told = 1;
    return made;
}

void watch_clean(Deeds& d, Board& b, const std::string& me) {
    int loads = 0, spills = 0;
    for (const Row& r : b.rows) if (r.id == me) { loads = r.loads; spills = r.tips + r.dumps + r.ways; }
    auto& c = b.clean;
    if (c.loads < 0) { c = {loads, spills, 0}; return; } // what happened there before is not known
    if (spills > c.spills) { c.was = d.run; d.run = 0; }
    else if (spills < c.spills && c.was > d.run) { d.run += c.was; c.was = 0; }        // it was a stockpile after all
    d.run = std::max(0, d.run + loads - c.loads);        // less when a save from before was loaded
    d.run_best = std::max(d.run_best, d.run);
    c.loads = loads; c.spills = spills;
}
void watch_upright(Deeds& d, double hours, int recoveries) {
    if (d.recoveries < 0 || recoveries != d.recoveries || hours < d.upright_from) { d.recoveries = recoveries; d.upright_from = hours; }
    d.upright_best = std::max(d.upright_best, hours - d.upright_from);
}
void count_company(const Store& s, const std::string& me, Deeds& d) {
    const auto known = known_ids(s);
    std::set<std::string> who;                           // by Steam id: names change, and two can have the same
    int games = 0;
    for (const Board& b : s.boards) {
        bool sold = false, others = false;
        for (const Row& r : b.rows) {
            const auto k = known.find(r.name);
            const std::string& id = r.id.starts_with("n:") && k != known.end() ? k->second : r.id;
            if (id == me) { sold |= r.money > 0; continue; }
            others = true; who.insert(id);
        }
        games += sold && others && !stands_twice(s, b);
    }
    d.crew = std::max(d.crew, (int)who.size()); d.shared = std::max(d.shared, games);
}
}  // namespace mm
