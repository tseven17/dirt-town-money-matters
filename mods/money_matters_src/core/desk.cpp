#include "desk.h"
#include "lines.h"
#include <algorithm>
#include <cmath>

namespace mm {
namespace {
constexpr int kUnclaimed = 15 * kSecond, kLate = 120 * kSecond, kGrace = 20 * kSecond, kNotSeen = 30 * kSecond;       // on the host, in ticks
constexpr long long kPatience = 45, kQuiet = 20, kAskFor = 20;         // as a guest, in seconds: without word on a sale it is paid in full; a host that quiet is not relied on
constexpr size_t kOwn = 40, kPeers = 200, kKept = 300, kIdle = 20, kAsks = 4;       // kIdle: saves where no job was ever done or taken
struct L {
    std::string s;
    explicit L(const char* w) : s(w) {}
    L& operator<<(const std::string& v) { s += '\t'; s += esc(v); return *this; }
    L& operator<<(double v) { s += '\t'; s += num(v); return *this; }
    L& operator<<(int v) { s += '\t'; s += std::to_string(v); return *this; }
    L& operator<<(long long v) { s += '\t'; s += std::to_string(v); return *this; }
};
void put(std::string& o, const L& l) { o += l.s; o += '\n'; }
bool alike(double a, double b, double least) { return std::fabs(a - b) <= least + std::fabs(b) * 0.01; }
int whole(const std::string& s, int from = 0, int to = 2000000000) { return (int)std::clamp(strtoll(s.c_str(), nullptr, 10), (long long)from, (long long)to); }
void put_ores(L& l, const Ores& o) { int n = 0; for (auto& [m, a] : o) if (n++ < 11) l << m << a.tonnes; }
Ores get_ores(const std::vector<std::string>& f, size_t i) { Ores o; for (; i + 1 < f.size(); i += 2) if (!f[i].empty()) o[clip(f[i], 60)].tonnes += mm::real(f[i + 1]); return o; }
}  // namespace

void Desk::begin_host(const std::string& uid, const std::string& new_game, int loaded_tick, long long now) {
    end();
    guest = false;
    const auto had = kept.find(uid);
    book = had == kept.end() ? Book{} : had->second;
    book.uid = uid; book.mine = true;
    if (book.pay.game.empty()) book.pay.game = new_game;
    if (loaded_tick >= 0) reopen(book, me, loaded_tick, owed(book));
    book.pay.begin(now);
    for (auto& [id, p] : book.people) p.knows = false;   // only their word in this session counts
    if (loaded_tick >= 0) loaded(book, loaded_tick);
    tick = std::max(0, loaded_tick);
    change();
}
void Desk::begin_guest() { end(); guest = true; }
void Desk::end() {
    for (Own& o : own_) go_ahead(o);
    if (!guest && !book.uid.empty()) {
        kept[book.uid] = book; dirty = true;
        std::set<const Book*> stay;
        for (const Book* b : worth_keeping()) stay.insert(b);
        std::erase_if(kept, [&](auto& k) { return !stay.count(&k.second); });
    }
    book = {}; peers_.clear(); lost_.clear(); asked_.clear(); asks_.clear(); answered_.clear(); seen_.clear(); running_.clear(); news.clear();
    heard_ = on = false; first_ = true; heard_at_ = 0; tick = 0; guest = false; least_ = 100; least_at_ = 0;
}
std::vector<const Book*> Desk::worth_keeping() const {
    auto used = [](const Book& b) { return !b.tasks.empty() || !b.past.empty() || !b.firms.empty() || !b.pay.sums.empty() || std::any_of(b.people.begin(), b.people.end(), [](auto& p) { return p.second.done || p.second.failed || p.second.rep > 0; }); };
    std::vector<const Book*> v;
    for (auto& [uid, b] : kept) if (!b.uid.empty()) v.push_back(&b);
    std::stable_sort(v.begin(), v.end(), [](const Book* a, const Book* b) { return a->pay.run > b->pay.run; });
    size_t all = 0, idle = 0;
    std::erase_if(v, [&](const Book* b) { return (!used(*b) && ++idle > kIdle) || ++all > kKept; });
    return v;
}
void Desk::known_as(const std::string& id) {
    if (id == me) return;
    rename(me, id);
    for (auto& [key, sum] : std::map(taken.sums)) if (key.ends_with(" " + me) && !taken.sums.count(key.substr(0, key.size() - me.size()) + id)) {
        const std::string to = key.substr(0, key.size() - me.size()) + id;
        taken.sums[to] = sum; taken.sums.erase(key);
        if (auto u = taken.unsaved.extract(key)) { u.key() = to; taken.unsaved.insert(std::move(u)); }
        if (auto r = taken.runs.extract(key)) { r.key() = to; taken.runs.insert(std::move(r)); }
    }
    me = id;
}
void Desk::go_ahead(Own& o) {
    if (!(o.held > 0)) return;
    o.ahead += o.held; ahead_ += o.held; o.held = 0;
    dirty = true;
}

// ---- sales
double Desk::keep(long long now) const {
    if (!on || !real || (guest && (!heard_ || now - heard_at_ > kQuiet || std::count_if(own_.begin(), own_.end(), [](const Own& o) { return o.held > 0; }) >= (int)kOwn))) return 1;
    return std::clamp(rule.outside, 0, 100) / 100.0;
}
double Desk::own_sale(const Delivery& d, double paid, bool cut, long long now) {
    const double held = cut ? std::max(0.0, d.money - paid) : 0;
    if (!real || (heard() && !on) || !sound(d.money)) return held;
    if (guest) {
        if (own_.size() >= kOwn) { go_ahead(own_[0]); own_.erase(own_.begin()); }
        own_.push_back({number(now), now, book.pay.game, d, held, 0});
        change();
        return 0;
    }
    std::vector<Event> ev;
    std::vector<Hit> hits;
    const double due = settle(book, rule, d, now, ev, &hits);
    double job = 0;
    for (const Hit& h : hits) job += h.worth;
    const double extra = cut ? std::max(0.0, due - paid) : 0;
    if (cut) note_cut(book, d.id, d.money - paid - extra, d.tick);
    if (cut || job > 0) tell_sale(d.money, job, cut ? paid + extra : d.money);
    look();
    change();
    return extra;
}
double Desk::part_of_truck(const Delivery& d, long long now) {
    if (!on || !real || guest) return d.money;
    std::vector<Event> ev;
    std::vector<Hit> hits;
    double due = settle(book, rule, d, now, ev, &hits), job = 0;
    for (const Hit& h : hits) job += h.worth;
    if (const auto p = book.people.find(d.id); d.id != me && (p == book.people.end() || !p->second.knows)) due = d.money;       // their mod could not tell them why it is less
    note_cut(book, d.id, d.money - due, d.tick);
    if (d.id == me) tell_sale(d.money, job, due);
    look();
    change();
    return due;
}
double Desk::nobodys(double money, const std::string& id) const {
    if (!on || !real) return money;
    if (const auto p = book.people.find(id); id != me && (p == book.people.end() || !p->second.knows)) return money;
    return money * std::clamp(rule.outside, 0, 100) / 100;
}
void Desk::peer_sale(const Delivery& d, const Ores* prices) {
    if (!on || !real || guest || !sound(d.money) || !(d.tonnes > 0) || d.id.empty()) return;
    peers_.push_back({d, prices ? std::make_shared<const Ores>(*prices) : nullptr});
    if (peers_.size() > kPeers) peers_.erase(peers_.begin());
}
void Desk::fed(const std::string& id, const Ores& o, int t) { if (!guest && real) { add_lot(book, id, o, t); dirty = true; } }

// ---- time and talk
void Desk::pass(int t, long long now, const std::map<std::string, std::string>& here, const Store& store, const Board* board) {
    if (guest) {
        const int dt = std::clamp(t - tick, 0, 600);
        tick = t;
        for (Offer& o : book.offers) o.left = std::max(0, o.left - dt);
        for (Task& j : book.tasks) if (j.o.ticks && !j.out) j.left = std::max(0, j.left - dt);
        for (Own& o : own_) if (o.held > 0 && now - o.at > kPatience) go_ahead(o);
        for (size_t i = asks_.size(); i-- > 0;) if (now - asks_[i].id / 1000 > kAskFor) { asks_.erase(asks_.begin() + i); news.push_back({'t', "The host's game did not answer. Try again"}); }
        return;
    }
    tick = t;
    if (rule.outside <= least_ || t - least_at_ > 60 * kSecond || t < least_at_) { least_ = rule.outside; least_at_ = t; }
    if (!real || book.uid.empty()) return;
    std::erase_if(book.pay.joined, [&](auto& j) { return !here.count(j.first); });
    for (auto& [id, called] : here) {
        if (!book.pay.joined.count(id)) {                // has just come: perhaps with another version than last time, or without the mod
            book.pay.meet(id);
            if (const auto p = book.people.find(id); p != book.people.end()) p->second.knows = false;
        }
        if (book.people.size() < 256 || book.people.count(id)) if (Person& p = book.people[id]; p.name != clip(called, 40)) { p.name = clip(called, 40); change(); }
        if (Firm* f = firm_of(book, id)) f->members[id].name = clip(called, 40);
    }
    if (book.people.count(me)) book.people[me].knows = true;
    if (!on) { book.clock = t; return; }
    std::vector<Event> ev;
    for (size_t i = 0; i < peers_.size();) {             // no word came of its ores: it counts as what it was seen to be, and their own game has paid it
        const auto p = book.people.find(peers_[i].s.id);
        if (t - peers_[i].s.tick < (p != book.people.end() && p->second.knows ? kLate : kUnclaimed) && t >= peers_[i].s.tick) { i++; continue; }
        settle(book, rule, peers_[i].s, now, ev);
        peers_.erase(peers_.begin() + i);
        change();
    }
    const auto more = pass_time(book, rule, board ? market_of(store, *board) : Market{}, t, here.size() > 1 ? kGrace : 0, now, [&](const Task& j) {
        return std::any_of(peers_.begin(), peers_.end(), [&](const Peer& p) { return p.s.tick >= j.tick && p.s.tick <= j.out && works(book, j, p.s.id); });       // it can still be what was missing
    });
    ev.insert(ev.end(), more.begin(), more.end());
    if (board) watch_spills(book, *board, now, ev);
    if (!ev.empty()) change();
    look();
}
std::string Desk::say(const std::set<std::string>& here) const {
    std::string o;
    if (guest) {
        if (real) put(o, L("jk") << 1);                  // in a test drive nothing is held back or judged
        for (const Own& e : own_) if (!e.game.empty() && e.game == book.pay.game) { L l("jq"); l << e.n << e.s.money << e.s.tonnes << e.held + e.ahead; put_ores(l, e.s.ores); put(o, l); }
        for (const Ask& a : asks_) put(o, L("ja") << a.id << std::string(1, a.what) << a.n << a.a << a.b << a.text << a.who);
        return o;
    }
    put(o, L("jr") << (int)(on && real) << rule.outside << rule.places << (int)rule.deadlines);
    o += write_book(book, false, &here);
    for (auto& [id, v] : asked_) if (here.count(id)) if (const auto d = book.decided.find(id); d != book.decided.end())
        for (const Judged& j : d->second) if (std::find(v.begin(), v.end(), j.n) != v.end()) put(o, L("jy") << id << j.n << j.job << (j.extra < 0 ? std::string("-") : num(j.extra)));
    for (auto& [id, a] : answered_) if (here.count(id)) put(o, L("jv") << id << a.first << a.second);
    return o;
}
void Desk::hear_guest(const std::string& text, const std::string& from, const std::string& called, long long now, const Ores& prices) {
    if (guest || !real || from.empty() || book.uid.empty()) return;
    const auto lines = split_lines(text, "j");
    if (lines.empty()) return;                           // a mod from before jobs, or a cheer
    bool knows = false;
    std::vector<long long> asks_about;
    for (auto& f : lines) {
        if (f[0] == "jk") knows = true;
        if (f[0] == "jq" && f.size() >= 5 && asks_about.size() < kOwn) {
            const long long n = atoll(f[1].c_str());
            const double money = mm::real(f[2]), tonnes = mm::real(f[3]);
            if (n <= 0 || money <= 0 || tonnes <= 0) continue;
            asks_about.push_back(n);
            auto& done = book.decided[from];
            if (std::any_of(done.begin(), done.end(), [&](const Judged& j) { return j.n == n; })) continue;
            Judged j{n};
            const auto p = std::find_if(peers_.begin(), peers_.end(), [&](const Peer& e) { return e.s.id == from && alike(money, e.s.money, 1) && alike(tonnes, e.s.tonnes, 0.05); });
            if (p == peers_.end()) {
                const int since = lost_.try_emplace({from, n}, tick).first->second;
                if (tick - since < kNotSeen && tick >= since) continue;
                j.extra = -1;                            // never seen here: they are paid in full, and it counts for nothing
                if (lost_.size() > 500) lost_.clear();
            } else {
                Delivery d = p->s;                       // the amounts are the ones this game saw
                const Ores said = get_ores(f, 5);
                if (p->prices) d.ores = checked(said, d.money, d.tonnes, p->prices.get());
                if (d.ores.empty()) d.ores = checked(said, d.money, d.tonnes, &prices);      // they changed just then
                peers_.erase(p);
                std::vector<Event> ev;
                std::vector<Hit> hits;
                const double due = on ? settle(book, rule, d, now, ev, &hits) : d.money;
                for (const Hit& h : hits) j.job += h.worth;
                const double held = std::min(mm::real(f[4]), d.money * (1 - std::clamp(std::min(least_, rule.outside), 0, 100) / 100.0) + 0.01);
                j.extra = std::clamp(due - (d.money - held), 0.0, held);
                if (j.extra > 0) book.pay.sums[from] += j.extra;
                note_cut(book, from, held - j.extra, d.tick);
            }
            lost_.erase({from, n});
            done.push_back(j);
            if (done.size() > 60) done.erase(done.begin());
            change();
        }
    }
    if (asked_[from] != asks_about) { asked_[from] = asks_about; }
    if (knows) if (book.people.size() < 256 || book.people.count(from)) if (Person& p = book.people[from]; !p.knows) { p.knows = true; if (p.name.empty()) p.name = clip(called, 40); change(); }
    int asked = 0;
    for (auto& f : lines) {
        if (f[0] != "ja" || f.size() < 8 || f[2].size() != 1 || ++asked > (int)kAsks) continue;
        Ask a{atoll(f[1].c_str()), f[2][0], whole(f[3]), whole(f[4]), whole(f[5]), f[6], f[7]};
        auto& last = answered_[from];
        if (a.id <= last.first) continue;                // told already; the answer goes with every message
        std::vector<Event> ev;
        last = {a.id, on ? decide(book, rule, a, from, called, tick, now, ev) : (int)kOff};
        change();
    }
    look();
}
void Desk::hear_host(const std::string& text, long long now) {
    if (!guest) return;
    const auto lines = split_lines(text, "j");
    const bool first = !heard_;
    Book b;
    JobRule r;
    bool runs = false, has_rule = false, has_book = false;
    for (auto& f : lines) {
        if (f[0] == "jr" && f.size() >= 5) { has_rule = true; runs = f[1] == "1"; r = {runs, whole(f[2], 0, 100), whole(f[3], 1, 20), f[4] == "1"}; }
        else if (f[0] == "jB") { if (has_book) return; has_book = true; read_book_line(f, b); }
        else if (has_book) read_book_line(f, b);
    }
    heard_ = true; heard_at_ = now;
    if (!has_rule || !has_book || b.uid.empty() || b.pay.game.empty() || b.pay.game == "ahead") {     // a mod from before jobs, or a damaged message
        if (!has_rule) { on = false; for (Own& o : own_) go_ahead(o); }
        return;
    }
    b.mine = false;
    if (!book.uid.empty() && book.uid != b.uid) { first_ = true; seen_.clear(); running_.clear(); }
    if (b.pay.game != book.pay.game) for (Own& o : own_) if (o.game == book.pay.game) go_ahead(o);         // the host loaded another save
    book = std::move(b); rule = r; on = runs;
    for (Own& o : own_) if (o.game.empty()) o.game = book.pay.game;          // sold while joining
    if (first) version++;
    for (auto& f : lines) {
        if (f.size() >= 5 && f[0] == "jy" && f[1] == me) {
            const long long n = atoll(f[2].c_str());
            const auto o = std::find_if(own_.begin(), own_.end(), [&](const Own& e) { return e.n == n && e.game == book.pay.game; });
            if (o == own_.end()) continue;
            const double job = mm::real(f[3]), extra = f[4] == "-" ? -1 : mm::real(f[4]);
            if (extra < 0) go_ahead(*o);
            else if (o->ahead > 0 && extra > 0 && !taken.credit(book.pay, me, std::min(extra, o->ahead))) continue;       // asked again with the next message
            if (o->ahead <= 0 && (o->held > 0 || job > 0)) tell_sale(o->s.money, job, o->s.money - o->held + std::max(0.0, extra));
            own_.erase(o);
            dirty = true;
        } else if (f.size() >= 4 && f[0] == "jv" && f[1] == me) {
            const long long n = atoll(f[2].c_str());
            for (size_t i = 0; i < asks_.size(); i++) if (asks_[i].id == n) { const Ask a = asks_[i]; asks_.erase(asks_.begin() + i); answer(a, whole(f[3])); break; }
        }
    }
    if (const auto p = book.people.find(me); p != book.people.end() && (p->second.done || p->second.failed)) {     // for the badges
        Book& k = kept[book.uid];
        if (!k.mine || k.next == 1) if (k.uid.empty() || k.people[me].done != p->second.done || k.people[me].failed != p->second.failed) {
            k = {}; k.uid = book.uid; k.mine = false; k.pay.run = now; k.people[me] = p->second;
            if (const Firm* g = firm_of(book, me)) { Firm c = *g; c.invited.clear(); c.asking.clear(); c.members = {{me, g->members.at(me)}}; k.firms[c.id] = c; }
            dirty = true;
        }
    }
    look();
}
void Desk::ask(Ask a, long long now) {
    if (!heard()) { news.push_back({'t', "The host has not answered yet"}); return; }
    if (!on) { answer(a, kOff); return; }
    a.id = number(now);
    if (guest) { if (asks_.size() < kAsks) { asks_.push_back(a); version++; } return; }
    std::vector<Event> ev;
    const int r = decide(book, rule, a, me, name, tick, now, ev);
    if (a.what == 't' && r == kYes) for (const Task& t : book.tasks) if (t.o.n == a.n) running_[t.o.n] = t.round;
    look();
    change();
    answer(a, r);
}
void Desk::answer(const Ask& a, int r) {
    if (r != kYes) { news.push_back({'t', answer_text(r)}); return; }
    const char* t = a.what == 't' ? "Job taken. Good luck" : a.what == 'c' ? "Your company is open for business" : a.what == 'i' ? "Invitation sent" : a.what == 'j' ? "Asked to join" : a.what == 'l' ? "You left the company" : a.what == 'z' ? "Company closed" : nullptr;
    if (t) news.push_back({'t', t});
}
double Desk::owed(const Book& b) const {
    const auto sum = b.pay.sums.find(me);
    const auto had = taken.sums.find(b.pay.game + " " + me);
    return sum == b.pay.sums.end() ? 0 : sum->second - (had == taken.sums.end() ? 0 : had->second);
}
bool Desk::account(bool saved) {
    bool any = saved ? taken.saved() : taken.lost();
    auto tidy = [&](Book& b) { if (b.mine && owed(b) <= 0.005) for (Task& t : b.past) if (!t.parts.empty()) { t.parts.clear(); any = true; } };
    if (saved) { tidy(book); for (auto& [uid, b] : kept) tidy(b); }
    if (any) dirty = true;
    return any;
}
double Desk::due(bool until_saved) {
    if (me.empty() || !real) return 0;                   // a test drive's account is not kept
    PayList a;
    a.game = "ahead"; a.sums[me] = ahead_; a.joined[me] = ahead_had_;
    double sum = taken.due(a, me, until_saved);
    if (!book.pay.game.empty() && heard()) {
        if (!guest) { book.pay.joined.try_emplace(me, 0.0); book.pay.from.try_emplace(me, 0.0); }       // a new save's first bonus
        sum += taken.due(book.pay, me, until_saved);
    }
    if (sum > 0) dirty = true;
    return sum;
}
void Desk::rename(const std::string& from, const std::string& to) {
    if (guest || from == to || from.empty() || to.empty()) return;
    const bool any = book.people.count(from) || std::any_of(book.lots.begin(), book.lots.end(), [&](const Lot& l) { return l.id == from; }) || std::any_of(peers_.begin(), peers_.end(), [&](const Peer& p) { return p.s.id == from; });
    if (!any) return;
    rename_id(book, from, to);
    for (Peer& p : peers_) if (p.s.id == from) p.s.id = to;
    change();
}
std::set<std::string> Desk::knowing() const { std::set<std::string> v; for (auto& [id, p] : book.people) if (p.knows) v.insert(id); return v; }

// ---- what this player should know
bool Desk::mine(const Task& t) const {
    if (t.end != End::Running && std::any_of(t.shares.begin(), t.shares.end(), [&](const Worker& w) { return w.id == me; })) return true;
    if (!t.firm) return t.who == me;
    const auto f = book.firms.find(t.firm);
    return f != book.firms.end() && f->second.members.count(me);
}
void Desk::look() {
    for (const Task& t : book.tasks) {
        if (!mine(t)) continue;
        const auto had = running_.find(t.o.n);
        if (!first_ && had == running_.end() && t.who != me) news.push_back({'t', t.who_name + " took a job for the company: " + offer_title(t.o)});
        if (!first_ && had != running_.end() && t.round > had->second) news.push_back({'t', "A spill: the clean run starts again. " + std::string(t.round == 1 ? "One more is forgiven" : "The next one ends it")});
        running_[t.o.n] = t.round;
    }
    for (const Task& t : book.past) {
        if (seen_.count(t.o.n)) continue;
        seen_.insert(t.o.n); running_.erase(t.o.n);
        if (first_ || !mine(t)) continue;
        double got = 0;
        for (const Worker& w : t.shares) if (w.id == me) got = w.bonus;
        if (t.end == End::Done) news.push_back({'d', "Job done: " + offer_title(t.o) + (got > 0 ? ". Your bonus: " + money_text(got) : ""), t.o.n, got});
        else news.push_back({'f', std::string(t.end == End::Late ? "Out of time: " : t.end == End::Spilled ? "Too many spills: " : "Job dropped: ") + offer_title(t.o), t.o.n});
    }
    first_ = false;
}
void Desk::tell_sale(double money, double job, double paid) {
    const double rest = money - job;
    std::string s;
    if (job > 0 && rest < std::max(1.0, money * 0.005)) s = "Paid " + money_text(paid) + ", all of it for your job";
    else if (paid > money - 0.5) { if (job > 0) s = money_text(job) + " of it was for your job"; }
    else {
        const std::string percent = std::to_string(std::clamp(rule.outside, 0, 100)) + "%";
        if (job > 0) s = "Paid " + money_text(paid) + ": " + money_text(job) + " for your job, " + percent + " for the rest";
        else s = "Paid " + money_text(paid) + " of " + money_text(money) + ": outside a job ore brings " + percent;
        if (!explained_) { explained_ = true; s += guest ? ". The Work tab has jobs; the host sets the percent" : ". The Work tab has jobs; the percent is a setting of this mod"; }
    }
    if (!s.empty()) news.push_back({'t', s});
}

// ---- the file
std::string Desk::write() const {
    std::string o = "MoneyMattersJobs 1\n";
    put(o, L("jK") << ahead_ << last_id_);
    for (auto& [g, v] : taken.sums) put(o, taken_line(L("jT"), taken, g));
    for (const Own& e : own_) { L l("jW"); l << e.n << e.at << e.game << e.s.money << e.s.tonnes << e.held << e.ahead; put_ores(l, e.s.ores); put(o, l); }
    if (!guest && !book.uid.empty()) o += write_book(book, true);
    for (const Book* b : worth_keeping()) if (b->uid != book.uid || guest) o += write_book(*b, true);
    return o;
}
bool Desk::read(const std::string& text) {
    if (text.compare(0, 19, "MoneyMattersJobs 1\n") != 0) return false;
    kept.clear(); own_.clear(); taken = {}; ahead_ = ahead_had_ = 0;
    Book* b = nullptr;
    for (auto& f : split_lines(text, "j")) {
        if (f[0] == "jK" && f.size() >= 3) { ahead_ = mm::real(f[1]); last_id_ = std::max(0ll, atoll(f[2].c_str())); }
        else if (f[0] == "jT") read_taken(f, taken);
        else if (f[0] == "jW" && f.size() >= 8 && own_.size() < kOwn) {
            Own o;
            o.n = atoll(f[1].c_str()); o.at = atoll(f[2].c_str()); o.game = f[3]; o.s.money = mm::real(f[4]); o.s.tonnes = mm::real(f[5]); o.held = mm::real(f[6]); o.ahead = mm::real(f[7]); o.s.ores = get_ores(f, 8);
            own_.push_back(o);
        } else if (f[0] == "jB") b = f.size() >= 2 && !f[1].empty() && kept.size() < 2 * kKept ? &(kept[f[1]] = {}) : nullptr, b ? (void)read_book_line(f, *b) : (void)0;
        else if (b) read_book_line(f, *b);
    }
    ahead_had_ = ahead_;
    for (Own& o : own_) go_ahead(o);                     // the game was not ended the usual way
    return true;
}
Person Desk::total(int* level, int* firm_level) const {
    Person s;
    double best = 0, firm = 0;
    int l = 0;
    auto add = [&](const Book& b) {
        if (const auto p = b.people.find(me); p != b.people.end()) { const Person& q = p->second; s.rep += q.rep; s.worth += q.worth; s.bonus += q.bonus; s.tonnes += q.tonnes; s.done += q.done; s.failed += q.failed; s.rush += q.rush; s.clean += q.clean; s.together += q.together; best = std::max(best, q.rep); }
        if (const Firm* f = firm_of(b, me)) { firm = std::max(firm, f->rep); l = 1; }
    };
    for (auto& [uid, b] : kept) if (uid != book.uid) add(b);
    if (!book.uid.empty()) add(book);
    if (level) *level = level_of(best);
    if (firm_level) *firm_level = l ? level_of(firm) : 0;
    return s;
}
}  // namespace mm
