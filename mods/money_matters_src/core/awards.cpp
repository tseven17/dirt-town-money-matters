#include "awards.h"
#include "plain.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>

namespace mm {
const char* group_name(int g) {
    static const char* const n[kGroups] = {TrMark("Deliveries"), TrMark("Money"), TrMark("Ores and soil"), TrMark("Machines and hours"), TrMark("Work done"), TrMark("Playing together"), TrMark("Contests"), TrMark("No mishaps"), TrMark("Upgrades and machines"), TrMark("Out and about"), TrMark("Jobs and companies")};
    return g >= 0 && g < kGroups ? n[g] : "";
}
const std::vector<AwardKind>& award_kinds() {
    using enum Group;
    static const std::vector<AwardKind> v = {
        {"first", Deliver, TrMark("First load"), TrMark("Deliver a load"), 'n', {1}},
        {"loads", Deliver, TrMark("Regular run"), TrMark("Deliver # loads"), 'n', {10, 100, 1000}},
        {"tonnes", Deliver, TrMark("Heavy haulage"), TrMark("Deliver #"), 't', {100, 1000, 10000}},
        {"bigload", Deliver, TrMark("Full to the brim"), TrMark("Deliver one load worth #"), '$', {2500, 7500, 12500}},
        {"earned", Money, TrMark("Big earner"), TrMark("Earn # in all games together"), '$', {1e5, 1e6, 1e7}},
        {"game", Money, TrMark("Boom town"), TrMark("Earn # in one save"), '$', {5e4, 2.5e5, 1e6}},
        {"bank", Money, TrMark("Rainy day fund"), TrMark("Have # in the bank"), '$', {1e5, 5e5, 2e6}},
        {"iron", Ores, TrMark("Rust belt"), TrMark("Deliver # of ironstone"), 't', {50, 500, 5000}},
        {"azurite", Ores, TrMark("Into the blue"), TrMark("Deliver # of azurite"), 't', {50, 500, 5000}},
        {"quartz", Ores, TrMark("Crystal clear"), TrMark("Deliver # of quartz or quartz gravel"), 't', {50, 500, 5000}},
        {"soil", Ores, TrMark("Groundwork"), TrMark("Deliver # of dirt, sand, gravel or rock"), 't', {50, 500, 5000}},
        {"kinds", Ores, TrMark("Mixed load"), TrMark("Deliver # different materials"), 'n', {3, 5, 7}},
        {"hours", Machines, TrMark("Clocked in"), TrMark("Spend # in machines"), 'h', {10, 100, 500}},
        {"allround", Machines, TrMark("All-rounder"), TrMark("Spend an hour or more in # different machines"), 'n', {3, 6, 10}},
        {"friend", Machines, TrMark("Old friend"), TrMark("Spend # in one machine"), 'h', {10, 50, 200}},
        {"moved", Machines, TrMark("Earth mover"), TrMark("Move # of ground with your machines"), 't', {1000, 50000, 500000}},
        {"oops", Machines, TrMark("Rubber side down"), TrMark("Have your machines recovered # times"), 'n', {10, 50, 200}},
        {"dig", Group::Work, TrMark("Digger"), TrMark("Dig for #"), 'h', {1, 10, 50}},
        {"load", Group::Work, TrMark("Loading crew"), TrMark("Load trucks and hoppers for #"), 'h', {1, 10, 50}},
        {"push", Group::Work, TrMark("Blade hand"), TrMark("Push ground for #"), 'h', {1, 10, 50}},
        {"roll", Group::Work, TrMark("Steamroller"), TrMark("Compact ground for #"), 'h', {1, 10, 50}},
        {"haul", Group::Work, TrMark("Long haul"), TrMark("Drive # with a loaded bed"), 'k', {10, 100, 1000}},
        {"trades", Group::Work, TrMark("Jack of all trades"), TrMark("Do # kinds of work for ten minutes each"), 'n', {3, 5, 7}},
        {"crew", Together, TrMark("Good company"), TrMark("Play with # different people"), 'n', {1, 5, 15}},
        {"shared", Together, TrMark("Team player"), TrMark("Deliver in # games with others"), 'n', {1, 5, 20}},
        {"cheered", Together, TrMark("Crowd favorite"), TrMark("Be cheered on # times"), 'n', {1, 10, 50}},
        {"cheering", Together, TrMark("Good sport"), TrMark("Cheer others on # times"), 'n', {1, 10, 50}},
        {"wins", Contests, TrMark("Champion"), TrMark("Win # contests against others"), 'n', {1, 5, 25}},
        {"races", Contests, TrMark("Contender"), TrMark("Deliver in # contests"), 'n', {1, 10, 50}},
        {"clean", Clean, TrMark("Not a crumb"), TrMark("Deliver # loads in a row without losing one"), 'n', {10, 30, 100}, true},
        {"upright", Clean, TrMark("Shiny side up"), TrMark("Spend # in machines without one being recovered"), 'h', {2, 10, 40}},
        {"levels", Upgrades, TrMark("Workshop regular"), TrMark("Buy # upgrade levels"), 'n', {1, 15, 50}},
        {"tuned", Upgrades, TrMark("Finely tuned"), TrMark("Bring one upgrade to level #"), 'n', {3, 6, 10}},
        {"eight", Upgrades, TrMark("Full service"), TrMark("Bring all eight upgrades to level #"), 'n', {1, 3, 6}},
        {"fleet", Upgrades, TrMark("Full yard"), TrMark("Own # kinds of machines and tools"), 'n', {10, 16, 24}},
        {"maps", Explore, TrMark("Surveyor"), TrMark("Earn money on # maps"), 'n', {2, 3, 5}},
        {"games", Explore, TrMark("New ground"), TrMark("Deliver in # different saves or sessions"), 'n', {3, 10, 30}},
        {"driven", Explore, TrMark("Road trip"), TrMark("Drive # in machines"), 'k', {10, 100, 1000}},
        {"walked", Explore, TrMark("Boots on the ground"), TrMark("Walk #"), 'k', {1, 5, 25}},
        {"jobs", Jobs, TrMark("Signed and sealed"), TrMark("Finish # jobs"), 'n', {1, 10, 50}, true},
        {"bonus", Jobs, TrMark("Extra on top"), TrMark("Earn # in job bonuses"), '$', {1e4, 1e5, 1e6}, true},
        {"rush", Jobs, TrMark("Against the clock"), TrMark("Finish # rush jobs in time"), 'n', {1, 10, 30}, true},
        {"tidy", Jobs, TrMark("Clean sheet"), TrMark("Finish # clean runs"), 'n', {1, 5, 20}, true},
        {"joint", Jobs, TrMark("Many hands"), TrMark("Finish # jobs for a company"), 'n', {1, 10, 50}, true},
        {"name", Jobs, TrMark("A good name"), TrMark("Reach level # with your own jobs"), 'n', {2, 5, 8}, true},
        {"firm", Jobs, TrMark("Going concern"), TrMark("Be in a company of level #"), 'n', {2, 5, 8}, true},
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
    if (id == "upright") return p.deeds.upright_best;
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
    return form(unit == 't' ? Tr("%s t") : unit == 'k' ? Tr("%s km") : Trn(v == 1 ? 1 : 2, "%s hour", "%s hours"), s.c_str());
}
std::string award_text(const AwardKind& k, int step) {
    std::string s = TrOf(k.how);
    const size_t i = s.find('#');
    const double v = k.at[std::clamp(step, 1, k.steps()) - 1];
    if (i == std::string::npos) return s;
    s.replace(i, 1, number(k.unit, v, true));
    if (k.unit == 'n' && v == 1)                         // "1 games", "1 times". English only: the other languages say it in a way that fits every number
        for (auto [many, one] : std::initializer_list<std::pair<const char*, const char*>>{{"1 different people", "someone else"}, {"1 games", "a game"}, {"1 times", "once"}, {"1 contests", "a contest"}, {"1 upgrade levels", "an upgrade level"}, {"1 jobs", "a job"}, {"1 rush jobs", "a rush job"}, {"1 clean runs", "a clean run"}})
            if (const size_t a = s.find(many); a != std::string::npos) s.replace(a, strlen(many), one);
    return s;
}
std::string award_progress(const AwardKind& k, double v, int step) {
    const double to = k.at[std::clamp(step, 1, k.steps()) - 1];
    return form(Tr("%s of %s"), number(k.unit, std::min(v, to), false).c_str(), number(k.unit, to, true).c_str());
}
const char* step_name(const AwardKind& k, int step) { static const char* const n[] = {"", TrMark("bronze"), TrMark("silver"), TrMark("gold")}; return k.steps() == 1 ? "" : n[std::clamp(step, 0, 3)]; }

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
        if (k.past && !b.step) continue;
        if (b.step < k.steps() && !k.past) {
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
