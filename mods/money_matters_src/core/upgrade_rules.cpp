#include "upgrade_rules.h"
#include "lines.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace mm {
namespace {
// A full load-out truck pays about 14,660, split in a crew. A first level is under three trucks, each next one costs about
// 30 percent more, and everything at the top is about 630 trucks.
constexpr UpKind kUpKinds[kUps] = {
    {"engine", TrMark("Engine"), TrMark("engine power"), {40000, 52000, 68000, 88000, 114000, 149000, 193000, 251000, 326000, 424000}, {5, 10, 15, 20, 25, 30, 35, 40, 45, 50}, false},
    {"pull", TrMark("Pulling force"), TrMark("pulling and pushing force"), {35000, 46000, 59000, 77000, 100000, 130000, 169000, 220000, 286000, 371000}, {5, 10, 15, 20, 25, 30, 35, 40, 45, 50}, false},
    {"speed", TrMark("Top speed"), TrMark("top speed"), {40000, 52000, 68000, 88000, 114000, 149000, 193000, 251000, 326000, 424000}, {5, 10, 15, 20, 25, 30, 35, 40, 45, 50}, false},
    {"brakes", TrMark("Brakes"), TrMark("braking force"), {15000, 19500, 25000, 33000, 43000, 56000, 72000, 94000, 122000, 159000}, {5, 10, 15, 20, 25, 30, 35, 40, 45, 50}, false},
    {"response", TrMark("Quick pedals"), TrMark("wait after the pedal"), {12000, 15500, 20000, 26000, 34000, 45000, 58000, 75000, 98000, 127000}, {6, 12, 18, 24, 30, 36, 42, 48, 54, 60}, true},
    {"starter", TrMark("Quick starter"), TrMark("engine starting time"), {6000, 8000, 10000, 13000, 17000, 22000, 29000, 38000, 49000, 64000}, {8, 16, 24, 32, 40, 48, 56, 64, 70, 75}, true},
    {"hydraulics", TrMark("Hydraulic speed"), TrMark("speed of arms, blades and beds"), {35000, 46000, 59000, 77000, 100000, 130000, 169000, 220000, 286000, 371000}, {5, 10, 15, 20, 25, 30, 35, 40, 45, 50}, false},
    {"force", TrMark("Digging force"), TrMark("force of arms and blades"), {35000, 46000, 59000, 77000, 100000, 130000, 169000, 220000, 286000, 371000}, {5, 10, 15, 20, 25, 30, 35, 40, 45, 50}, false},
};
constexpr const char *kUpHead = "MoneyMatters upgrades 2", *kUpHead1 = "MoneyMatters upgrades 1";
// 1.0 had three bigger levels: what was bought there becomes the level that does at least as much
int from_first(int kind, int level) {
    static constexpr int gave[6][3] = {{5, 10, 15}, {5, 10, 15}, {5, 10, 15}, {5, 10, 15}, {10, 20, 30}, {15, 30, 45}};
    if (level <= 0 || kind >= 6) return 0;
    int l = 1;
    while (l < kUpLevels && kUpKinds[kind].percent[l - 1] < gave[kind][std::min(level, 3) - 1]) l++;
    return l;
}
std::string dollars(double v) {
    char t[32];
    print(t, sizeof t, "%.0f", v);
    std::string s = t;
    for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, ",");
    return "$" + s;
}
int find(const std::string& id) {
    for (int i = 0; i < kUps; i++) if (id == kUpKinds[i].id) return i;
    return -1;
}
std::vector<std::string> fields(const std::string& line) {
    std::vector<std::string> v(1);
    for (char c : line) if (c == '\t') v.emplace_back(); else if (c != '\r') v.back() += c;
    return v;
}
bool sane(float v) { return std::isfinite(v) && v > 1e-4f && v < 1e9f; }
}  // namespace

const UpKind& up_kind(Up k) { return kUpKinds[(int)k]; }
double up_factor(Up k, int level) {
    if (level <= 0) return 1;
    const UpKind& u = up_kind(k);
    const double p = u.percent[std::min(level, kUpLevels) - 1] / 100.0;
    return u.less ? 1 - p : 1 + p;
}
std::string up_effect(Up k, int level, bool log) {
    if (level <= 0) return "";
    const UpKind& u = up_kind(k);
    return (u.less ? "-" : "+") + std::to_string(u.percent[std::min(level, kUpLevels) - 1]) + "% " + (log ? u.what : TrOf(u.what));
}

bool read_ups(const std::string& text, UpRecord& out) {
    out = {};
    if (text.empty()) return true;
    bool first = true, old = false;
    size_t at = 0;
    while (at < text.size()) {
        const size_t end = std::min(text.find('\n', at), text.size());
        const auto f = fields(text.substr(at, end - at));
        at = end + 1;
        if (first) { old = f[0] == kUpHead1; if (!old && f[0] != kUpHead) return false; first = false; continue; }
        if (f[0] == "level" && f.size() >= 3) {
            if (const int k = find(f[1]); k >= 0) out.level[k] = old ? from_first(k, atoi(f[2].c_str())) : std::clamp(atoi(f[2].c_str()), 0, kUpLevels);
        } else if (f[0] == "unsaved" && f.size() >= 5) {
            const int k = find(f[1]), was = atoi(f[2].c_str()), l = old && k >= 0 ? from_first(k, was - 1) + 1 : was;     // unpaid, it falls back to the one before
            const double p = to_double(f[3].c_str());
            if (still_unsaved(f[4].c_str()) && k >= 0 && l >= 1 && l <= kUpLevels && std::isfinite(p) && out.unsaved.size() < kUps * kUpLevels)
                out.unsaved.push_back({(Up)k, l, p});
        }
    }
    return true;
}
std::string write_ups(const UpRecord& r) {
    std::string o = std::string(kUpHead) + "\n";
    for (int i = 0; i < kUps; i++) if (r.level[i]) o += std::string("level\t") + kUpKinds[i].id + "\t" + std::to_string(r.level[i]) + "\n";
    for (auto& u : r.unsaved) {
        char p[40];
        print(p, sizeof p, "%.2f", u.price);
        o += std::string("unsaved\t") + up_kind(u.kind).id + "\t" + std::to_string(u.level) + "\t" + p + "\t1\n";
    }
    return o;
}
void up_add(UpRecord& r, Up k, double price) {
    int& l = r.level[(int)k];
    if (l >= kUpLevels) return;
    r.unsaved.push_back({k, ++l, price});
}
void up_undo(UpRecord& r, Up k) {
    for (size_t i = r.unsaved.size(); i-- > 0;)
        if (r.unsaved[i].kind == k) { r.level[(int)k] = r.unsaved[i].level - 1; r.unsaved.erase(r.unsaved.begin() + i); return; }
}
bool up_confirm(UpRecord& r) { return !std::exchange(r.unsaved, {}).empty(); }
bool up_paid(UpRecord& r, const UpRecord& paid) {
    bool any = false;
    for (int k = 0; k < kUps; k++) if (paid.level[k] > r.level[k]) { r.level[k] = paid.level[k]; any = true; }
    return std::erase_if(r.unsaved, [&](const UpUnsaved& u) { return u.level <= paid.level[(int)u.kind]; }) || any;
}
std::vector<UpUnsaved> up_drop_unsaved(UpRecord& r) {
    for (auto& u : r.unsaved) r.level[(int)u.kind] = std::min(r.level[(int)u.kind], u.level - 1);
    return std::exchange(r.unsaved, {});
}

std::string up_refusal(Up k, const UpAsk& a) {
    if (a.host <= 0) return Tr("Upgrades are not switched on in this game");
    if (!a.known) return Tr("The record of what you bought cannot be read");
    if (a.level >= kUpLevels) return Tr("Fully upgraded");
    if (a.level >= a.host) return form(Tr("The host allows up to level %d"), a.host);
    if (!a.real) return Tr("Not in a test drive");
    if (a.busy) return Tr("A delivery is on its way: wait until it is paid");
    const double price = up_kind(k).price[a.level];
    if (!std::isfinite(a.account) || a.account < price) return form(Tr("%s needed"), dollars(price).c_str());
    return "";
}

void UpLoan::lend(uintptr_t owner, const std::vector<UpWant>& wants) {
    for (const UpWant& w : wants) {
        const float is = *w.at;
        if (w.factor == 1 || !sane(is) || std::any_of(lent_.begin(), lent_.end(), [&](const Lent& l) { return l.at == w.at; })) continue;
        const float ours = (float)(is * w.factor);
        lent_.push_back({owner, w.at, is, ours});
        *w.at = ours;
    }
}
void UpLoan::give_back(const std::function<bool(uintptr_t)>& alive) {
    uintptr_t last = 0;
    bool ok = false;
    std::erase_if(lent_, [&](const Lent& l) {
        if (l.owner != last) { last = l.owner; ok = alive(last); }
        if (ok && *l.at == l.ours) *l.at = l.base;       // changed meanwhile: that one is right
        return ok;
    });
    if (lent_.size() > 4000) lent_.erase(lent_.begin(), lent_.end() - 4000);
}
}  // namespace mm
