#define _CRT_SECURE_NO_WARNINGS
#include "scores.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string_view>

namespace mm {
namespace {
constexpr size_t kOres = 32, kActs = 8, kOwn = 32, kSales = 1000, kRows = 256, kMachines = 400, kSentMachines = 40, kAwards = 100, kBoards = 5000, kProfiles = 1000, kText = 200, kPath = 1000;
constexpr double kMissed = 1.25;                         // the belts empty the hopper while it is being filled

bool nothing(const Board& b) { return b.rows.empty() && b.loose_money <= 0 && b.slot.empty() && !(b.work.any() && (b.kind == Kind::Host || !b.save.empty())); }        // nothing was ever sold, or worked on in a game that can go on
bool sound(double v) { return std::isfinite(v) && v > 0 && v < 1e15; }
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
void uncount(Board& b, const Spill& s) {
    for (Row& r : b.rows) {
        if (r.id != s.id) continue;
        int& n = s.tipped ? r.tips : s.way ? r.ways : r.dumps;
        n = std::max(0, n - 1); r.lost = std::max(0.0, r.lost - s.tonnes); r.lost_worth = std::max(0.0, r.lost_worth - s.worth);
    }
}
void best_first(std::vector<Row>& v) {
    std::stable_sort(v.begin(), v.end(), [](const Row& a, const Row& b) { return a.money > b.money; });
}

// ---- text: a letter, then tab-separated fields
std::string esc(const std::string& s) {
    std::string o;
    for (unsigned char c : s.substr(0, kPath)) {
        if (c < 0x20 || c == '%' || c == 0x7f) { char t[4]; snprintf(t, sizeof t, "%%%02X", c); o += t; } else o += (char)c;
    }
    return o;
}
std::string unesc(const std::string& s, size_t most) {
    std::string o;
    for (size_t i = 0; i < s.size() && o.size() < most; i++) {
        if (s[i] != '%') { o += s[i]; continue; }
        if (i + 2 >= s.size()) break;
        char c = (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16);
        i += 2;
        if ((unsigned char)c >= 0x20) o += c;            // no control characters on anyone's screen
    }
    return o;
}
std::string num(double v) { char t[40]; snprintf(t, sizeof t, "%.4f", v); return t; }
double real(const std::string& s) { double v = strtod(s.c_str(), nullptr); return sound(v) ? v : 0; }
struct Line {
    std::string s;
    explicit Line(char c) : s(1, c) {}
    Line& operator<<(const std::string& v) { s += '\t'; s += esc(v); return *this; }
    Line& operator<<(double v) { s += '\t'; s += num(v); return *this; }
    Line& operator<<(long long v) { s += '\t'; s += std::to_string(v); return *this; }
};
void put(std::string& o, const Line& l) { o += l.s; o += '\n'; }
void put(std::string& o, const Ores& v) { for (auto& [m, a] : v) put(o, Line('O') << m << a.value << a.tonnes); }
void put(std::string& o, const Work& w) {
    for (int j = 0; j < kJobs; j++) if (w.all[j].s > 0) put(o, Line('Y') << (long long)j << w.all[j].s << w.all[j].t << w.all[j].m);
}
void put(std::string& o, const Board& b, bool all) {
    put(o, Line('B') << b.uid << (all ? b.save : std::string()) << b.map << b.host << (long long)b.kind << b.created << b.last
                     << b.loose_money << b.loose_tonnes << (all ? b.host_id : std::string()) << (all ? b.slot : std::string()) << (long long)b.fed << (all ? (long long)b.clean.loads : -1ll) << (all ? (long long)b.clean.spills : -1ll) << (all ? (long long)b.clean.was : 0ll));
    put(o, b.loose_ores);
    for (auto& r : ranked(b)) { put(o, Line('R') << r.id << r.name << r.money << r.tonnes << (long long)r.loads << r.best << (long long)r.tips << (long long)r.dumps << r.lost << r.lost_worth << (long long)r.ways); put(o, r.ores); }
    if (!all) return;
    put(o, b.work);
    for (auto& [id, f] : b.hopper) { put(o, Line('H') << id << f.value << f.tonnes); put(o, f.ores); }
    if (!b.pay.game.empty()) { put(o, Line('E') << b.pay.game); for (auto& [id, sum] : b.pay.sums) put(o, Line('e') << id << sum); }
    for (auto& s : b.spills) put(o, Line('P') << (long long)s.tick << s.id << s.worth << s.tonnes << (s.way ? 2ll : (long long)s.tipped));        // versions before 1.4 read 2 as a dump
    for (auto& s : b.sales) { put(o, Line('S') << (long long)s.tick << s.id << s.money << s.tonnes); put(o, s.ores); }
}
void put(std::string& o, const Profile& p, bool all) {
    put(o, Line('F') << p.id << p.name << p.money << p.tonnes << p.hours << p.moved << p.seen << p.account << p.best_sale << p.best_game << (long long)p.games << (long long)p.maps
                     << (long long)p.loads << (long long)p.level << (long long)p.ping << (long long)p.wins << (long long)p.cheers << p.driving);
    put(o, p.ores);
    size_t n = 0;                                        // versions before 1.3 read the first four and skip the lines they do not know
    for (auto& m : p.machines) if (all || n++ < kSentMachines) put(o, Line('M') << m.name << m.hours << m.tonnes << (long long)m.recoveries << m.shown << (long long)m.type);
    for (auto& [id, a] : p.awards) if (a.step) put(o, Line('A') << id << (long long)a.step << a.when[0] << a.when[1] << a.when[2]);
    if (p.ups_known) { Line k('K'); for (int l : p.ups) k << (long long)l; put(o, k); }
    for (auto& [t, h] : p.types) put(o, Line('D') << (long long)t << h);
    put(o, p.work);
    for (int j = 0; j < kJobs; j++) {
        std::vector<std::pair<std::string, Done>> v(p.work.by[j].begin(), p.work.by[j].end());
        std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second.s > b.second.s; });
        if (!all && v.size() > 3) v.resize(3);
        for (auto& [m, d] : v) put(o, Line('y') << (long long)j << m << d.s << d.t << d.m);
    }
    if (!all) { if (std::any_of(p.here, p.here + kJobs, [](double s) { return s > 0; })) { Line z('Z'); for (double s : p.here) z << s; put(o, z); } return; }
    if (const Deeds& d = p.deeds; d.told) put(o, Line('b') << (long long)d.told << (long long)d.run << (long long)d.run_best << (long long)d.cheering << (long long)d.races << (long long)d.crew << (long long)d.shared << (long long)d.owned << d.upright_best << d.upright_from << (long long)d.recoveries);
}
constexpr const char* kHead = "MoneyMatters 1\n";

bool read_any(const std::string& text, Store& out) {
    if (text.rfind(kHead, 0) != 0) return false;
    Board* b = nullptr;
    Profile* p = nullptr;
    Ores* into = nullptr;                                // whose ores the next lines are
    auto whole = [](const std::string& s) { return std::clamp(atoi(s.c_str()), 0, 1000000000); };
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
            if (f.size() > 12) { b->host_id = f[10]; b->slot = f[11]; b->fed = atoi(f[12].c_str()); }
            if (f.size() > 15) b->clean = {std::max(-1, atoi(f[13].c_str())), std::max(-1, atoi(f[14].c_str())), whole(f[15])};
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
            b->pay.game = clip(f[1], 40);
        } else if (k == 'e' && b && f.size() >= 3) {
            if (!f[1].empty() && b->pay.sums.size() < kRows) b->pay.sums[f[1]] = real(f[2]);
        } else if (k == 'N' && f.size() >= 3) {
            if (!f[1].empty() && out.marks.size() < kRows) out.marks[f[1]] = f[2];
        } else if (k == 'T' && f.size() >= 3) {
            if (f[1].empty() || out.taken.sums.size() >= 1000) continue;
            out.taken.sums[f[1]] = real(f[2]);
            if (f.size() >= 5) out.taken.unsaved[f[1]] = {real(f[3]), strtoull(std::string(f[4]).c_str(), nullptr, 10)};
        } else if (k == 'P' && b && f.size() >= 6) {
            if (b->spills.size() < kSales) b->spills.push_back({atoi(f[1].c_str()), f[2], real(f[3]), real(f[4]), f[5] == "1", f[5] == "2"});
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
            if (f.size() > 18) { p->loads = whole(f[13]); p->level = whole(f[14]); p->ping = whole(f[15]); p->wins = whole(f[16]); p->cheers = whole(f[17]); p->driving = f[18]; }
            into = &p->ores;
        } else if (k == 'L' && f.size() >= 2) {
            out.replayed = f[1]; out.ores = f.size() > 2 && f[2] == "2";
        } else if (k == 'Q' && f.size() >= 3) {
            if (out.own.size() >= kOwn) continue;
            out.own.push_back({0, "", real(f[1]), real(f[2])});
            into = &out.own.back().ores;
        } else if (k == 'V') {
            out.lock = true;
        } else if (k == 'J' && f.size() >= 5) {
            out.respawn = sane({atoi(f[1].c_str()), atoi(f[2].c_str()), atoi(f[3].c_str()), atoi(f[4].c_str())});
        } else if (k == 'G' && f.size() >= 3) {
            out.pay.game = clip(f[1], 40); out.pay.on = f[2] == "1";
        } else if (k == 'g' && f.size() >= 3) {
            if (!f[1].empty() && out.pay.sums.size() < kRows) { out.pay.sums[f[1]] = real(f[2]); if (f.size() >= 4) out.pay.joined[f[1]] = real(f[3]); }
        } else if (k == 'U' && f.size() >= 2) {
            out.upgrades = std::clamp(atoi(f[1].c_str()), 0, 10);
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
        } else if (k == 'Z' && p) {
            for (int j = 0; j < kJobs && j + 1 < (int)f.size(); j++) p->here[j] = real(f[1 + j]);
        } else if (k == 'b' && p && f.size() >= 12) {
            Deeds& d = p->deeds;
            d.told = whole(f[1]); d.run = whole(f[2]); d.run_best = whole(f[3]); d.cheering = whole(f[4]); d.races = whole(f[5]); d.crew = whole(f[6]); d.shared = whole(f[7]); d.owned = whole(f[8]);
            d.upright_best = real(f[9]); d.upright_from = real(f[10]); d.recoveries = std::max(-1, atoi(f[11].c_str()));
        }
    }
    for (Board& o : out.boards) count_loads(o);
    return true;
}
}  // namespace

Board* find_board(Store& s, const std::string& uid) {
    for (Board& b : s.boards) if (b.uid == uid) return &b;
    return nullptr;
}

Board& start_game(Store& s, const std::string& save, const std::string& map, int loaded_tick, long long now, const std::string& uid) {
    std::erase_if(s.boards, nothing);
    for (Board& b : s.boards) {
        if (b.kind != Kind::Mine || save.empty() || b.save != save) continue;
        if (loaded_tick < 0) { b.save.clear(); continue; }             // the slot was started over: this one is history
        if (b.fed > loaded_tick) { b.hopper.clear(); b.fed = 0; }      // tipped in after the save was written
        while (!b.spills.empty() && b.spills.back().tick > loaded_tick) {
            uncount(b, b.spills.back());
            b.spills.pop_back();
        }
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
    b.uid = uid; b.save = save; b.map = map; b.created = b.last = now; b.clean = {0, 0, 0};
    s.boards.push_back(b);
    return s.boards.back();
}

void settle_slot(Store& s, const std::string& save, long long written) {
    if (save.empty()) return;
    Board* own = nullptr;
    for (Board& b : s.boards)
        if (b.kind == Kind::Mine && b.save.empty() && b.slot == save && b.created <= written && (!own || b.created >= own->created)) own = &b;
    if (own) {
        for (Board& b : s.boards) if (b.save == save) b.save.clear();
        own->save = save;
    }
    for (Board& b : s.boards) if (b.slot == save) b.slot.clear();
}
std::string& mark_of(Store& s, const std::string& me) {
    // from before each account had its own: the file's mark is the first account's, or that of one who has played with the mod
    if (!s.marks.count(me)) s.marks[me] = s.marks.empty() || s.profiles.count(me) ? s.replayed : "";
    return s.marks[me];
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

void add_spill(Board& b, const std::string& id, const std::string& name, double worth, double tonnes, bool tipped, int tick, bool way) {
    if (!sound(tonnes) || !std::isfinite(worth) || worth < 0 || id.empty()) return;
    Row& r = row(b, id, name);
    (tipped ? r.tips : way ? r.ways : r.dumps)++;
    r.lost += tonnes; r.lost_worth += worth;
    b.spills.push_back({tick, id, worth, tonnes, tipped, way && !tipped});
    if (b.spills.size() > kSales) b.spills.erase(b.spills.begin());
}
bool add_to_tip(Board& b, const std::string& id, double worth, double tonnes, int tick, int within) {
    if (!sound(tonnes) || !std::isfinite(worth) || worth < 0) return false;
    for (size_t i = b.spills.size(); i-- > 0;) {
        Spill& s = b.spills[i];
        if (s.id != id || !s.tipped) continue;
        if (tick < s.tick || tick - s.tick > within) return false;
        s.tonnes += tonnes; s.worth += worth;
        for (Row& r : b.rows) if (r.id == id) { r.lost += tonnes; r.lost_worth += worth; }
        return true;
    }
    return false;
}
bool take_spill_back(Board& b, const std::string& id, double tonnes, bool tipped, bool way) {
    for (size_t i = b.spills.size(); i-- > 0;) {
        const Spill& s = b.spills[i];
        if (s.id != id || s.tipped != tipped || s.way != way || std::abs(s.tonnes - tonnes) > 0.06) continue;
        uncount(b, s);
        b.spills.erase(b.spills.begin() + i);
        return true;
    }
    return false;
}
bool tip_ore_back(Board& b, const std::string& id, double tonnes) {
    for (size_t i = b.spills.size(); i-- > 0;) {
        Spill& s = b.spills[i];
        if (s.id != id || !s.tipped || std::abs(s.tonnes - tonnes) > 0.06) continue;
        for (Row& r : b.rows) if (r.id == id) { r.lost = std::max(0.0, r.lost - s.tonnes); r.lost_worth = std::max(0.0, r.lost_worth - s.worth); }
        s.tonnes = s.worth = 0;
        return true;
    }
    return false;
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
    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.value > b.value; });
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
    for (Spill& s : b.spills) if (s.id == from) s.id = to;
    add(r.ores, old.ores);
    for (Sale& s : b.sales) if (s.id == from) s.id = to;
    if (auto it = b.hopper.find(from); it != b.hopper.end()) {
        Fed f = it->second;
        b.hopper.erase(it);
        b.hopper[to].value += f.value; b.hopper[to].tonnes += f.tonnes; add(b.hopper[to].ores, f.ores);
    }
}

bool take_host_board(Store& s, Board b, const std::string& host, const std::string& host_id) {
    b.kind = Kind::Host; b.host = host; b.host_id = host_id; b.slot.clear(); b.save.clear(); b.hopper.clear(); b.sales.clear(); b.spills.clear();
    b.work = {}; b.clean = {};                           // what this player did there is not the host's to say
    bool counted = false;                                // loads of this board went into the run while another stood in for it
    for (const Board& o : s.boards) if (o.kind == Kind::Seen && o.save == b.uid) { b.work.add(o.work); counted |= !o.rows.empty(); }
    if (Board* had = find_board(s, b.uid)) {
        if (had->kind != Kind::Host || (!had->host_id.empty() && had->host_id != host_id)) return false;
        b.work.add(had->work);
        if (!counted) b.clean = had->clean;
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
    if (!s.replayed.empty()) put(o, Line('L') << s.replayed << (s.ores ? 2ll : 0ll));
    for (auto& [id, log] : s.marks) put(o, Line('N') << id << log);
    for (auto& [game, sum] : s.taken.sums) {
        Line l('T');
        l << game << sum;
        if (const auto u = s.taken.unsaved.find(game); u != s.taken.unsaved.end()) l << u->second.before << std::to_string(u->second.date);
        put(o, l);
    }
    for (auto& b : s.boards) if (!nothing(b)) put(o, b, true);
    for (auto& [id, p] : s.profiles) put(o, p, true);
    return o;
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
    if (more->lock) put(o, Line('V') << 1ll);
    if (const RespawnRule& r = more->respawn; r.mode) put(o, Line('J') << (long long)r.mode << (long long)r.cost << (long long)r.climb << (long long)r.cool);
    if (const PayList& l = more->pay; !l.game.empty()) {
        put(o, Line('G') << l.game << (l.on ? 1ll : 0ll));
        for (auto& [id, sum] : l.sums) {
            Line g('g');
            g << id << sum;
            if (const auto j = l.joined.find(id); j != l.joined.end()) g << j->second;
            put(o, g);
        }
    }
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

void read_logbook(const std::string& t, Profile& out) {
    out.machines.clear(); out.hours = out.moved = 0;
    Machine m;
    auto done = [&] {
        if (!m.name.empty() && (m.hours > 0 || m.tonnes > 0)) { out.hours += m.hours; out.moved += m.tonnes; out.machines.push_back(m); }
        m = {};
    };
    for (size_t at = 0; at < t.size();) {
        size_t end = std::min(t.find('\n', at), t.size());
        std::string l = t.substr(at, end - at);
        at = end + 1;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        size_t eq = l.find('=');
        if (l.size() > 2 && l[0] == '[' && l.back() == ']') {
            done();
            m.name = l.substr(1, l.size() - 2);
            std::erase(m.name, '"');
        } else if (eq != std::string::npos && l[0] != '#') {
            std::string k = l.substr(0, l.find_first_of(" =")), v = l.substr(eq + 1);
            if (k == "hours") m.hours = real(v);
            else if (k == "tonnes") m.tonnes = real(v);
            else if (k == "recoveries") m.recoveries = std::max(0, atoi(v.c_str()));
        }
    }
    done();
    sort_machines(out.machines);
}
void sort_machines(std::vector<Machine>& v) {
    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.hours > b.hours; });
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
    static const struct { const char* name; double from; } t[] = {{"Greenhorn", 0}, {"Spotter", 2}, {"Labourer", 8}, {"Operator", 20}, {"Senior operator", 50},
                                                                  {"Foreman", 100}, {"Site boss", 200}, {"Superintendent", 400}, {"Quarry baron", 700}, {"Dirt legend", 1000}};
    constexpr int n = sizeof t / sizeof *t;
    int i = n - 1;
    while (i > 0 && h < t[i].from) i--;
    return {t[i].name, i + 1 < n ? t[i + 1].name : nullptr, t[i].from, i + 1 < n ? t[i + 1].from : t[i].from};
}

// which machines carry loads: only for spills. What the hours went into is measured, activity.cpp
static const struct { const char* kind; std::vector<const char*> words; } kKinds[] = {
        {"Road work", {"grader", "compactor", "roller", "paver", "striper", "roadmax", "roadbuilder", "mj_", "140h", "wp2"}},
        {"Hauling", {"haul", "truck", "tipper", "dump", "wagon", "semi", "pup", "bd160", "gd160", "belaz", "scraper", "hooklift", "a60h", "285xe", "mammoth", "rw_a36", "orecar", "745c", "trailer", "kipper", "man_tgs", "nordband"}},
        {"Dozing", {"dozer", "raupe", "cat_d", "ff560"}},
        {"Loading", {"loader", "cat988", "bison", "l68"}},
        {"Digging", {"excav", "shovel", "dragline", "bagger", "kondor", "pc900", "r9350", "cat335", "zx870", "395", "miner", "pc30"}},
        {"Crushing", {"crush", "conveyor", "screen", "stacker", "feeder", "tr300"}},
    };
static size_t kind_of(const std::string& machine) {
    size_t i = 0;
    for (; i < std::size(kKinds); i++) if (std::any_of(kKinds[i].words.begin(), kKinds[i].words.end(), [&](const char* w) { return machine.find(w) != std::string::npos; })) break;
    return i;
}
// The game's word on its bed goes before the name, except for what digs, loads or crushes: their buckets and hoppers are no beds
bool hauls(const std::string& m, bool sells) {
    const size_t i = kind_of(m);
    if (i == std::size(kKinds) || !strcmp(kKinds[i].kind, "Road work") || !strcmp(kKinds[i].kind, "Dozing")) return sells;
    return !strcmp(kKinds[i].kind, "Hauling");
}
bool is_plant(const std::string& m) {
    for (const char* w : {"conveyor", "crush", "screen", "stacker", "feeder", "tr300", "hopper", "mill", "plant", "wash", "sorter", "trommel"}) if (m.find(w) != std::string::npos) return true;
    return false;
}
double read_account(const std::string& t) {
    const size_t at = t.rfind("\ncredits = ");
    return at == std::string::npos ? 0 : real(t.substr(at + 11, 32));
}

int read_owned(const std::string& t) {
    const size_t at = t.rfind("classes = [", 0) == 0 ? 0 : t.find("\nclasses = [");
    if (at == std::string::npos) return 0;
    return (int)(std::count(t.begin() + at, t.begin() + std::min(t.find(']', at), t.size()), '"') / 2);
}

std::string map_label(const std::string& title, const std::string& save) {
    const std::string n = map_from_save(save);
    const bool id = std::none_of(title.begin(), title.end(), [](char c) { return c >= 'A' && c <= 'Z'; });    // rakaia_gorge
    return (id ? pretty(title) : title) + (n == "1" ? "" : " (save " + n + ")");
}

long long log_time(const std::string& f) {
    tm d = {};
    if (sscanf(f.c_str(), "run.%4d%2d%2d-%2d%2d%2d", &d.tm_year, &d.tm_mon, &d.tm_mday, &d.tm_hour, &d.tm_min, &d.tm_sec) != 6) return 0;
    d.tm_year -= 1900; d.tm_mon -= 1; d.tm_isdst = -1;
    return (long long)mktime(&d);
}

namespace {
// "... in the account: blue_ore_2 9.81 t dirt 0.06 t": tonnes from the line, worth by the stock prices, fitted to what was paid
Ores log_ores(const std::string& l, double money) {
    static const std::map<std::string, double> price = {{"sand", 30}, {"gravel", 40}, {"rock", 50}, {"roadmix", 40}, {"quartz", 550}, {"quartz_gravel", 550},
                                                        {"rusty_ore", 200}, {"rusty_ore_2", 200}, {"blue_ore", 200}, {"blue_ore_2", 600}};
    Ores o;
    const size_t from = l.find(" in the account: ");
    if (from == std::string::npos) return o;
    const char* p = l.c_str() + from + 17;
    char name[64];
    double t = 0, sum = 0;
    int used = 0;
    while (o.size() < kOres && sscanf(p, " %63s %lf t%n", name, &t, &used) == 2 && used) {
        p += used; used = 0;
        if (!sound(t)) continue;
        auto k = price.find(name);
        const double v = t * (k == price.end() ? 10 : k->second);
        o[name].tonnes += t; o[name].value += v; sum += v;
    }
    for (auto& [m, a] : o) a.value *= money / sum;
    return o;
}
}  // namespace

int fill_ores(Store& s, const std::string& log) {
    int n = 0;
    for (size_t at = 0; (at = log.find("sell: ", at)) != std::string::npos;) {
        const size_t end = std::min(log.find('\n', at), log.size());
        const std::string l = log.substr(at, end - at);
        at = end;
        const size_t name = l.find(" sold ");
        double tonnes = 0, money = 0;
        int tick = 0;
        if (name == std::string::npos || sscanf(l.c_str() + name, " sold %lf t for %lf at tick %d", &tonnes, &money, &tick) != 3 || !sound(money)) continue;
        const Ores ores = log_ores(l, money);
        auto weight = [](const Ores& o) { double t = 0; for (auto& [m, a] : o) t += a.tonnes; return t; };
        const double all = weight(ores);
        if (ores.empty()) continue;
        // none, or only a part of them: 1.0 lost those too
        auto lacks = [&](const Sale& e) { const double had = weight(e.ores); return e.tick == tick && (e.ores.empty() || (had < e.tonnes * 0.9 && had + 0.01 < all * e.money / money)); };
        for (Board& b : s.boards) {
            double sum = 0;
            for (auto& e : b.sales) if (lacks(e)) sum += e.money;
            if (std::fabs(sum - money) > 0.05) continue;
            for (auto& e : b.sales) {
                if (!lacks(e)) continue;
                if (e.id.empty()) add(b.loose_ores, e.ores, -1);
                for (Row& r : b.rows) if (!e.id.empty() && r.id == e.id) add(r.ores, e.ores, -1);
                e.ores.clear();
                add(e.ores, ores, e.money / money);
                if (e.id.empty()) add(b.loose_ores, e.ores);
                for (Row& r : b.rows) if (!e.id.empty() && r.id == e.id) add(r.ores, e.ores);
            }
            for (auto& e : b.sales)                      // what no player could be named for is in the players' ores now
                if (e.tick == tick && e.id.empty() && e.money == 0 && !e.ores.empty()) { add(b.loose_ores, e.ores, -1); e.ores.clear(); }
            n++;
            break;
        }
    }
    return n;
}

int replay_log(Store& s, const std::string& log, const std::string& file, const std::string& me, const std::string& my_name) {
    const long long when = log_time(file);
    std::string uid, path;                               // the board in play; the save a "loaded" line named for the next site
    int loaded = -1, games = 0, sold = 0;
    struct { bool on = false; double tonnes = 0, money = 0; int tick = 0, crew = 0; Ores ores; } own;     // waits for the line that says how
    auto book = [&](bool truck) {
        Board* b = own.on ? find_board(s, uid) : nullptr;
        own.on = false;
        if (!b) return;
        sold++; b->clean = {};                           // a log does not say what was lost on the way
        if (own.crew <= 1 || !truck) add_sale(*b, me, my_name, own.money, own.tonnes, own.tick, when, own.ores);
        else { b->hopper.clear(); add_truck(*b, own.money, own.tonnes, own.tick, when, own.ores); }
    };
    for (size_t at = 0; at < log.size();) {
        const size_t end = std::min(log.find('\n', at), log.size());
        std::string_view v(log.data() + at, end - at);
        at = end + 1;
        if (v.size() < 10 || (v[0] != 's')) continue;
        if (v.back() == '\r') v.remove_suffix(1);
        if (v.starts_with("save: loaded at tick ")) {
            const std::string l(v);
            const size_t from = l.rfind(", from ");
            if (from == std::string::npos) continue;
            loaded = atoi(l.c_str() + 21); path = l.substr(from + 7);
        } else if (v.starts_with("site '") && v.find("' loaded in ") != v.npos) {
            book(true);
            uid.clear();
            const std::string title(v.substr(6, v.find("' loaded in ") - 6));
            if (title != "start" && title != "picture" && title != "Picture") {
                uid = file + "#" + std::to_string(++games);
                uid = start_game(s, path, map_label(title, path), path.empty() ? -1 : loaded, when, uid).uid;
            }
            path.clear(); loaded = -1;
        } else if (v.starts_with("save: wrote ") && v.find(" at tick ") != v.npos) {
            Board* b = find_board(s, uid);               // a new game gets its slot with its first save
            if (!b || !b->save.empty() || b->kind != Kind::Mine) continue;
            const std::string slot(v.substr(12, v.rfind(" at tick ") - 12));
            for (Board& o : s.boards) if (o.save == slot) o.save.clear();
            b->map = map_label(b->map, slot); b->save = slot;
        } else if (v.starts_with("sell: ")) {
            const std::string l(v);
            const size_t for_ = l.find(" t for "), name = l.find(" sold ");
            if (for_ == std::string::npos || name == std::string::npos) {
                if (l.find(" t at tick ") != std::string::npos) book(l.starts_with("sell: a truck's "));
                continue;
            }
            book(true);
            double tonnes = 0, money = 0;
            int tick = 0;
            const char* crew = strstr(l.c_str(), "paid each of a crew of ");
            if (!crew || sscanf(l.c_str() + name, " sold %lf t for %lf at tick %d", &tonnes, &money, &tick) != 3) continue;
            const size_t player = l.find("player ");
            if (player == std::string::npos || player > name) { own.on = true; own.tonnes = tonnes; own.money = money; own.tick = tick; own.crew = atoi(crew + 23); own.ores = log_ores(l, money); continue; }
            Board* b = find_board(s, uid);               // another player's: the log has a number, not a name
            if (!b) continue;
            if (atoi(l.c_str() + player + 7) == 0 && b->save.empty()) b->kind = Kind::Seen;    // the host is someone else
            b->hopper.clear(); b->clean = {};
            add_truck(*b, money, tonnes, tick, when);
            sold++;
        }
    }
    book(true);
    std::erase_if(s.boards, nothing);
    return sold;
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
    snprintf(t, sizeof t, "%.0f", std::isfinite(v) ? std::max(0.0, v) : 0.0);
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
