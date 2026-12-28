#include "jobs.h"
#include "lines.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>

namespace mm {
namespace {
constexpr int kMinute = 60 * kSecond;
constexpr size_t kPast = 30, kSentPast = 12, kPeople = 256, kLots = 200, kDrawn = 200, kCuts = 300, kBits = 200, kNumbers = 60, kOffers = 16, kTasks = 64;
constexpr int kNeedLevel[4] = {1, 1, 2, 4}, kEvery = 3 * kMinute, kTruck = 10 * kMinute;      // a new offer every three minutes while there is room; how long a job waits for the load-out's truck
constexpr double kFrom[10] = {0, 25, 75, 175, 400, 800, 1500, 2800, 5000, 9000};        // in thousands of finished work
constexpr int kRates[3][4] = {{25, 28, 32, 36}, {42, 48, 55, 62}, {70, 80, 90, 100}};

struct Dice {                                            // the same everywhere, whatever the compiler
    uint64_t s;
    uint64_t next() { uint64_t z = (s += 0x9E3779B97F4A7C15ull); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return z ^ (z >> 31); }
    int of(int n) { return n > 0 ? (int)(next() % (uint64_t)n) : 0; }
    double part() { return (double)(next() >> 11) / 9007199254740992.0; }
};
uint64_t hash(const std::string& s) { uint64_t h = 1469598103934665603ull; for (unsigned char c : s) h = (h ^ c) * 1099511628211ull; return h; }
double tidy(double t) { return t >= 100 ? std::round(t / 10) * 10 : t >= 20 ? std::round(t / 5) * 5 : std::max(1.0, std::round(t)); }
std::string low(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
std::string tonnes(double t) { char s[32]; print(s, sizeof s, std::fabs(t - std::round(t)) < 0.05 ? "%.0f t" : "%.1f t", t); return s; }
Person& person(Book& b, const std::string& id, const std::string& name) {
    static Person none;
    if (!b.people.count(id) && b.people.size() >= kPeople) return none = {};
    Person& p = b.people[id];
    if (!name.empty()) p.name = clip(name, 40);
    return p;
}
std::vector<Worker> workers(const Task& t) {             // whoever brought something that counts, most first
    std::map<std::string, Worker> by;
    for (const Bit& p : t.parts) if (p.round == t.round) { Worker& w = by[p.id]; w.id = p.id; w.t += p.t[0] + p.t[1]; w.worth += p.worth; }
    std::vector<Worker> v;
    for (auto& [id, w] : by) v.push_back(w);
    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.worth > b.worth; });
    return v;
}
void put_away(Book& b, size_t i, End how, long long now) {
    Task t = std::move(b.tasks[i]);
    b.tasks.erase(b.tasks.begin() + i);
    t.end = how; t.when = now;
    if (t.shares.empty()) t.shares = workers(t);
    for (Worker& w : t.shares) if (const auto p = b.people.find(w.id); p != b.people.end()) w.name = p->second.name;
    t.bonus = how == End::Done ? t.bonus : 0;
    t.spills.clear();
    // done by one player alone: what came when is kept until the account that has the bonus is written, for reopen
    if (how != End::Done || t.shares.size() != 1) t.parts.clear(); else if (!t.out) t.out = std::max(1, b.clock);
    b.past.push_back(std::move(t));
    if (b.past.size() > kPast) b.past.erase(b.past.begin());
}
void fail(Book& b, size_t i, End how, long long now, std::vector<Event>& ev) {
    const Task& t = b.tasks[i];
    double loss = t.o.worth / 1000 * (how == End::Late ? 0.10 : 0.05);
    if (how == End::Dropped && t.parts.empty() && (!t.o.ticks || t.o.ticks - t.left < 2 * kMinute)) loss = 0;       // thought better of it
    auto less = [&](double& rep) { rep = std::max(0.0, rep - loss); };
    if (const auto f = b.firms.find(t.firm); t.firm) { if (f != b.firms.end()) { less(f->second.rep); f->second.failed += how != End::Dropped; } }
    else { Person& p = person(b, t.who, ""); less(p.rep); p.failed += how != End::Dropped; }
    ev.push_back({how == End::Late ? 'l' : how == End::Spilled ? 's' : 'x', t.o.n, t.who});
    put_away(b, i, how, now);
}
void finish(Book& b, size_t i, long long now, std::vector<Event>& ev) {
    Task& t = b.tasks[i];
    t.bonus = std::round(bonus_now(t) * 100) / 100;
    t.shares = workers(t);
    double worth = 0, rest = t.bonus, all_t = 0;
    for (auto& w : t.shares) { worth += w.worth; all_t += w.t; }
    const double fits = worth > 0 ? std::min(1.0, 2 * t.o.worth / worth) : 0;
    for (size_t k = t.shares.size(); k-- > 0;) {         // the first has the odd cent
        Worker& w = t.shares[k];
        w.bonus = k ? std::floor(t.bonus * w.worth / worth * 100) / 100 : rest;
        rest -= w.bonus;
        b.pay.sums[w.id] += w.bonus;
        Person& p = person(b, w.id, "");
        p.done++; p.worth += w.worth; p.bonus += w.bonus; p.tonnes += w.t; p.rep += w.worth * fits / 1000;
        p.rush += t.o.grade == Grade::Rush && t.o.ticks > 0; p.clean += t.o.want == Want::Clean; p.together += t.firm != 0;
        ev.push_back({'d', t.o.n, w.id, w.bonus});
    }
    if (const auto f = b.firms.find(t.firm); f != b.firms.end()) { Firm& g = f->second; g.done++; g.worth += worth; g.bonus += t.bonus; g.tonnes += all_t; g.rep += worth * fits / 1000; }
    put_away(b, i, End::Done, now);
}
bool complete(const Task& t) {
    if (t.o.want == Want::Loads || t.o.want == Want::Big) return progress(t) >= (t.o.want == Want::Big ? 1 : t.o.need[0]);
    for (int k = 0; k < (t.o.want == Want::Mix ? 2 : 1); k++) if (t.o.need[k] - progress(t, k) > std::max(0.05, t.o.need[k] * 0.002)) return false;
    return true;
}
struct Use { int tick; std::string ore; double t, price; };
std::vector<Use> uses_of(Book& b, const Delivery& d) {   // what was sold, by when it can have been for a job at the earliest
    std::vector<Use> v;
    double sum = 0;
    for (auto& [m, a] : d.ores) if (a.tonnes > 0) sum += a.value;
    if (!(sum > 0)) { if (d.tonnes > 0) v.push_back({d.truck ? INT_MIN : d.tick, "", d.tonnes, d.money / d.tonnes}); return v; }
    for (auto& [m, a] : d.ores) {
        if (!(a.tonnes > 0)) continue;
        const double price = a.value / a.tonnes * d.money / sum;
        if (!d.truck) { v.push_back({d.tick, m, a.tonnes, price}); continue; }
        double lay = 0, want = a.tonnes;
        for (const Lot& l : b.lots) if (l.id == d.id && l.ore == m) lay += l.t;
        const double more = lay > 0 ? std::clamp(want / lay, 1.0, 1.3) : 1;       // the belts empty the hopper while it is being filled: a little of it is never seen
        for (Lot& l : b.lots) {                          // what went in first comes out first
            if (l.id != d.id || l.ore != m || want < 1e-6) continue;
            const double t = std::min(l.t * more, want);
            v.push_back({l.tick, m, t, price});
            want -= t;
            b.drawn.push_back({d.tick, {l.tick, l.id, l.ore, t / more}});
            l.t -= t / more;
        }
        if (want > 1e-6) v.push_back({INT_MIN, m, want, price});
    }
    std::erase_if(b.lots, [](const Lot& l) { return l.t < 0.001; });
    if (b.drawn.size() > kDrawn) b.drawn.erase(b.drawn.begin(), b.drawn.end() - kDrawn);
    return v;
}
bool in_time(const Task& t, int tick) { return tick >= t.tick && (!t.out || tick <= t.out); }
bool on_its_way(const Book& b, const Task& t) {          // it was tipped into the load-out in time: a truck still has to take it
    return std::any_of(b.lots.begin(), b.lots.end(), [&](const Lot& l) { return l.t > 0.05 && in_time(t, l.tick) && works(b, t, l.id) && (t.o.ore[0].empty() || counts_as(l.ore, t.o.ore[0]) || counts_as(l.ore, t.o.ore[1])); });
}
int rank(const Task& t) { static const int r[kWants] = {0, 4, 2, 1, 3, 0}; return r[(int)t.o.want]; }        // the job that is hardest to feed goes first
}  // namespace
bool works(const Book& b, const Task& t, const std::string& id) { const auto f = b.firms.find(t.firm); return t.firm ? f != b.firms.end() && f->second.members.count(id) : t.who == id; }

const char* client_name(int i) {                         // made up
    static const char* const n[] = {"Hilltop Brickworks", "Old Mill Foundry", "Kettle and Daughters", "Lakeside Glass", "Copperline Rail", "Mason Street Builders", "Fernwood Council", "Three Bridges Cement", "Bluebell Potteries", "Harrow Dam Works", "Sixpenny Tramway", "Eastgate Harbour"};
    return n[(unsigned)i % std::size(n)];
}
const char* grade_name(Grade g) { return g == Grade::Rush ? "Rush" : g == Grade::Normal ? "Normal" : "Relaxed"; }
const char* end_name(End e) { static const char* const n[kEnds] = {"Running", "Done", "Out of time", "Dropped", "Too many spills"}; return n[std::clamp((int)e, 0, kEnds - 1)]; }
int level_of(double rep) { int l = 1; while (l < 10 && rep + 1e-9 >= kFrom[l]) l++; return l; }
double level_from(int l) { return kFrom[std::clamp(l, 1, 10) - 1]; }
int places_of(const Book& b, const JobRule& r) {
    int best = 1;
    for (auto& [id, f] : b.firms) best = std::max(best, level_of(f.rep));
    return std::min(kMostPlaces, std::clamp(r.places, 3, 10) + (best - 1) / 2);
}
bool counts_as(const std::string& material, const std::string& ore) {
    if (material.empty() || ore.empty()) return false;
    const std::string n = ore_name(material);
    return n == ore || n.starts_with(ore + " ");
}
std::string time_text(double s) {
    char t[32];
    const int v = (int)std::ceil(std::clamp(s, 0.0, 1e8));
    if (v >= 3600 && v / 60 % 60 == 0) print(t, sizeof t, "%d h", v / 3600);
    else if (v >= 3600) print(t, sizeof t, "%d h %02d min", v / 3600, v / 60 % 60);
    else if (v >= 600) print(t, sizeof t, "%d min", v / 60);
    else print(t, sizeof t, "%d:%02d", v / 60, v % 60);
    return t;
}

Market market_of(const Store& s, const Board& b) {
    Market m;
    Ores all;
    auto add = [&](const Ores& o) { for (auto& [n, a] : o) { all[n].value += a.value; all[n].tonnes += a.tonnes; } };
    auto of = [&](const Board& o) { for (auto& r : o.rows) add(r.ores); add(o.loose_ores); };
    auto place = [](const Board& o) { return o.map.substr(0, o.map.find(" (save ")); };
    of(b);
    for (auto& [id, f] : b.hopper) add(f.ores);
    for (const Board& o : s.boards) if (&o != &b && o.uid != b.uid && !place(o).empty() && place(o) == place(b)) of(o);
    std::map<std::string, Amount> by;
    for (auto& [n, a] : all) if (a.tonnes >= 1 && a.value / a.tonnes >= 100) { const std::string name = ore_name(n); Amount& t = by[name.substr(0, name.find(' '))]; t.value += a.value; t.tonnes += a.tonnes; }
    for (auto& [n, a] : by) m.ores.push_back({n, a.value / a.tonnes});
    std::vector<double> loads;
    double t = 0, money = 0, ticks = 0;
    int last = -1;
    for (size_t i = b.sales.size() > 60 ? b.sales.size() - 60 : 0; i < b.sales.size(); i++) {
        const Sale& e = b.sales[i];
        if (!(e.money > 0) || !(e.tonnes > 0)) continue;
        money += e.money; t += e.tonnes;
        if (last >= 0) ticks += std::clamp(e.tick - last, 0, 10 * kMinute);       // a longer gap was something else than hauling
        last = e.tick;
        if (e.tonnes >= 0.5) loads.push_back(e.tonnes);
    }
    if (loads.empty()) return m;
    std::sort(loads.begin(), loads.end());
    m.load = std::clamp(loads[loads.size() / 2], 1.0, 500.0); m.best = std::clamp(loads.back(), m.load, 500.0);
    m.price = std::clamp(money / t, 10.0, 5000.0);
    if (loads.size() >= 4 && ticks > 2 * kMinute) m.pace = std::clamp(t / (ticks / (60.0 * kMinute)), 20.0, 300.0);
    else m.pace = std::clamp(m.load * 4, 20.0, 80.0);
    return m;
}

int bonus_rate(const Offer& o, const JobRule& r) {
    const int extra = o.want == Want::Clean || o.want == Want::Mix ? 5 : 0;
    return std::min(100, kRates[r.deadlines ? std::clamp((int)o.grade, 0, 2) : 0][std::clamp(o.size, 0, 3)] + extra);
}
Offer make_offer(const std::string& save, int n, const Market& m, int level, bool starter, const std::vector<Offer>& beside) {
    Offer o;
    for (int again = 0; again < 8; again++) {
        Dice d{hash(save) ^ (uint64_t)n * 0xD6E8FEB86659FD93ull ^ (uint64_t)again << 48};
        o = {};
        o.n = n; o.starter = starter; o.client = d.of(12);
        const int kind = d.of(100), sized = d.of(100), graded = d.of(100);
        const double shake = 0.8 + 0.4 * d.part();
        o.left = (30 + d.of(26)) * kMinute;
        if (starter) {
            o.want = kind < 60 ? Want::Any : Want::Loads; o.grade = Grade::Relaxed;
            o.need[0] = o.want == Want::Any ? std::max(3.0, tidy(m.load * 1.5 * shake)) : 2;
            if (o.want == Want::Loads) o.need[1] = std::max(1.0, std::floor(m.load * 0.5));
            o.worth = (o.want == Want::Any ? o.need[0] : 2 * m.load) * m.price;
            o.rate = bonus_rate(o, {});
            return o;
        }
        static const int mix[4][3] = {{55, 90, 100}, {35, 75, 97}, {22, 60, 88}, {12, 45, 78}};
        const int* w = mix[level >= 6 ? 3 : level >= 4 ? 2 : level >= 2 ? 1 : 0];
        o.size = sized < w[0] ? 0 : sized < w[1] ? 1 : sized < w[2] ? 2 : 3;
        const bool ore = !m.ores.empty();
        o.want = kind < 35 ? (ore ? Want::Ore : Want::Any) : kind < 48 ? Want::Any : kind < 63 ? Want::Loads : kind < 73 ? Want::Big : kind < 88 ? Want::Clean : m.ores.size() > 1 ? Want::Mix : ore ? Want::Ore : Want::Any;
        o.grade = graded < 30 ? Grade::Relaxed : graded < 75 ? Grade::Normal : Grade::Rush;
        static const double minutes[4] = {12, 30, 60, 120};
        double t = std::max(m.load, m.pace * minutes[o.size] / 60 * (1 + 0.1 * (std::clamp(level, 1, 10) - 1)) * shake), est;
        switch (o.want) {
        case Want::Ore: { const auto& e = m.ores[d.of((int)m.ores.size())]; o.ore[0] = e.first; o.need[0] = t = std::max(3.0, tidy(t)); o.worth = t * e.second; break; }
        case Want::Mix: {
            const int a = d.of((int)m.ores.size()), c = (a + 1 + d.of((int)m.ores.size() - 1)) % (int)m.ores.size();
            const double part = 0.4 + 0.25 * d.part();
            o.ore[0] = m.ores[a].first; o.ore[1] = m.ores[c].first;
            o.need[0] = std::max(2.0, tidy(t * part)); o.need[1] = std::max(2.0, tidy(t * (1 - part))); t = o.need[0] + o.need[1];
            o.worth = o.need[0] * m.ores[a].second + o.need[1] * m.ores[c].second;
            break;
        }
        case Want::Loads: o.need[0] = std::clamp(std::round(t / m.load), 2.0, 20.0); o.need[1] = std::max(1.0, std::floor(m.load * 0.6)); t = o.need[0] * m.load; o.worth = t * m.price; break;
        case Want::Big: o.size = 0; o.need[0] = std::max(1.0, std::floor(m.best * (0.7 + 0.2 * d.part()))); t = std::max(m.best, m.pace * 0.2); o.worth = m.best * m.price; break;
        default: o.need[0] = t = std::max(3.0, tidy(t * (o.want == Want::Clean ? 0.8 : 1))); o.worth = t * m.price; break;
        }
        o.level = kNeedLevel[o.size];
        est = t / m.pace * 60;
        const double given = o.grade == Grade::Relaxed ? 0 : o.grade == Grade::Normal ? std::max(20.0, 2 * est + 10) : std::max(10.0, 1.25 * est + 6);
        o.ticks = (int)(std::ceil(std::min(given, 600.0) / 5) * 5) * kMinute;
        o.rate = bonus_rate(o, {});
        if (std::none_of(beside.begin(), beside.end(), [&](const Offer& e) { return !e.starter && e.want == o.want && e.ore[0] == o.ore[0] && e.size == o.size; })) break;      // not the same twice
    }
    return o;
}

double progress(const Task& t, int k) {
    double v = 0;
    const bool loads = t.o.want == Want::Loads || t.o.want == Want::Big;
    for (const Bit& p : t.parts) if (p.round == t.round) v += loads ? p.loads : p.t[k & 1];
    return v;
}
double part_done(const Task& t) {
    if (t.end == End::Done) return 1;
    if (t.o.want == Want::Big) return std::min(1.0, progress(t));
    const double all = t.o.need[0] + (t.o.want == Want::Mix ? t.o.need[1] : 0);
    double have = std::min(progress(t), t.o.need[0]);
    if (t.o.want == Want::Mix) have += std::min(progress(t, 1), t.o.need[1]);
    return all > 0 ? std::clamp(have / all, 0.0, 1.0) : 0;
}
double counted_worth(const Task& t) { double v = 0; for (const Bit& p : t.parts) if (p.round == t.round) v += p.worth; return v; }
double bonus_now(const Task& t) { return std::min(counted_worth(t), 2 * t.o.worth) * t.o.rate / 100; }
std::string offer_title(const Offer& o) {
    switch (o.want) {
    case Want::Ore: return tonnes(o.need[0]) + " of " + low(o.ore[0]);
    case Want::Mix: return tonnes(o.need[0]) + " of " + low(o.ore[0]) + ", " + tonnes(o.need[1]) + " of " + low(o.ore[1]);
    case Want::Loads: return std::to_string((int)o.need[0]) + " loads of " + tonnes(o.need[1]) + " or more";
    case Want::Big: return "One load of " + tonnes(o.need[0]) + " or more";
    case Want::Clean: return tonnes(o.need[0]) + " without a spill";
    default: return tonnes(o.need[0]) + " of any ore";
    }
}
std::string offer_rule(const Offer& o) {
    switch (o.want) {
    case Want::Ore: return "Only " + low(o.ore[0]) + " counts. Everything else in the bed is sold as usual.";
    case Want::Mix: return "Both amounts have to be delivered, in any order.";
    case Want::Loads: return "Each delivery has to be that big. At the load-out, your part of a truck is what counts.";
    case Want::Big: return "All of it in one delivery. At the load-out, your part of one truck is what counts.";
    case Want::Clean: return "Anything you sell counts, but a tip-over or lost ore starts the count again. The third one ends the job.";
    default: return "Anything you sell counts, soil and gravel too.";
    }
}

std::vector<Event> pass_time(Book& b, const JobRule& r, const Market& m, int tick, int grace, long long now, const std::function<bool(const Task&)>& waits) {
    std::vector<Event> ev;
    const int dt = b.clock ? std::clamp(tick - b.clock, 0, 10 * kMinute) : 0;
    b.clock = tick;
    if (!r.on) return ev;
    for (size_t i = b.tasks.size(); i-- > 0;) {
        Task& t = b.tasks[i];
        if (!r.deadlines || !t.o.ticks) continue;
        if (!t.out && (t.left -= dt) <= 0) { t.out = tick + t.left; t.left = 0; }       // what was sold up to then still counts, also when word of it comes later
        if (t.out && tick - t.out >= grace && !(waits && waits(t)) && !(tick - t.out < kTruck && on_its_way(b, t))) fail(b, i, End::Late, now, ev);
    }
    for (Offer& o : b.offers) o.left -= dt;
    const size_t had = b.offers.size();
    std::erase_if(b.offers, [](const Offer& o) { return o.left <= 0; });
    b.refill = std::max(0, b.refill - dt);
    int level = 1;
    for (auto& [id, p] : b.people) level = std::max(level, level_of(p.rep));
    for (auto& [id, f] : b.firms) level = std::max(level, level_of(f.rep));
    const size_t places = (size_t)places_of(b, r);
    const bool empty = b.offers.empty() && b.next == 1;
    bool made = false;
    if (std::none_of(b.offers.begin(), b.offers.end(), [](const Offer& o) { return o.starter; })) { b.offers.insert(b.offers.begin(), make_offer(b.uid, b.next, m, level, true)); b.next++; made = true; }
    while (b.offers.size() < places && (empty || b.refill == 0)) {
        b.offers.push_back(make_offer(b.uid, b.next, m, level, false, b.offers));
        if (empty) b.offers.back().left = (int)(b.offers.back().left * (0.35 + 0.65 * (double)b.offers.size() / places));      // they do not all go at once
        b.next++; made = true;
        if (!empty) { b.refill = kEvery; break; }
    }
    if (b.offers.size() >= places && !b.refill) b.refill = kEvery;
    if (made || had != b.offers.size()) ev.push_back({'o', 0});
    return ev;
}
void watch_spills(Book& b, const Board& board, long long now, std::vector<Event>& ev) {
    for (size_t i = b.tasks.size(); i-- > 0;) {
        Task& t = b.tasks[i];
        bool over = false;
        for (const Row& r : board.rows) {
            if (!works(b, t, r.id)) continue;
            const int n = r.tips + r.dumps + r.ways;
            const auto had = t.spills.find(r.id);
            if (had == t.spills.end()) { if (t.spills.size() < 64) t.spills[r.id] = n; continue; }
            const int d = n - had->second;
            had->second = n;
            t.spilled = std::max(0, t.spilled + d);
            if (!d || t.o.want != Want::Clean) continue;
            if (d > 0) { t.round++; ev.push_back({'r', t.o.n, r.id}); over |= t.round > 2; }
            else if (t.round > 0) { for (Bit& p : t.parts) if (p.round == t.round) p.round--; t.round--; }      // it was a stockpile after all: what it broke off counts again
        }
        // someone without a row has not spilled yet: their first one has to count
        auto start = [&](const std::string& id) { if (!t.spills.count(id) && t.spills.size() < 64 && std::none_of(board.rows.begin(), board.rows.end(), [&](const Row& r) { return r.id == id; })) t.spills[id] = 0; };
        if (!t.firm) start(t.who); else if (const auto f = b.firms.find(t.firm); f != b.firms.end()) for (auto& [id, m] : f->second.members) start(id);
        if (over) fail(b, i, End::Spilled, now, ev);
        else if (t.o.want == Want::Clean && complete(t)) finish(b, i, now, ev);
    }
}
void loaded(Book& b, int tick) {
    for (Task& t : b.tasks) {
        std::erase_if(t.parts, [&](const Bit& p) { return p.tick > tick; });
        if (t.o.ticks && b.clock) {                      // time and progress go together, both ways: loading back and forth wins none
            const int from = std::max(tick, t.tick), left = std::min(t.left + ((t.out ? t.out : b.clock) - from), t.o.ticks);
            t.left = std::max(0, left); t.out = left > 0 ? 0 : from + left;
        }
        t.tick = std::min(t.tick, tick);
    }
    std::erase_if(b.cuts, [&](const Cut& c) { return c.tick > tick; });
    std::vector<Lot> back;
    for (const Drawn& d : b.drawn) if (d.tick > tick) back.push_back(d.lot);
    std::erase_if(b.drawn, [&](const Drawn& d) { return d.tick > tick; });
    b.lots.insert(b.lots.end(), back.begin(), back.end());
    std::erase_if(b.lots, [&](const Lot& l) { return l.tick > tick; });
    std::stable_sort(b.lots.begin(), b.lots.end(), [](const Lot& a, const Lot& c) { return a.tick < c.tick; });
    b.clock = tick;
}
bool reopen(Book& b, const std::string& me, int tick, double owed) {
    bool any = false;
    for (size_t i = b.past.size(); i-- > 0;) {           // newest first: the last bonuses are the ones the account does not have
        Task& p = b.past[i];
        const auto w = std::find_if(p.shares.begin(), p.shares.end(), [&](const Worker& s) { return s.id == me; });
        if (p.end != End::Done || w == p.shares.end()) continue;
        if (w->bonus > owed + 0.005) break;
        owed -= w->bonus;
        const auto f = b.firms.find(p.firm);
        if (p.shares.size() != 1 || (p.firm && f == b.firms.end()) || b.tasks.size() >= kTasks || std::none_of(p.parts.begin(), p.parts.end(), [&](const Bit& q) { return q.tick > tick; })) continue;
        const Worker s = *w;
        const double rep = s.worth * (s.worth > 0 ? std::min(1.0, 2 * p.o.worth / s.worth) : 0) / 1000;
        auto less = [&](auto& of) { of.done = std::max(0, of.done - 1); of.worth = std::max(0.0, of.worth - s.worth); of.bonus = std::max(0.0, of.bonus - s.bonus); of.tonnes = std::max(0.0, of.tonnes - s.t); of.rep = std::max(0.0, of.rep - rep); };
        Person& q = person(b, me, "");
        less(q); if (p.firm) less(f->second);
        q.rush = std::max(0, q.rush - (p.o.grade == Grade::Rush && p.o.ticks > 0)); q.clean = std::max(0, q.clean - (p.o.want == Want::Clean)); q.together = std::max(0, q.together - (p.firm != 0));
        b.pay.sums[me] = std::max(0.0, b.pay.sums[me] - s.bonus);
        Task t = std::move(p);
        b.past.erase(b.past.begin() + i);
        t.end = End::Running; t.bonus = 0; t.when = 0; t.shares.clear();
        if (!t.o.ticks) t.out = 0;
        b.tasks.push_back(std::move(t));
        any = true;
    }
    return any;
}
void rename_id(Book& b, const std::string& from, const std::string& to) {
    if (from == to || from.empty() || to.empty()) return;
    if (const auto p = b.people.find(from); p != b.people.end()) {
        const Person o = p->second;
        b.people.erase(p);
        Person& n = b.people[to];
        if (n.name.empty()) n.name = o.name;
        n.rep += o.rep; n.worth += o.worth; n.bonus += o.bonus; n.tonnes += o.tonnes; n.done += o.done; n.failed += o.failed; n.rush += o.rush; n.clean += o.clean; n.together += o.together;
    }
    auto move = [&](auto& by) { if (auto e = by.extract(from)) { e.key() = to; by.insert(std::move(e)); } };
    for (auto* v : {&b.tasks, &b.past}) for (Task& t : *v) {
        if (t.who == from) t.who = to;
        for (Bit& p : t.parts) if (p.id == from) p.id = to;
        for (Worker& w : t.shares) if (w.id == from) w.id = to;
        move(t.spills);
    }
    for (auto& [n, f] : b.firms) { move(f.members); move(f.invited); move(f.asking); }
    for (Lot& l : b.lots) if (l.id == from) l.id = to;
    for (Drawn& d : b.drawn) if (d.lot.id == from) d.lot.id = to;
    for (Cut& c : b.cuts) if (c.id == from) c.id = to;
    b.pay.rename(from, to);
}

void add_lot(Book& b, const std::string& id, const Ores& ores, int tick) {
    for (auto& [m, a] : ores) {
        if (!sound(a.tonnes) || m.empty() || id.empty()) continue;
        Lot* last = nullptr;
        for (Lot& l : b.lots) if (l.id == id && l.ore == m) last = &l;
        // one heap with the last, unless a job was taken or ran out of time in between
        if (last && tick - last->tick < 20 * kSecond && tick >= last->tick && std::none_of(b.tasks.begin(), b.tasks.end(), [&](const Task& t) { return (t.tick > last->tick && t.tick <= tick) || (t.out >= last->tick && t.out < tick && t.out); })) { last->t += a.tonnes; continue; }
        b.lots.push_back({tick, id, m, a.tonnes});
    }
    if (b.lots.size() > kLots) b.lots.erase(b.lots.begin(), b.lots.end() - kLots);
}
Ores checked(const Ores& o, double money, double tonnes, const Ores* prices) {
    double t = 0, v = 0;
    Ores out;
    for (auto& [m, a] : o) {
        if (!std::isfinite(a.tonnes) || a.tonnes < 0 || out.size() >= 32) return {};
        double value = a.value;
        if (prices) { const auto p = prices->find(m); if (p == prices->end()) return {}; value = a.tonnes * p->second.value; }
        if (!std::isfinite(value) || value < 0) return {};
        out[m] = {value, a.tonnes}; t += a.tonnes; v += value;
    }
    if (std::fabs(t - tonnes) > 0.15 + tonnes * 0.03 || std::fabs(v - money) > 5 + money * 0.03) return {};
    return out;
}
double settle(Book& b, const JobRule& r, const Delivery& d, long long now, std::vector<Event>& ev, std::vector<Hit>* hits) {
    if (!r.on || !sound(d.money) || !(d.tonnes > 0) || !std::isfinite(d.tonnes) || d.id.empty()) return d.money;
    std::vector<Use> uses = uses_of(b, d);
    std::vector<int> order;
    for (const Task& t : b.tasks) if (works(b, t, d.id) && d.tick >= t.tick) order.push_back(t.o.n);
    auto find = [&](int n) { size_t i = 0; while (i < b.tasks.size() && b.tasks[i].o.n != n) i++; return i; };
    auto hurry = [&](const Task& t) { return t.o.ticks ? t.left : INT_MAX; };
    std::stable_sort(order.begin(), order.end(), [&](int x, int y) { const Task &p = b.tasks[find(x)], &q = b.tasks[find(y)]; return rank(p) != rank(q) ? rank(p) < rank(q) : hurry(p) < hurry(q); });
    double job = 0;
    for (const int n : order) {
        const size_t i = find(n);
        if (i >= b.tasks.size()) continue;
        Task& t = b.tasks[i];
        const Offer& o = t.o;
        Bit part{d.tick, d.id, {}, 0, 0, t.round};
        if (o.want == Want::Loads || o.want == Want::Big) {
            double all = 0;
            for (const Use& u : uses) if (in_time(t, u.tick)) all += u.t;
            if (all + 0.005 < (o.want == Want::Big ? o.need[0] : o.need[1])) continue;
            for (Use& u : uses) if (in_time(t, u.tick)) { part.t[0] += u.t; part.worth += u.t * u.price; u.t = 0; }
            part.loads = 1;
        } else for (int k = 0; k < (o.want == Want::Mix ? 2 : 1); k++) {
            double room = o.need[k] - progress(t, k);
            for (Use& u : uses) {
                if (room <= 1e-9 || u.t <= 0 || !in_time(t, u.tick) || (!o.ore[k].empty() && !counts_as(u.ore, o.ore[k]))) continue;
                const double take = std::min(u.t, room);
                u.t -= take; room -= take; part.t[k] += take; part.worth += take * u.price;
            }
        }
        if (part.t[0] + part.t[1] <= 0) continue;
        job += part.worth;
        if (hits) hits->push_back({o.n, part.t[0] + part.t[1], part.worth});
        t.parts.push_back(part);
        if (t.parts.size() > kBits)                      // the two oldest of one player become one
            for (size_t x = 0, y = 1; y < t.parts.size(); y++) if (t.parts[y].id == t.parts[x].id && t.parts[y].round == t.parts[x].round) {
                Bit& q = t.parts[y]; const Bit& p = t.parts[x];
                q.t[0] += p.t[0]; q.t[1] += p.t[1]; q.worth += p.worth; q.loads += p.loads;
                t.parts.erase(t.parts.begin() + x);
                break;
            }
        if (complete(t)) finish(b, i, now, ev);
    }
    job = std::min(job, d.money);
    return job + (d.money - job) * std::clamp(r.outside, 0, 100) / 100.0;
}
double would_pay(const Book& b, const JobRule& r, const Delivery& d) { Book c = b; std::vector<Event> ev; return settle(c, r, d, 0, ev); }
double cut_of(const Book& b, const std::string& id) { double v = 0; for (const Cut& c : b.cuts) if (c.id == id) v += c.money; return v; }
void note_cut(Book& b, const std::string& id, double money, int tick) {
    if (!sound(money) || money < 0.01) return;
    b.cuts.push_back({tick, id, money});
    if (b.cuts.size() > kCuts)
        for (size_t y = 1; y < b.cuts.size(); y++) if (b.cuts[y].id == b.cuts[0].id) { b.cuts[y].money += b.cuts[0].money; b.cuts.erase(b.cuts.begin()); break; }
    if (b.cuts.size() > kCuts) b.cuts.erase(b.cuts.begin());
}

// ---- companies
Firm* firm_of(Book& b, const std::string& id) { for (auto& [n, f] : b.firms) if (f.members.count(id)) return &f; return nullptr; }
const Firm* firm_of(const Book& b, const std::string& id) { return firm_of(const_cast<Book&>(b), id); }
std::vector<const Firm*> firms_ranked(const Book& b) {
    std::vector<const Firm*> v;
    for (auto& [n, f] : b.firms) v.push_back(&f);
    std::stable_sort(v.begin(), v.end(), [](auto* a, auto* c) { return a->worth > c->worth; });
    return v;
}
std::string clean_name(const std::string& s) {
    std::string o;
    int n = 0, solid = 0;
    bool gap = false;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = (unsigned char)s[i];
        const int len = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        if (!len || i + len > s.size()) { i++; continue; }
        unsigned v = len == 1 ? c : c & (0xFF >> (len + 1));
        bool whole = true;
        for (int k = 1; k < len; k++) { whole &= ((unsigned char)s[i + k] & 0xC0) == 0x80; v = v << 6 | ((unsigned char)s[i + k] & 0x3F); }
        if (!whole) { i++; continue; }
        const bool letter = (v >= '0' && v <= '9') || (v >= 'A' && v <= 'Z') || (v >= 'a' && v <= 'z') || (v >= 0xC0 && v <= 0x17F && v != 0xD7 && v != 0xF7) ||
                            (v >= 0x386 && v <= 0x3CE && v != 0x387 && v != 0x38B && v != 0x38D && v != 0x3A2) || (v >= 0x400 && v <= 0x481) || (v >= 0x48A && v <= 0x4FF);       // Latin, Greek, Cyrillic: nothing that joins, turns around or hides
        if (v == ' ' || v == '\t' || v == 0xA0) gap = n > 0;
        else if (letter || (v < 0x80 && strchr("-'&.,!+#/()", (int)v))) {
            if (n + (gap ? 2 : 1) > 24) break;
            if (gap) { o += ' '; n++; gap = false; }
            o += s.substr(i, len); n++; solid += letter;
        }
        i += len;
    }
    return n >= 3 && solid >= 2 ? o : "";
}
const char* answer_text(int a) {
    static const char* const t[kAnswers] = {"Done", "That job is gone", "You have two jobs already: finish or drop one", "Your company has two jobs already", "That job needs a higher level", "You are in no company", "That is for the owner or a foreman",
        "You are in a company already", "A name has 3 to 24 letters", "There is a company of that name", "That is not there any more", "Jobs are off in this game", "There are enough companies", "That company is full", "Hand the company over first, or close it", "Asked already"};
    return t[a >= 0 && a < kAnswers ? a : kNoSuch];
}
static void leave_lists(Book& b, const std::string& id) { for (auto& [n, f] : b.firms) { f.invited.erase(id); f.asking.erase(id); } }
static void close_firm(Book& b, int n, long long now, std::vector<Event>& ev) {
    for (size_t i = b.tasks.size(); i-- > 0;) if (b.tasks[i].firm == n) { ev.push_back({'x', b.tasks[i].o.n, b.tasks[i].who}); put_away(b, i, End::Dropped, now); }
    b.firms.erase(n);
}
int decide(Book& b, const JobRule& r, const Ask& a, const std::string& id, const std::string& name, int tick, long long now, std::vector<Event>& ev) {
    if (id.empty()) return kNoSuch;
    if (!r.on) return kOff;
    Firm* f = firm_of(b, id);
    const int role = f ? f->members[id].role : kNobody;
    Person& me = person(b, id, name);
    if (f) f->members[id].name = me.name;
    auto join = [&](Firm& g, const std::string& who, const std::string& called) {
        if (firm_of(b, who)) { g.asking.erase(who); g.invited.erase(who); return (int)kHasFirm; }
        if (g.members.size() >= kMostMembers) return (int)kMembers;
        leave_lists(b, who);
        g.members[who] = {called, kDriver};
        return (int)kYes;
    };
    switch (a.what) {
    case 't': {
        for (const Task& t : b.tasks) if (t.o.n == a.n) return t.who == id ? kYes : kGone;         // asked twice: it is theirs already
        const auto o = std::find_if(b.offers.begin(), b.offers.end(), [&](const Offer& e) { return e.n == a.n; });
        if (o == b.offers.end()) return kGone;
        if (a.a && !f) return kNoFirm;
        if (a.a && role < kForeman) return kNotYours;
        const int firm = a.a ? f->id : 0;
        if (std::count_if(b.tasks.begin(), b.tasks.end(), [&](const Task& t) { return firm ? t.firm == firm : !t.firm && t.who == id; }) >= kMostEach) return firm ? kFirmFull : kFull;
        if (b.tasks.size() >= kTasks) return kFull;
        if (o->level > level_of(firm ? f->rep : me.rep)) return kLevel;
        Task t;
        t.o = *o; t.o.rate = bonus_rate(*o, r); if (!r.deadlines) t.o.ticks = 0;
        t.who = id; t.who_name = me.name; t.firm = firm; if (firm) t.firm_name = f->name; t.tick = tick; t.left = t.o.ticks;
        b.offers.erase(o);
        b.tasks.push_back(t);
        ev.push_back({'t', t.o.n, id});
        return kYes;
    }
    case 'x':
        for (size_t i = 0; i < b.tasks.size(); i++) if (b.tasks[i].o.n == a.n) {
            const Task& t = b.tasks[i];
            if (t.firm ? !f || f->id != t.firm || role < kForeman : t.who != id) return kNotYours;
            fail(b, i, End::Dropped, now, ev);
            return kYes;
        }
        return kNoSuch;
    case 'c': case 'e': {
        const std::string n = clean_name(a.text);
        if (a.what == 'c' && f) return role == kOwner && f->name == n ? kYes : kHasFirm;
        if (a.what == 'e' && role != kOwner) return f ? kNotYours : kNoFirm;
        if (n.empty()) return kBadName;
        for (auto& [k, g] : b.firms) if (&g != f && low(g.name) == low(n)) return kNameTaken;
        if (a.what == 'c') {
            if (b.firms.size() >= kMostFirms) return kFirms;
            leave_lists(b, id);
            f = &b.firms[b.next_firm]; f->id = b.next_firm++;
            f->members[id] = {me.name, kOwner};
        }
        f->name = n; f->colour = std::clamp(a.a, 0, kColours - 1); f->emblem = std::clamp(a.b, 0, kEmblems - 1);
        return kYes;
    }
    case 'i': {
        if (role < kForeman) return f ? kNotYours : kNoFirm;
        const auto p = b.people.find(a.who);
        if (p == b.people.end() || a.who == id) return kNoSuch;
        if (firm_of(b, a.who)) return kHasFirm;
        if (f->members.size() >= kMostMembers) return kMembers;
        if (f->asking.count(a.who)) return join(*f, a.who, p->second.name);     // both want it
        if (f->invited.count(a.who)) return kAlready;
        if (f->invited.size() >= kMostMembers) return kMembers;
        f->invited[a.who] = p->second.name;
        return kYes;
    }
    case 'j': {
        if (f) return f->id == a.n ? kYes : kHasFirm;
        const auto g = b.firms.find(a.n);
        if (g == b.firms.end()) return kNoSuch;
        if (g->second.invited.count(id)) return join(g->second, id, me.name);
        if (g->second.asking.count(id)) return kAlready;
        if (g->second.asking.size() >= kMostMembers) return kMembers;
        g->second.asking[id] = me.name;
        return kYes;
    }
    case 'y': case 'w': {
        const bool yes = a.what == 'y';
        if (!a.who.empty()) {                            // someone who asked to join
            if (role < kForeman) return f ? kNotYours : kNoFirm;
            if (f->members.count(a.who)) return kYes;
            const auto q = f->asking.find(a.who), v = f->invited.find(a.who);
            if (!yes) { if (q == f->asking.end() && v == f->invited.end()) return kNoSuch; f->asking.erase(a.who); f->invited.erase(a.who); return kYes; }
            return q == f->asking.end() ? (int)kNoSuch : join(*f, a.who, std::string(q->second));
        }
        const auto g = b.firms.find(a.n);
        if (g == b.firms.end()) return kNoSuch;
        if (yes && g->second.members.count(id)) return kYes;
        if (!yes) return g->second.invited.erase(id) + g->second.asking.erase(id) ? kYes : kNoSuch;
        return g->second.invited.count(id) ? join(g->second, id, me.name) : (int)kNoSuch;
    }
    case 'l':
        if (!f) return kNoFirm;
        if (role == kOwner) { if (f->members.size() > 1) return kHandFirst; close_firm(b, f->id, now, ev); return kYes; }
        f->members.erase(id);
        return kYes;
    case 'z': if (role != kOwner) return f ? kNotYours : kNoFirm; close_firm(b, f->id, now, ev); return kYes;
    case 'k': case 'r': case 'h': {
        if (role != kOwner) return f ? kNotYours : kNoFirm;
        const auto m = f->members.find(a.who);
        if (m == f->members.end() || a.who == id) return kNoSuch;
        if (a.what == 'k') f->members.erase(m);
        else if (a.what == 'r') m->second.role = a.a >= kForeman ? kForeman : kDriver;
        else { m->second.role = kOwner; f->members[id].role = kForeman; }
        return kYes;
    }
    default: return kNoSuch;
    }
}

// ---- text
namespace {
struct L {
    std::string s;
    explicit L(const char* w) : s(w) {}
    L& operator<<(const std::string& v) { s += '\t'; s += esc(v); return *this; }
    L& operator<<(double v) { s += '\t'; s += num(v); return *this; }
    L& operator<<(int v) { s += '\t'; s += std::to_string(v); return *this; }
    L& operator<<(long long v) { s += '\t'; s += std::to_string(v); return *this; }
};
void put(std::string& o, const L& l) { o += l.s; o += '\n'; }
L& operator<<(L& l, const Offer& o) { return l << o.n << (int)o.want << (int)o.grade << o.size << o.level << o.client << (int)o.starter << o.ore[0] << o.ore[1] << o.need[0] << o.need[1] << o.worth << o.rate << o.ticks << o.left; }
constexpr size_t kOfferFields = 15;
int whole(const std::string& s, int from = 0, int to = 2000000000) { return (int)std::clamp(strtoll(s.c_str(), nullptr, 10), (long long)from, (long long)to); }
bool read_offer(const std::vector<std::string>& f, size_t i, Offer& o) {
    if (f.size() < i + kOfferFields) return false;
    o.n = whole(f[i], 1); o.want = (Want)whole(f[i + 1], 0, kWants - 1); o.grade = (Grade)whole(f[i + 2], 0, kGrades - 1); o.size = whole(f[i + 3], 0, 3); o.level = whole(f[i + 4], 1, 10); o.client = whole(f[i + 5], 0, 99);
    o.starter = f[i + 6] == "1"; o.ore[0] = clip(f[i + 7], 40); o.ore[1] = clip(f[i + 8], 40); o.need[0] = std::min(real(f[i + 9]), 1e6); o.need[1] = std::min(real(f[i + 10]), 1e6); o.worth = std::min(real(f[i + 11]), 1e10);
    o.rate = whole(f[i + 12], 0, 100); o.ticks = whole(f[i + 13], 0, 600 * kMinute); o.left = whole(f[i + 14], 0, 600 * kMinute);
    const bool ore = o.want == Want::Ore || o.want == Want::Mix;
    if (!ore) o.ore[0].clear(); if (o.want != Want::Mix) o.ore[1].clear();
    return o.need[0] > 0 && (!ore || !o.ore[0].empty()) && (o.want != Want::Mix || (o.need[1] > 0 && !o.ore[1].empty())) && (o.want != Want::Loads || o.need[1] > 0);
}
}  // namespace
std::string write_book(const Book& b, bool all, const std::set<std::string>* here) {
    std::string o;
    put(o, L("jB") << b.uid << (int)b.mine << b.next << b.clock << b.refill << b.next_firm << b.pay.game << b.pay.run);
    for (const Offer& e : b.offers) { L l("jO"); l << e; put(o, l); }
    std::set<std::string> who;
    auto task = [&](const Task& t) {
        L l("jA");
        l << t.o << t.who << t.who_name << t.firm << t.firm_name << t.tick << t.left << t.out << t.spilled << t.round << (int)t.end << t.bonus << t.when;
        put(o, l);
        who.insert(t.who);
        if (all) {
            for (const Bit& p : t.parts) put(o, L("jP") << p.tick << p.id << p.t[0] << p.t[1] << p.worth << p.loads << p.round);
            for (auto& [id, n] : t.spills) put(o, L("jS") << id << n);
        } else if (t.end == End::Running) {              // for the others: a line each
            std::map<std::string, Bit> by;
            for (const Bit& p : t.parts) if (p.round == t.round) { Bit& q = by[p.id]; q.id = p.id; q.t[0] += p.t[0]; q.t[1] += p.t[1]; q.worth += p.worth; q.loads += p.loads; }
            int n = 0;
            for (auto& [id, p] : by) if (n++ < 24) { put(o, L("jP") << 0 << p.id << p.t[0] << p.t[1] << p.worth << p.loads << t.round); who.insert(id); }
        }
        for (size_t i = 0; i < t.shares.size() && i < (all ? 64 : 8); i++) { const Worker& w = t.shares[i]; put(o, L("jH") << w.id << w.name << w.t << w.worth << w.bonus); }
    };
    for (const Task& t : b.tasks) task(t);
    for (size_t i = !all && b.past.size() > kSentPast ? b.past.size() - kSentPast : 0; i < b.past.size(); i++) task(b.past[i]);
    for (auto& [n, f] : b.firms) {
        put(o, L("jC") << f.id << f.name << f.colour << f.emblem << f.rep << f.worth << f.bonus << f.tonnes << f.done << f.failed);
        for (auto& [id, m] : f.members) { put(o, L("jM") << m.role << id << m.name); who.insert(id); }
        for (auto& [id, m] : f.invited) put(o, L("jM") << -1 << id << m);
        for (auto& [id, m] : f.asking) put(o, L("jM") << -2 << id << m);
    }
    size_t n = 0;
    for (auto& [id, p] : b.people) if (all ? p.done || p.failed || p.rep > 0 || who.count(id) : !here || here->count(id) || (who.count(id) && n < 64)) { n++; put(o, L("jU") << id << p.name << p.rep << p.worth << p.bonus << p.tonnes << p.done << p.failed << p.rush << p.clean << p.together << (int)p.knows); }
    for (auto& [id, sum] : b.pay.sums) if (all || (here && here->count(id))) { L l("jL"); l << id << sum; if (const auto j = b.pay.joined.find(id); !all && j != b.pay.joined.end()) { l << j->second; if (const auto r = b.pay.from.find(id); r != b.pay.from.end()) l << r->second; } put(o, l); }
    if (!all) { if (here) for (auto& id : *here) if (const double c = cut_of(b, id); c > 0) put(o, L("jX") << 0 << id << c); return o; }
    for (const Cut& c : b.cuts) put(o, L("jX") << c.tick << c.id << c.money);
    for (const Lot& l : b.lots) put(o, L("jF") << l.tick << l.id << l.ore << l.t);
    for (const Drawn& d : b.drawn) put(o, L("jG") << d.tick << d.lot.tick << d.lot.id << d.lot.ore << d.lot.t);
    for (auto& [id, v] : b.decided) for (const Judged& j : v) put(o, L("jD") << id << j.n << j.job << (j.extra < 0 ? std::string("-") : num(j.extra)));
    return o;
}
bool read_book_line(const std::vector<std::string>& f, Book& b) {
    if (f.empty() || f[0].size() != 2 || f[0][0] != 'j') return false;
    const size_t n = f.size();
    static thread_local const Book* of; static thread_local int in = 0;        // whose the next lines are: 1 a running job, 2 an ended one, 3 a company
    if (of != &b) { of = &b; in = 0; }
    Task* t = in == 1 && !b.tasks.empty() ? &b.tasks.back() : in == 2 && !b.past.empty() ? &b.past.back() : nullptr;
    static thread_local int firm;
    switch (f[0][1]) {
    case 'B':
        if (n < 8) return true;
        in = 0; b.uid = f[1]; b.mine = f[2] == "1"; b.next = whole(f[3], 1); b.clock = whole(f[4]); b.refill = whole(f[5], 0, kEvery); b.next_firm = whole(f[6], 1); b.pay.game = clip(f[7], 40); if (n >= 9) b.pay.run = std::max(0ll, atoll(f[8].c_str()));
        return true;
    case 'O': { Offer o; if (read_offer(f, 1, o) && b.offers.size() < kOffers) b.offers.push_back(o); return true; }
    case 'A': {
        Task e;
        in = 0;
        if (n < 1 + kOfferFields + 12 || !read_offer(f, 1, e.o)) return true;
        const size_t i = 1 + kOfferFields;
        e.who = f[i]; e.who_name = clip(f[i + 1], 40); e.firm = whole(f[i + 2]); e.firm_name = clean_name(f[i + 3]); e.tick = whole(f[i + 4]); e.left = whole(f[i + 5], 0, 600 * kMinute); e.out = whole(f[i + 6]);
        e.spilled = whole(f[i + 7], 0, 10000); e.round = whole(f[i + 8], 0, 10); e.end = (End)whole(f[i + 9], 0, kEnds - 1); e.bonus = std::min(real(f[i + 10]), 1e11); e.when = std::max(0ll, atoll(f[i + 11].c_str()));
        auto& to = e.end == End::Running ? b.tasks : b.past;
        if (e.who.empty() || to.size() >= (e.end == End::Running ? kTasks : kPast)) return true;
        to.push_back(e); in = e.end == End::Running ? 1 : 2;
        return true;
    }
    case 'P': if (t && n >= 8 && t->parts.size() < kBits + 1 && !f[2].empty()) t->parts.push_back({whole(f[1]), f[2], {real(f[3]), real(f[4])}, real(f[5]), whole(f[6], 0, 10000), whole(f[7], 0, 10)}); return true;
    case 'S': if (t && n >= 3 && t->spills.size() < 64) t->spills[f[1]] = whole(f[2], 0, 1000000); return true;
    case 'H': if (t && n >= 6 && t->shares.size() < 64) t->shares.push_back({f[1], clip(f[2], 40), real(f[3]), real(f[4]), real(f[5])}); return true;
    case 'C': {
        in = 0;
        if (n < 11 || b.firms.size() >= kMostFirms) return true;
        Firm g;
        g.id = whole(f[1], 1); g.name = clean_name(f[2]); g.colour = whole(f[3], 0, kColours - 1); g.emblem = whole(f[4], 0, kEmblems - 1); g.rep = real(f[5]); g.worth = real(f[6]); g.bonus = real(f[7]); g.tonnes = real(f[8]); g.done = whole(f[9], 0, 1000000); g.failed = whole(f[10], 0, 1000000);
        if (g.name.empty()) g.name = "Company " + std::to_string(g.id);
        b.firms[g.id] = g; firm = g.id; in = 3;
        return true;
    }
    case 'M': {
        const auto g = in == 3 ? b.firms.find(firm) : b.firms.end();
        if (g == b.firms.end() || n < 4 || f[2].empty()) return true;
        const int role = whole(f[1], -2, 3);
        if (role >= kDriver) { if (g->second.members.size() < kMostMembers) g->second.members[f[2]] = {clip(f[3], 40), role}; }
        else if (auto& to = role == -1 ? g->second.invited : g->second.asking; role < 0 && to.size() < kMostMembers) to[f[2]] = clip(f[3], 40);
        return true;
    }
    case 'U':
        if (n >= 13 && !f[1].empty() && b.people.size() < kPeople) b.people[f[1]] = {clip(f[2], 40), real(f[3]), real(f[4]), real(f[5]), real(f[6]), whole(f[7], 0, 1000000), whole(f[8], 0, 1000000), whole(f[9], 0, 1000000), whole(f[10], 0, 1000000), whole(f[11], 0, 1000000), f[12] == "1"};
        return true;
    case 'L': if (n >= 3 && !f[1].empty() && b.pay.sums.size() < kPeople) { b.pay.sums[f[1]] = real(f[2]); if (n >= 4) b.pay.joined[f[1]] = real(f[3]); if (n >= 5) b.pay.from[f[1]] = real(f[4]); } return true;
    case 'X': if (n >= 4 && b.cuts.size() < kCuts) b.cuts.push_back({whole(f[1]), f[2], real(f[3])}); return true;
    case 'F': if (n >= 5 && b.lots.size() < kLots) b.lots.push_back({whole(f[1]), f[2], f[3], real(f[4])}); return true;
    case 'G': if (n >= 6 && b.drawn.size() < kDrawn) b.drawn.push_back({whole(f[1]), {whole(f[2]), f[3], f[4], real(f[5])}}); return true;
    case 'D': if (n >= 5 && (b.decided.size() < kPeople || b.decided.count(f[1]))) if (auto& v = b.decided[f[1]]; v.size() < kNumbers) v.push_back({atoll(f[2].c_str()), real(f[3]), f[4] == "-" ? -1 : real(f[4])}); return true;
    default: return true;
    }
}
std::vector<std::vector<std::string>> split_lines(const std::string& text, const std::string& starts) {
    std::vector<std::vector<std::string>> v;
    for (size_t at = 0; at < text.size();) {
        const size_t end = text.find('\n', at);
        if (end == std::string::npos) break;             // cut short: not a line
        if (end - at < 20000 && text.compare(at, starts.size(), starts) == 0) {
            std::vector<std::string> f;
            for (size_t i = at; i <= end && f.size() < 32;) { const size_t t = std::min(text.find('\t', i), end); f.push_back(unesc(text.substr(i, t - i), kText)); i = t + 1; }
            v.push_back(std::move(f));
        }
        at = end + 1;
    }
    return v;
}
}  // namespace mm
