#include "scores.h"
#include "lines.h"
#include "plain.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

namespace mm {
namespace {
constexpr size_t kOres = 32, kActs = 8, kOwn = 32, kSales = 1000, kRows = 256, kMachines = 400, kSentMachines = 40, kAwards = 100, kBoards = 5000, kProfiles = 1000;
constexpr double kMissed = 1.25;                         // the belts empty the hopper while it is being filled

bool nothing(const Board& b) { return b.rows.empty() && b.loose_money <= 0 && (b.save.empty() || b.pay.sums.empty()) && !(b.work.any() && (b.kind == Kind::Host || !b.save.empty())); }        // nothing was ever sold, paid for a rescue, or worked on in a game that can go on
Row& row(Board& b, const std::string& id, const std::string& name) {
    for (Row& r : b.rows) if (r.id == id) { if (!name.empty()) r.name = name; return r; }
    b.rows.push_back({id, name.empty() ? "Player" : name});
    return b.rows.back();
}
void add(Ores& to, const Ores& o, double part = 1) {
    for (auto& [m, a] : o) {
        if (to.size() >= kOres && !to.count(m)) continue;
        Amount& t = to[m];
        t.value = std::max(0.0, t.value + a.value * part); t.tonnes = std::max(0.0, t.tonnes + a.tonnes * part);
    }
    std::erase_if(to, [](auto& e) { return e.second.tonnes < 0.005; });
}
Sale note(Board& b, int tick, const std::string& id, double money, double tonnes, const Ores& ores) {
    if (id.empty()) add(b.loose_ores, ores);
    for (Row& r : b.rows) if (!id.empty() && r.id == id) { add(r.ores, ores); r.loads++; r.best = std::max(r.best, money); }
    b.sales.push_back({tick, id, money, tonnes, ores});
    const Sale made = b.sales.back();
    if (b.sales.size() > kSales) b.sales.erase(b.sales.begin());
    return made;
}
// a board from before loads were counted: from the sales it still has
void count_loads(Board& b) {
    for (Row& r : b.rows) {
        if (r.loads) continue;
        for (const Sale& s : b.sales) if (s.id == r.id) { r.loads++; r.best = std::max(r.best, s.money); }
    }
}
void best_first(std::vector<Row>& v) {
    largest_first(v, [](const Row& r) { return r.money; });
}

// ---- text: a letter, then tab-separated fields (lines.h)
void put(std::string& o, const Line& l) { o += l.s; o += '\n'; }
void put(std::string& o, const Ores& v) { for (auto& [m, a] : v) put(o, Line('O') << m << a.value << a.tonnes); }
void put(std::string& o, char k, const Mud& w) { if (w.s > 0 || w.times || w.rescues) put(o, Line(k) << w.s << w.stuck << (long long)w.times << (long long)w.rescues << w.earned); }        // since 2.4: older versions skip it. The last two since 2.8: they do not look at them
void put(std::string& o, const Work& w) {
    for (int j = 0; j < kJobs; j++) if (w.all[j].s > 0) put(o, Line('Y') << (long long)j << w.all[j].s << w.all[j].t << w.all[j].m);
    put(o, 'm', w.mud);
}
void put(std::string& o, const Board& b, bool all) {
    put(o, Line('B') << b.uid << (all ? b.save : std::string()) << b.map << b.host << (long long)b.kind << b.created << b.last
                     << b.loose_money << b.loose_tonnes << (all ? b.host_id : std::string()) << std::string() << (long long)b.fed);
    put(o, b.loose_ores);
    for (auto& r : ranked(b)) { put(o, Line('R') << r.id << r.name << r.money << r.tonnes << (long long)r.loads << r.best << (long long)r.tips << (long long)r.dumps << r.lost << r.lost_worth << (long long)r.ways); put(o, r.ores); }
    if (!all) return;
    put(o, b.work);
    for (auto& [id, f] : b.hopper) { put(o, Line('H') << id << f.value << f.tonnes); put(o, f.ores); }
    if (!b.pay.game.empty()) { put(o, Line('E') << b.pay.game << b.pay.run); for (auto& [id, sum] : b.pay.sums) put(o, Line('e') << id << sum); }
    for (auto& s : b.sales) { put(o, Line('S') << (long long)s.tick << s.id << s.money << s.tonnes); put(o, s.ores); }
}
void put(std::string& o, const Profile& p, bool all) {
    put(o, Line('F') << p.id << p.name << p.money << p.tonnes << p.hours << p.moved << (all ? p.seen : 0ll) << (all ? p.account : 0.0) << p.best_sale << p.best_game << (long long)p.games << (all ? (long long)p.maps : 0ll)
                     << (long long)p.loads << 0ll << (long long)p.ping << (long long)p.wins << (long long)p.cheers << p.driving);
    put(o, p.ores);
    size_t n = 0;                                        // versions before 1.3 read the first four and skip the lines they do not know
    for (auto& m : p.machines) if (all || n++ < kSentMachines) put(o, Line('M') << m.name << m.hours << m.tonnes << (long long)m.recoveries << m.shown << (long long)m.type);
    for (auto& [id, a] : p.awards) if (a.step) put(o, Line('A') << id << (long long)a.step << a.when[0] << a.when[1] << a.when[2]);
    if (p.ups_known) { Line k('K'); for (int l : p.ups) k << (long long)l; put(o, k); }
    for (auto& [t, h] : p.types) put(o, Line('D') << (long long)t << h);
    put(o, p.work);
    for (int j = 0; j < kJobs; j++) {
        std::vector<std::pair<std::string, Done>> v(p.work.by[j].begin(), p.work.by[j].end());
        largest_first(v, [](auto& e) { return e.second.s; });
        if (!all && v.size() > 3) v.resize(3);
        for (auto& [m, d] : v) put(o, Line('y') << (long long)j << m << d.s << d.t << d.m);
    }
    if (!all) { if (std::any_of(p.here, p.here + kJobs, [](double s) { return s > 0; })) { Line z('Z'); for (double s : p.here) z << s; put(o, z); } put(o, 'z', p.here_mud); return; }
    if (const Deeds& d = p.deeds; d.told) put(o, Line('b') << (long long)d.told << (long long)d.run << (long long)d.run_best << (long long)d.cheering << (long long)d.races << (long long)d.crew << (long long)d.shared << (long long)d.owned << d.upright_best << d.upright_from << (long long)d.recoveries);
}
constexpr const char* kHead = "MoneyMatters 1\n";

bool read_any(const std::string& text, Store& out) {
    if (text.rfind(kHead, 0) != 0) return false;
    Board* b = nullptr;
    Profile* p = nullptr;
    Ores* into = nullptr;                                // whose ores the next lines are
    std::vector<std::pair<std::string, size_t>> slots;   // before 1.5 a new game kept the slot it would save to until its save was seen
    auto whole = [](const std::string& s) { return std::clamp(atoi(s.c_str()), 0, 1000000000); };
    auto mud = [&](const std::vector<std::string>& f) { Mud m{real(f[1]), real(f[2]), whole(f[3])}; if (f.size() >= 6) { m.rescues = whole(f[4]); m.earned = real(f[5]); } return m; };
    for (size_t at = text.find('\n') + 1; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) return false;      // cut short
        if (end == at) { at++; continue; }
        std::vector<std::string> f;
        for (size_t i = at; i <= end && f.size() < 32;) {
            size_t t = std::min(text.find('\t', i), end);
            const bool path = !f.empty() && f[0] == "B" && (f.size() == 2 || f.size() == 11);
            f.push_back(unesc(text.substr(i, t - i), path ? kPath : kText));
            i = t + 1;
        }
        at = end + 1;
        const char k = f[0].size() == 1 ? f[0][0] : 0;
        if (k == 'O' && f.size() >= 4) {
            if (into && !f[1].empty() && into->size() < kOres) (*into)[f[1]] = {real(f[2]), real(f[3])};
            continue;
        }
        into = nullptr;
        if (k == 'B' && f.size() >= 10) {
            p = nullptr; b = nullptr;
            if (f[1].empty() || out.boards.size() >= kBoards) continue;
            out.boards.emplace_back();
            b = &out.boards.back();
            b->uid = f[1]; b->save = f[2]; b->map = f[3]; b->host = f[4];
            int kind = atoi(f[5].c_str());
            b->kind = kind == 1 ? Kind::Host : kind == 2 ? Kind::Seen : Kind::Mine;
            b->created = atoll(f[6].c_str()); b->last = atoll(f[7].c_str());
            b->loose_money = real(f[8]); b->loose_tonnes = real(f[9]);
            if (f.size() > 12) { b->host_id = f[10]; if (!f[11].empty() && b->save.empty() && b->kind == Kind::Mine) slots.push_back({f[11], out.boards.size() - 1}); b->fed = atoi(f[12].c_str()); }
            into = &b->loose_ores;
        } else if (k == 'R' && b && f.size() >= 5) {
            if (f[1].empty() || b->rows.size() >= kRows) continue;
            b->rows.push_back({f[1], f[2], real(f[3]), real(f[4])});
            if (f.size() > 6) { b->rows.back().loads = whole(f[5]); b->rows.back().best = real(f[6]); }
            if (f.size() > 10) { Row& r = b->rows.back(); r.tips = whole(f[7]); r.dumps = whole(f[8]); r.lost = real(f[9]); r.lost_worth = real(f[10]); if (f.size() > 11) r.ways = whole(f[11]); }
            into = &b->rows.back().ores;
        } else if (k == 'H' && b && f.size() >= 4) {
            if (f[1].empty() || b->hopper.size() >= kRows) continue;
            b->hopper[f[1]] = {real(f[2]), real(f[3])};
            into = &b->hopper[f[1]].ores;
        } else if (k == 'E' && b && f.size() >= 2) {
            b->pay.game = clip(f[1], 40); if (f.size() >= 3) b->pay.run = std::max(0ll, atoll(f[2].c_str()));
        } else if (k == 'e' && b && f.size() >= 3) {
            if (!f[1].empty() && b->pay.sums.size() < kRows) b->pay.sums[f[1]] = real(f[2]);
        } else if (k == 'T' && f.size() >= 3) {
            if (f[1].empty() || out.taken.sums.size() >= 1000) continue;
            read_taken(f, out.taken);
        } else if (k == 'S' && b && f.size() >= 5) {
            if (b->sales.size() >= kSales) continue;
            b->sales.push_back({atoi(f[1].c_str()), f[2], real(f[3]), real(f[4])});
            into = &b->sales.back().ores;
        } else if (k == 'F' && f.size() >= 8) {
            b = nullptr; p = nullptr;
            if (f[1].empty() || out.profiles.size() >= kProfiles) continue;
            p = &out.profiles[f[1]];
            *p = {};
            p->id = f[1]; p->name = f[2]; p->money = real(f[3]); p->tonnes = real(f[4]);
            p->hours = real(f[5]); p->moved = real(f[6]); p->seen = atoll(f[7].c_str());
            if (f.size() > 8) p->account = real(f[8]);
            if (f.size() > 12) { p->best_sale = real(f[9]); p->best_game = real(f[10]); p->games = std::max(0, atoi(f[11].c_str())); p->maps = std::max(0, atoi(f[12].c_str())); }
            if (f.size() > 18) { p->loads = whole(f[13]); p->ping = whole(f[15]); p->wins = whole(f[16]); p->cheers = whole(f[17]); p->driving = f[18]; }
            into = &p->ores;
        } else if (k == 'Q' && f.size() >= 3) {
            if (out.own.size() >= kOwn) continue;
            out.own.push_back({0, "", real(f[1]), real(f[2])});
            into = &out.own.back().ores;
        } else if (k == 'V') {
            out.lock = true;
            if (f.size() >= 3) out.price = real(f[2]);
            if (f.size() >= 5) { out.trailer = real(f[3]); out.tool = real(f[4]); }
        } else if (k == 'J' && f.size() >= 5) {
            out.respawn = sane({atoi(f[1].c_str()), atoi(f[2].c_str()), atoi(f[3].c_str()), atoi(f[4].c_str())});
        } else if (k == 'G' && f.size() >= 3) {
            out.pay.game = clip(f[1], 40); out.pay.on = f[2] == "1"; if (f.size() >= 4) out.pay.run = std::max(0ll, atoll(f[3].c_str()));
        } else if (k == 'g' && f.size() >= 3) {
            if (!f[1].empty() && out.pay.sums.size() < kRows) { out.pay.sums[f[1]] = real(f[2]); if (f.size() >= 4) out.pay.joined[f[1]] = real(f[3]); if (f.size() >= 5) out.pay.from[f[1]] = real(f[4]); }
        } else if (k == 'U' && f.size() >= 2) {
            out.upgrades = std::clamp(atoi(f[1].c_str()), 0, 10);
        } else if (k == 'o' && f.size() >= 2) {
            out.rests = f[1] == "1";
        } else if (k == 'W' && f.size() >= 2) {
            out.version = whole(f[1]);
        } else if (k == 'C' && f.size() >= 7) {
            Contest& c = out.contest;
            c = {};
            c.id = std::max(0ll, atoll(f[1].c_str())); c.goal = (Goal)std::clamp(atoi(f[2].c_str()), 0, 3); c.ore = f[3]; c.by = f[4];
            c.minutes = std::clamp(atoi(f[5].c_str()), 1, 240); c.left = std::min(real(f[6]), c.minutes * 60.0);
        } else if (k == 'c' && f.size() >= 4) {
            if (!f[1].empty() && out.contest.rows.size() < kRows) out.contest.rows.push_back({f[1], f[2], real(f[3])});
        } else if (k == 'X' && f.size() >= 9) {
            if (f[1].size() == 1 && out.acts.size() < kActs) out.acts.push_back({f[1][0], f[2], f[3], f[4], f[5], f[6], whole(f[7]), whole(f[8])});
        } else if (k == 'M' && p && f.size() >= 5) {
            if (p->machines.size() >= kMachines) continue;
            p->machines.push_back({f[1], real(f[2]), real(f[3]), std::max(0, atoi(f[4].c_str()))});
            if (f.size() > 6) { p->machines.back().shown = clip(f[5], 60); p->machines.back().type = std::clamp(atoi(f[6].c_str()), -1, 100); }
        } else if (k == 'A' && p && f.size() >= 6) {
            if (f[1].empty() || p->awards.size() >= kAwards) continue;
            Award& a = p->awards[clip(f[1], 24)];
            a.step = std::clamp(atoi(f[2].c_str()), 0, 3);
            for (int i = 0; i < 3; i++) a.when[i] = std::max(0ll, atoll(f[3 + i].c_str()));
        } else if (k == 'K' && p && f.size() >= 9) {
            for (int i = 0; i < 8; i++) p->ups[i] = std::clamp(atoi(f[1 + i].c_str()), 0, 10);
            p->ups_known = true;
        } else if (k == 'D' && p && f.size() >= 3) {
            if (const int t = atoi(f[1].c_str()); t >= 0 && t < 100) p->types[t] = real(f[2]);
        } else if (k == 'Y' && (p || b) && f.size() >= 5) {
            if (const int j = atoi(f[1].c_str()); j >= 0 && j < kJobs) (p ? p->work : b->work).all[j] = {real(f[2]), real(f[3]), real(f[4])};
        } else if (k == 'y' && p && f.size() >= 6) {
            if (const int j = atoi(f[1].c_str()); j >= 0 && j < kJobs && !f[2].empty() && p->work.by[j].size() < kMachines) p->work.by[j][f[2]] = {real(f[3]), real(f[4]), real(f[5])};
        } else if (k == 'm' && (p || b) && f.size() >= 4) {
            (p ? p->work : b->work).mud = mud(f);
        } else if (k == 'z' && p && f.size() >= 4) {
            p->here_mud = mud(f);
        } else if (k == 'Z' && p) {
            for (int j = 0; j < kJobs && j + 1 < (int)f.size(); j++) p->here[j] = real(f[1 + j]);
        } else if (k == 'b' && p && f.size() >= 12) {
            Deeds& d = p->deeds;
            d.told = whole(f[1]); d.run = whole(f[2]); d.run_best = whole(f[3]); d.cheering = whole(f[4]); d.races = whole(f[5]); d.crew = whole(f[6]); d.shared = whole(f[7]); d.owned = whole(f[8]);
            d.upright_best = real(f[9]); d.upright_from = real(f[10]); d.recoveries = std::max(-1, atoi(f[11].c_str()));
        }
    }
    largest_first(slots, [&](auto& e) { return -(double)out.boards[e.second].created; });      // the oldest first
    for (auto& [slot, i] : slots)                        // the game writes a save when a game is left, so the newest one has it
        if (std::none_of(out.boards.begin(), out.boards.end(), [&](const Board& o) { return o.save == slot && o.created > out.boards[i].created; })) take_slot(out, out.boards[i], slot);
    for (Board& o : out.boards) count_loads(o);
    return true;
}
}  // namespace

Board* find_board(Store& s, const std::string& uid) {
    for (Board& b : s.boards) if (b.uid == uid) { b.text.reset(); return &b; }
    return nullptr;
}

Board& start_game(Store& s, const std::string& save, const std::string& map, int loaded_tick, long long now, const std::string& uid) {
    std::erase_if(s.boards, nothing);
    for (Board& b : s.boards) {
        if (b.kind != Kind::Mine || save.empty() || b.save != save) continue;
        b.text.reset();
        if (loaded_tick < 0) { b.save.clear(); continue; }             // the slot was started over: this one is history
        if (b.fed > loaded_tick) { b.hopper.clear(); b.fed = 0; }      // tipped in after the save was written
        while (!b.sales.empty()) {                                     // sold after the save was written: undone by the load
            const Sale& l = b.sales.back();
            if (l.tick <= loaded_tick) break;
            double *m = &b.loose_money, *t = &b.loose_tonnes;
            for (Row& r : b.rows) if (r.id == l.id) { m = &r.money; t = &r.tonnes; }
            *m = std::max(0.0, *m - l.money);
            *t = std::max(0.0, *t - l.tonnes);
            const Sale gone = l;
            b.sales.pop_back();
            if (gone.id.empty()) add(b.loose_ores, gone.ores, -1);
            for (Row& r : b.rows) {
                if (gone.id.empty() || r.id != gone.id) continue;
                add(r.ores, gone.ores, -1);
                r.loads = std::max(0, r.loads - 1);
                if (gone.money < r.best) continue;
                r.best = 0;
                for (const Sale& o : b.sales) if (o.id == r.id) r.best = std::max(r.best, o.money);
            }
        }
        if (!map.empty()) b.map = map;
        return b;
    }
    Board b;
    b.uid = uid; b.save = save; b.map = map; b.created = b.last = now;
    s.boards.push_back(b);
    return s.boards.back();
}

void take_slot(Store& s, Board& b, const std::string& save) {
    for (Board& o : s.boards) if (o.save == save) { o.save.clear(); o.text.reset(); }
    b.save = save; b.text.reset();
}
void trim_store(Store& s, const std::string& me, const std::string& keep) {
    auto cut = [&](size_t most, auto count, auto drop) { for (size_t n = count(); n > most; n--) drop(); };
    cut(400, [&] { return (size_t)std::count_if(s.boards.begin(), s.boards.end(), [](const Board& b) { return b.kind != Kind::Mine; }); }, [&] {
        auto old = s.boards.end();
        for (auto i = s.boards.begin(); i != s.boards.end(); ++i) if (i->kind != Kind::Mine && i->uid != keep && (old == s.boards.end() || i->last < old->last)) old = i;
        if (old != s.boards.end()) s.boards.erase(old);
    });
    cut(400, [&] { return s.profiles.size(); }, [&] {
        auto old = s.profiles.end();
        for (auto i = s.profiles.begin(); i != s.profiles.end(); ++i) if (i->first != me && (old == s.profiles.end() || i->second.seen < old->second.seen)) old = i;
        if (old != s.profiles.end()) s.profiles.erase(old);
    });
}
std::string clip(const std::string& s, size_t n) {
    if (s.size() <= n) return s;
    while (n && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
    return s.substr(0, n);
}

std::vector<Sale> add_sale(Board& b, const std::string& id, const std::string& name, double money, double tonnes, int tick, long long now, const Ores& ores) {
    if (!sound(money) || !std::isfinite(tonnes) || id.empty()) return {};
    Row& r = row(b, id, name);
    r.money += money; r.tonnes += tonnes; b.last = now;
    return {note(b, tick, id, money, tonnes, ores)};
}

void add_fed(Board& b, const std::string& id, const std::string& name, double value, double tonnes, const Ores& ores) {
    if (!sound(tonnes) || !std::isfinite(value) || value < 0 || id.empty()) return;
    row(b, id, name);
    b.hopper[id].value += value;
    b.hopper[id].tonnes += tonnes;
    add(b.hopper[id].ores, ores);
}

std::vector<Sale> add_truck(Board& b, double money, double tonnes, int tick, long long now, const Ores& ores) {
    if (!sound(money) || !std::isfinite(tonnes)) return {};
    std::vector<Sale> made;
    double value = 0, mass = 0;
    Ores in, rest = ores;                                // rest: what no player can be named for
    for (auto& [id, f] : b.hopper) { value += f.value; mass += f.tonnes; add(in, f.ores); }
    // more left the hopper than we saw go in: the rest was there before, or came from nobody in particular
    const double known = value > 0 ? std::min(1.0, value * kMissed / money) : 0;
    for (auto& [id, f] : b.hopper) {
        if (value <= 0) break;
        const double m = money * known * f.value / value, t = mass > 0 ? tonnes * known * f.tonnes / mass : 0;
        if (m <= 0) continue;
        Row& r = row(b, id, "");
        r.money += m; r.tonnes += t;
        Ores mine;                                       // each ore goes to who tipped that ore in
        for (auto& [ore, a] : f.ores) {
            auto s = ores.find(ore);
            if (s == ores.end() || in[ore].tonnes <= 0) continue;
            const double part = known * a.tonnes / in[ore].tonnes;
            mine[ore] = {s->second.value * part, s->second.tonnes * part};
        }
        add(rest, mine, -1);
        made.push_back(note(b, tick, id, m, t, mine));
    }
    if (known < 1) {
        b.loose_money += money * (1 - known); b.loose_tonnes += tonnes * (1 - known);
        made.push_back(note(b, tick, "", money * (1 - known), tonnes * (1 - known), rest));
    } else if (!rest.empty()) made.push_back(note(b, tick, "", 0, 0, rest));    // so a load takes it back too
    const double left = value > money ? 1 - money / value : 0;
    for (auto it = b.hopper.begin(); it != b.hopper.end();) {
        it->second.value *= left; it->second.tonnes *= left;
        for (auto& [ore, a] : it->second.ores) { a.value *= left; a.tonnes *= left; }
        if (it->second.tonnes < 0.01) it = b.hopper.erase(it); else ++it;
    }
    b.last = now;
    return made;
}

bool name_ores(Board& b, Sale& told) {
    if (told.ores.empty()) return false;
    for (size_t i = b.sales.size(); i-- > 0;) {
        Sale& s = b.sales[i];
        if (s.id != told.id || !s.ores.empty() || std::fabs(s.money - told.money) > 0.02 + told.money * 1e-5) continue;
        double t = 0, v = 0, part = 1;                   // no more ore than the sale was
        for (auto& [m, a] : told.ores) { t += a.tonnes; v += a.value; }
        if (t > s.tonnes * 1.02 + 0.05) part = s.tonnes / t;
        if (v > s.money * 1.02 + 1) part = std::min(part, s.money / v);
        for (auto& [m, a] : told.ores) { a.tonnes *= part; a.value *= part; }
        s.ores = told.ores; told.tick = s.tick;
        for (Row& r : b.rows) if (r.id == s.id) add(r.ores, told.ores);
        return true;
    }
    return false;
}

Ores ores_of(const Board& b) {
    Ores o = b.loose_ores;
    for (auto& r : b.rows) add(o, r.ores);
    return o;
}

// Their words in other languages are looked up where they are drawn: the names themselves are compared and go to other players
[[maybe_unused]] static constexpr const char* kOreWords[] = {TrMark("Azurite"), TrMark("Ironstone"), TrMark("Quartz"), TrMark("Quartz gravel"), TrMark("Road mix"), TrMark("Dirt"), TrMark("Topsoil"), TrMark("Duff"), TrMark("Sand"), TrMark("Gravel"), TrMark("Rock"), TrMark("Clay"), TrMark("Asphalt"), TrMark("Ice"), TrMark("Snow"), TrMark("Concrete"), TrMark("Moraine")};
std::string ore_name(const std::string& m) {             // as the game calls them on screen
    static const std::map<std::string, const char*> known = {{"blue_ore_2", "Azurite"}, {"blue_ore", "Ironstone"}, {"rusty_ore", "Ironstone"},
                                                             {"rusty_ore_2", "Ironstone"}, {"space_rock", "Quartz"}, {"roadmix", "Road mix"}};
    auto k = known.find(m);
    if (k != known.end()) return k->second;
    std::string s = pretty(m);
    for (size_t i = 1; i < s.size(); i++) if (s[i] >= 'A' && s[i] <= 'Z') s[i] += 32;
    return s;
}
std::vector<OreLine> ore_lines(const Ores& o) {
    std::map<std::string, Amount> by;
    for (auto& [m, a] : o) { Amount& t = by[ore_name(m)]; t.value += a.value; t.tonnes += a.tonnes; }
    std::vector<OreLine> v;
    for (auto& [n, a] : by) v.push_back({n, a.value, a.tonnes});
    largest_first(v, [](auto& e) { return e.value; });
    return v;
}

void score(Contest& c, const Sale& s, bool named_later) {
    if (!c.id || c.left <= 0 || s.id.empty() || (named_later && c.goal != Goal::Ore)) return;
    double v = s.money;
    if (c.goal == Goal::Tonnes) v = s.tonnes;
    if (c.goal == Goal::Ore) { v = 0; for (auto& [m, a] : s.ores) if (const std::string n = ore_name(m); n == c.ore || n.starts_with(c.ore + " ")) v += a.tonnes; }     // "Quartz" takes quartz gravel too
    if (!sound(v)) return;
    Row* r = nullptr;
    for (Row& o : c.rows) if (o.id == s.id) r = &o;
    if (!r) { if (c.rows.size() >= kRows) return; c.rows.push_back({s.id, "Player"}); r = &c.rows.back(); }
    r->money = c.goal == Goal::Load ? std::max(r->money, v) : r->money + v;
}
std::vector<Row> standings(const Contest& c) { auto v = c.rows; best_first(v); return v; }

void rename_id(Board& b, const std::string& from, const std::string& to) {
    if (from == to) return;
    size_t i = 0;
    while (i < b.rows.size() && b.rows[i].id != from) i++;
    if (i == b.rows.size()) return;
    Row old = b.rows[i];
    b.rows.erase(b.rows.begin() + i);
    Row& r = row(b, to, old.name);
    r.money += old.money; r.tonnes += old.tonnes; r.loads += old.loads; r.best = std::max(r.best, old.best);
    r.tips += old.tips; r.dumps += old.dumps; r.ways += old.ways; r.lost += old.lost; r.lost_worth += old.lost_worth;
    add(r.ores, old.ores);
    for (Sale& s : b.sales) if (s.id == from) s.id = to;
    if (auto it = b.hopper.find(from); it != b.hopper.end()) {
        Fed f = it->second;
        b.hopper.erase(it);
        b.hopper[to].value += f.value; b.hopper[to].tonnes += f.tonnes; add(b.hopper[to].ores, f.ores);
    }
}

bool take_host_board(Store& s, Board b, const std::string& host, const std::string& host_id) {
    b.kind = Kind::Host; b.host = host; b.host_id = host_id; b.save.clear(); b.hopper.clear(); b.sales.clear();
    b.work = {};                                         // what this player did there is not the host's to say
    for (const Board& o : s.boards) if (o.kind == Kind::Seen && o.save == b.uid) b.work.add(o.work);
    if (Board* had = find_board(s, b.uid)) {
        if (had->kind != Kind::Host || (!had->host_id.empty() && had->host_id != host_id)) return false;
        b.work.add(had->work);
        *had = b;
    } else s.boards.push_back(b);
    std::erase_if(s.boards, [&](const Board& o) { return o.kind == Kind::Seen && o.save == b.uid; });       // counted while this one was silent
    return true;
}

std::vector<Row> ranked(const Board& b) { auto v = b.rows; best_first(v); return v; }

static bool stands_for(const Board& h, const Board& o) {
    return o.kind == Kind::Seen && !o.host_id.empty() && h.kind == Kind::Host && h.host_id == o.host_id && h.created <= o.created && h.last >= o.last;
}
bool stands_twice(const Store& s, const Board& o) {
    if (o.kind != Kind::Seen) return false;
    return std::any_of(s.boards.begin(), s.boards.end(), [&](const Board& h) { return stands_for(h, o); });
}
void drop_empty(Store& s) { std::erase_if(s.boards, nothing); }
std::map<std::string, std::string> known_ids(const Store& s) {
    std::map<std::string, std::string> known;
    auto learn = [&](const std::string& id, const std::string& name) { if (id.rfind("n:", 0) != 0) known[name] = id; };
    for (auto& b : s.boards) for (auto& r : b.rows) learn(r.id, r.name);
    for (auto& [id, p] : s.profiles) learn(id, p.name);
    return known;
}
std::vector<Row> overall(const Store& s) {
    const auto known = known_ids(s);
    std::map<std::string, Row> sum;
    std::map<std::string, long long> when;
    auto id_of = [&](const Row& r) -> const std::string& { const auto k = known.find(r.name); return r.id.rfind("n:", 0) == 0 && k != known.end() ? k->second : r.id; };
    for (auto& b : s.boards) for (const bool twice = stands_twice(s, b); auto& r : b.rows) {
        const std::string& id = id_of(r);
        if (twice && id == b.host_id) continue;          // the host's board has all of the host's own sales, but may not name the guests' early ones
        if (twice && std::any_of(s.boards.begin(), s.boards.end(), [&](const Board& h) {
                return stands_for(h, b) && std::any_of(h.rows.begin(), h.rows.end(), [&](const Row& o) { return id_of(o) == id && o.money + 0.01 >= r.money; }); })) continue;      // it does name them
        Row& o = sum[id];
        o.id = id; o.money += r.money; o.tonnes += r.tonnes; o.loads += r.loads; o.best = std::max(o.best, r.best);
        o.tips += r.tips; o.dumps += r.dumps; o.ways += r.ways; o.lost += r.lost; o.lost_worth += r.lost_worth;
        add(o.ores, r.ores);
        if (o.name.empty() || b.last >= when[id]) { o.name = r.name; when[id] = b.last; }
    }
    for (auto& [id, p] : s.profiles) {                   // a friend's own game knows the games you were not in
        Row& o = sum[id];
        o.id = id; if (!p.name.empty()) o.name = p.name;
        if (p.money > o.money) { o.money = p.money; o.tonnes = p.tonnes; o.loads = std::max(o.loads, p.loads); if (!p.ores.empty()) o.ores = p.ores; }
    }
    std::vector<Row> v;
    for (auto& [id, r] : sum) v.push_back(r);
    best_first(v);
    return v;
}

Row overall_of(const Store& s, const std::string& id) {
    for (auto& r : overall(s)) if (r.id == id) return r;
    return {id, ""};
}

std::string write_store(const Store& s) {
    std::string o = kHead;
    for (auto& [game, sum] : s.taken.sums) put(o, taken_line(Line('T'), s.taken, game));
    for (auto& b : s.boards) if (!nothing(b)) put(o, b, true);
    for (auto& [id, p] : s.profiles) put(o, p, true);
    return o;
}
std::function<std::string()> store_later(const Store& s, const std::string& open, const std::string& me) {
    struct Piece { std::shared_ptr<const std::string> text; std::shared_ptr<const Board> board; std::shared_ptr<const Profile> card; };
    auto kept = [](const auto& what) { if (!what.text) { std::string t; put(t, what, true); what.text = std::make_shared<const std::string>(std::move(t)); } return what.text; };
    std::string head = kHead;
    for (auto& [game, sum] : s.taken.sums) put(head, taken_line(Line('T'), s.taken, game));
    std::vector<Piece> all;
    all.reserve(s.boards.size() + s.profiles.size());
    for (auto& b : s.boards) if (!nothing(b)) { if (b.uid == open) all.push_back({nullptr, std::make_shared<const Board>(b)}); else all.push_back({kept(b)}); }
    for (auto& [id, p] : s.profiles) if (id == me) all.push_back({nullptr, nullptr, std::make_shared<const Profile>(p)}); else all.push_back({kept(p)});
    return [head = std::move(head), all = std::move(all)] {
        std::string o = head;
        for (auto& e : all) if (e.text) o += *e.text; else if (e.board) put(o, *e.board, true); else put(o, *e.card, true);
        return o;
    };
}
bool read_store(const std::string& text, Store& out) { out = {}; return read_any(text, out); }
std::string write_message(const Board* b, const std::vector<const Profile*>& ps, const Store* more) {
    std::string o = kHead;
    if (b) put(o, *b, false);
    for (auto* p : ps) if (p) put(o, *p, false);
    if (!more) return o;
    for (auto& s : more->own) { put(o, Line('Q') << s.money << s.tonnes); put(o, s.ores); }
    if (const Contest& c = more->contest; c.id) {
        put(o, Line('C') << c.id << (long long)c.goal << c.ore << c.by << (long long)c.minutes << c.left);
        for (auto& r : c.rows) put(o, Line('c') << r.id << r.name << r.money);
    }
    if (more->lock) put(o, Line('V') << 1ll << std::max(0.0, more->price) << std::max(0.0, more->trailer) << std::max(0.0, more->tool));
    if (const RespawnRule& r = more->respawn; r.mode) put(o, Line('J') << (long long)r.mode << (long long)r.cost << (long long)r.climb << (long long)r.cool);
    if (const PayList& l = more->pay; !l.game.empty()) {
        put(o, Line('G') << l.game << (l.on ? 1ll : 0ll) << l.run);
        for (auto& [id, sum] : l.sums) {
            Line g('g');
            g << id << sum;
            if (const auto j = l.joined.find(id), f = l.from.find(id); j != l.joined.end()) { g << j->second; if (f != l.from.end()) g << f->second; }
            put(o, g);
        }
    }
    if (more->rests) put(o, Line('o') << 1ll);
    if (more->version) put(o, Line('W') << (long long)more->version);
    if (more->upgrades) put(o, Line('U') << (long long)more->upgrades);
    for (auto& a : more->acts) put(o, Line('X') << std::string(1, a.kind) << a.from << a.name << a.to << a.to_name << a.ore << (long long)a.n << (long long)a.minutes);
    return o;
}
std::string fit_message(const Board* b, const std::vector<const Profile*>& ps, const Store* more, size_t most) {
    std::string t = write_message(b, ps, more);
    if (t.size() <= most) return t;
    std::vector<Profile> small;
    std::vector<const Profile*> of;
    for (auto* p : ps) if (p) { small.push_back(*p); small.back().machines.clear(); small.back().ores.clear(); for (auto& m : small.back().work.by) m.clear(); }
    for (auto& p : small) of.push_back(&p);
    if (t = write_message(b, of, more); t.size() <= most || !b) return t;
    Board o = *b;
    o.rows = ranked(*b);
    for (Row& r : o.rows) r.ores.clear();
    while ((t = write_message(&o, of, more)).size() > most && !o.rows.empty()) o.rows.resize(o.rows.size() / 2);
    return t;
}
bool read_message(const std::string& text, Store& out) { return read_store(text, out); }

void sort_machines(std::vector<Machine>& v) {
    largest_first(v, [](auto& e) { return e.hours; });
    if (v.size() > kMachines) v.resize(kMachines);
}
void keep_names(const std::vector<Machine>& had, std::vector<Machine>& now) {
    std::map<std::string, const Machine*> by;
    for (auto& m : had) by[m.name] = &m;
    for (Machine& m : now) {
        const auto o = by.find(m.name);
        if (o == by.end()) continue;
        if (m.shown.empty()) m.shown = o->second->shown;
        if (m.type < 0) m.type = o->second->type;
    }
}
std::string machine_name(const Machine& m) { return m.shown.empty() ? pretty(m.name) : m.shown; }
std::string machine_name(const Profile& p, const std::string& key) {
    for (auto& m : p.machines) if (m.name == key) return machine_name(m);
    return pretty(key);
}
std::string trade_of(const Profile& p) {
    std::map<std::string, double> by;
    double all = 0;
    for (int j = 0; j < kSeated; j++) if (const char* t = job_kind(j).trade) { by[t] += p.work.all[j].s; all += p.work.all[j].s; }
    if (all < 1800) return "";                           // half an hour of work first
    return std::max_element(by.begin(), by.end(), [](auto& a, auto& b) { return a.second < b.second; })->first;
}

Title title_of(double h) {
    static const struct { const char* name; double from; } t[] = {{TrMark("Greenhorn"), 0}, {TrMark("Spotter"), 2}, {TrMark("Laborer"), 8}, {TrMark("Operator"), 20}, {TrMark("Senior operator"), 50},
                                                                  {TrMark("Foreman"), 100}, {TrMark("Site boss"), 200}, {TrMark("Superintendent"), 400}, {TrMark("Quarry baron"), 700}, {TrMark("Dirt legend"), 1000}};
    constexpr int n = sizeof t / sizeof *t;
    int i = n - 1;
    while (i > 0 && h < t[i].from) i--;
    return {t[i].name, i + 1 < n ? t[i + 1].name : nullptr, t[i].from, i + 1 < n ? t[i + 1].from : t[i].from};
}

std::string map_label(const std::string& title, const std::string& save) {
    const std::string n = map_from_save(save);
    const bool id = std::none_of(title.begin(), title.end(), [](char c) { return c >= 'A' && c <= 'Z'; });    // rakaia_gorge
    return (id ? pretty(title) : title) + (n == "1" ? "" : " (save " + n + ")");
}

std::string pretty(const std::string& id) {
    std::string o = id;
    bool up = true;
    for (char& c : o) {
        if (c == '_' || c == '-') c = ' ';
        if (up && c >= 'a' && c <= 'z') c = (char)(c - 32);
        up = c == ' ';
    }
    return o;
}

std::string money_text(double v) {
    char t[40];
    print(t, sizeof t, "%.0f", std::isfinite(v) ? std::max(0.0, v) : 0.0);
    std::string o = t;
    for (int i = (int)o.size() - 3; i > 0; i -= 3) o.insert(i, ",");
    return "$" + o;
}

// ".../saves/valley.4.save" -> "4": which of a map's saves this is
std::string map_from_save(const std::string& save) {
    std::string f = save.substr(save.find_last_of("/\\") + 1);
    if (f.size() > 5 && f.ends_with(".save")) f.resize(f.size() - 5);
    size_t dot = f.find_last_of('.');
    if (dot == std::string::npos || dot + 1 == f.size() || f.find_first_not_of("0123456789", dot + 1) != std::string::npos) return "1";
    return f.substr(dot + 1);
}
}  // namespace mm
