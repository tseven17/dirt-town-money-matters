// What this player does right now. Five times a second it looks at the machine they sit in: the logbook's own seconds and tonnes
// for it, where it stands, what is in its beds and buckets, whether a hand is on the controls. It only reads.
#include "mm.h"
#include "watch.h"
#include "machine_types.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace mm {
namespace {
using namespace act_at;
constexpr ULONGLONG kEvery = 200, kAround = 1000;
constexpr double kNext = 20;                             // metres to a truck that is being loaded, or to a machine that is pulled
Detector g_seen;
bool g_broken;
uintptr_t g_at;
ULONGLONG g_next, g_next_around;
float g_hands[kInputs4];
int g_driven = -1;
std::vector<double> g_m3;                                // in each load at the last look
double g_fell_at, g_clock;                               // when this machine's bucket got emptier, in looks' seconds
struct Neighbour { double at[3]; bool known = false; };
std::vector<Neighbour> g_around;                         // where every machine stood a second ago
double g_mine[3];
bool g_mine_known, g_pulls;
std::vector<uintptr_t> g_behind;                         // trailers that came along

uintptr_t base() { return (uintptr_t)ml->game; }
double step_length() {                                   // seconds: half-rate physics takes half the steps, each twice as long. One that cannot be right counts as the usual
    const float s = at<float>(base(), rva::kStepLength);
    return s >= 0.005f && s <= 0.1f ? s : 1 / 60.0;
}
uint32_t kind_at(uintptr_t m) { return (uint32_t)(at<uintptr_t>(m) - base()); }
double soil(uintptr_t load) {                            // m3 in its columns
    const List c = at<List>(load, off::kCells);
    if (!c.p || c.n > 100000) return 0;
    double s = 0;
    for (uint64_t i = 0; i < c.n; i++) for (int k = 0; k < 4; k++) { const float h = at<float>(c.p + i * off::kCellSize, off::kCellSoil + k * 4); if (h > 0) s += h; }
    return s * at<float>(load, off::kCellWide) * at<float>(load, off::kCellLong);
}
double tonnes_in(uintptr_t site, int k) {                // rocks too
    struct { double* m3; uint64_t n, cap; } v = {};
    const List mats = at<List>(site, off::kMaterials);
    ((void* (*)(void*, uintptr_t, int))(base() + rva::kLoadVolumes))(&v, site, k);
    double t = 0;
    for (uint64_t m = 0; v.m3 && m < v.n && m < mats.n && m < 64; m++) if (v.m3[m] > 0 && v.m3[m] < 1e5) t += v.m3[m] * at<float>(mats.p + m * off::kMaterialSize, off::kDensity) / 1000;
    if (v.m3) ((void (*)(void*))(base() + rva::kFree))(v.m3);
    return t;
}
bool sells(uintptr_t m, int k) {                         // a bed the game sells from, not a bucket
    __try {
        alignas(32) uint8_t o[0x200] = {};
        (*(void* (***)(void*, uintptr_t))m)[off::kBedSlot / 8](o, m);
        return o[0x120] && *(int*)o == k && o[0x87];
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
uintptr_t entry(uintptr_t site, const char* key, uint64_t n) {        // a line of the logbook
    if (!at<uint8_t>(site, kBookOn)) return 0;
    uintptr_t e = at<uintptr_t>(site, kBookRoot);
    for (int deep = 0; e && deep < 64; deep++) {
        const Text& t = at<Text>(e, kKey);
        const int c = memcmp(key, t.p, (size_t)std::min(n, t.n)), way = c ? c : n < t.n ? -1 : n > t.n;
        if (!way) return e;
        e = at<uintptr_t>(e, way < 0 ? kLeft : kRight);
    }
    return 0;
}
// which machines come along: at the same distance as a second ago though this one moved, and nobody else drives them
void look_around(uintptr_t site, uintptr_t mine, int player, const double* here, bool online) {
    const List machines = at<List>(site, off::kMachines), sims = at<List>(site, off::kSimulators), keys = at<List>(site, kKeys);
    const double moved = g_mine_known ? std::hypot(here[0] - g_mine[0], here[2] - g_mine[2]) : 0;
    if (g_around.size() != machines.n) g_around.assign((size_t)machines.n, {});
    const bool judge = moved > 0.5 && moved < 60;
    if (judge) { g_pulls = false; g_behind.clear(); }    // standing at a light, what hangs on it still hangs on it
    for (uint64_t i = 0; i < machines.n; i++) {
        const uintptr_t m = at<uintptr_t>(machines.p + i * 8);
        Neighbour& o = g_around[i];
        double p[3];
        if (!m || m == mine || kind_at(m) == kWalkerKind || !place(m, p)) { o.known = false; continue; }
        const double was = o.known ? std::hypot(o.at[0] - g_mine[0], o.at[2] - g_mine[2]) : 1e9, now = std::hypot(p[0] - here[0], p[2] - here[2]);
        const double went = o.known ? std::hypot(p[0] - o.at[0], p[2] - o.at[2]) : 0;
        memcpy(o.at, p, sizeof p); o.known = true;
        if (!judge || now > kNext + 10 || was > kNext + 10 || std::fabs(now - was) > 0.5 + moved * 0.1 || went < moved * 0.6) continue;
        if (online && (i >= sims.n || at<int>(sims.p + i * 4) != player)) continue;        // someone sits in it: a convoy
        if (const uint32_t k = kind_at(m); (k == kToolKind || k == kBodyKind) && at<uintptr_t>(m, kCarrier) == mine) continue;       // its own bucket or body
        const uintptr_t key = i < keys.n ? at<uintptr_t>(keys.p + i * 8) : 0;
        const int cls = key ? machine_kind(row_text(key)) : -1;
        if (cls == 2) g_behind.push_back(m);             // a trailer: its bed is this truck's
        else if (cls == 0) g_pulls = true;
    }
    memcpy(g_mine, here, sizeof g_mine); g_mine_known = true;
}
bool look(uintptr_t site, int player, ULONGLONG ms, Look& l) {
    const List machines = at<List>(site, off::kMachines), keys = at<List>(site, kKeys), loads = at<List>(site, off::kLoads);
    const int i = at<int>(site, kDriven);
    if (at<int>(site, kSeat) != 2 || i < 0 || (uint64_t)i >= machines.n || machines.n > 4096 || loads.n > 4096) return false;
    const uintptr_t m = at<uintptr_t>(machines.p + (uint64_t)i * 8);
    if (!m || m != ml->Controlled(site) || !place(m, l.at)) return false;
    l.index = i;
    if (i != g_driven) { g_driven = i; g_mine_known = g_pulls = false; g_behind.clear(); g_around.clear(); g_m3.clear(); g_fell_at = -100; g_next_around = 0; memset(g_hands, 0, sizeof g_hands); }
    if (const uintptr_t in = at<uintptr_t>(site, kInputs)) {
        const float* f = &at<float>(in + (uint64_t)i * kInputSize);
#ifdef T7_STAGING5
        float same[kInputs4];                            // the order of the public build
        for (int k = 0; k < (int)kInputs4; k++) same[k] = f[k < (int)kNewInput ? k : k + 1];
        f = same;
#endif
        for (int k = 0; k < (int)kInputs4; k++) { if (std::fabs(f[k] - g_hands[k]) > 0.01f) l.turned = true; g_hands[k] = f[k]; }
        l.pressed = hands_on(f, (int)kInputs4);
    }
    if (kind_at(m) == kWalkerKind) { l.machine = "walker"; l.s = at<int>(site, off::kTick) * step_length(); return true; }
    l.seated = true;
    const uintptr_t key = (uint64_t)i < keys.n ? at<uintptr_t>(keys.p + (uint64_t)i * 8) : 0;
    if (!key) return false;
    const Text& name = row_name(key);
    if (!name.p || !name.n || name.n > 200) return false;
    const uintptr_t e = entry(site, name.p, name.n);
    if (!e) return false;                                // its first second is still to come
    l.machine.assign(name.p, (size_t)name.n);
    l.s = at<double>(e, kSeconds); l.t = at<double>(e, kTonnes);
    l.trade = trade_of_class(machine_class(l.machine));
    const bool online = at<List>(site, off::kSimulators).n >= machines.n && ml->Session(nullptr);
    if (ms >= g_next_around) { g_next_around = ms + kAround; look_around(site, m, player, l.at, online); }
    l.pulls = g_pulls;

    auto machine_of = (uintptr_t (*)(uintptr_t, int))(base() + rva::kLoadMachine);
    if (g_m3.size() != loads.n) g_m3.assign((size_t)loads.n, -1);
    bool rose = false;
    for (int k = 0; k < (int)loads.n; k++) {
        const uintptr_t load = loads.p + (uint64_t)k * off::kLoadSize, o = machine_of(site, k);
        const uint32_t kind = o ? kind_at(o) : 0;
        const bool mine = o == m || ((kind == kToolKind || kind == kBodyKind) && at<uintptr_t>(o, kCarrier) == m) || std::find(g_behind.begin(), g_behind.end(), o) != g_behind.end();
        const double* p = &at<double>(load, off::kLoadPos);
        if (!mine && !(std::hypot(p[0] - l.at[0], p[2] - l.at[2]) < kNext)) { g_m3[k] = -1; continue; }
        const double m3 = soil(load), up = g_m3[k] < 0 ? 0 : m3 - g_m3[k];
        g_m3[k] = m3;
        if (!mine) { if (up > 0.01) rose = true; continue; }
        if (std::fabs(up) > 0.004 && l.trade == Trade::Plant) l.plant = true;
        if (sells(o, k)) { l.bed = true; l.bed_t += tonnes_in(site, k); }
        else if (up < -0.01) g_fell_at = g_clock;
    }
    g_clock += kEvery / 1000.0;
    l.filled = rose && g_clock - g_fell_at < 3;
    if (l.trade == Trade::Roller) {
        const uint64_t wheels = at<uint64_t>(m, kWheels);
        for (int w = 0; w < (int)std::min<uint64_t>(wheels, 16) && !l.vibrates; w++) {
            alignas(16) uint8_t c[0x80] = {};
            (*(void* (***)(void*, uintptr_t, int))m)[kContactSlot / 8](c, m, w);
            l.vibrates = *(float*)(c + kPack) > 0;
        }
    }
    return true;
}
void tick_(uintptr_t site, int player, ULONGLONG ms, Work& all, Work* here) {
    if (at<uint8_t>(site, off::kResim) || ms < g_next) return;
    g_next = ms + kEvery;
    if (site != g_at) { activity_drop(); g_at = site; }
    Look l;
    static Work nobody;
    if (look(site, player, ms, l)) g_seen.look(l, all, here ? *here : (nobody = {})); else g_seen.forget();
}
void walk(uintptr_t e, std::vector<Machine>& out, int deep) {
    if (!e || deep > 64 || out.size() > 5000) return;
    walk(at<uintptr_t>(e, kLeft), out, deep + 1);
    const double s = at<double>(e, kSeconds), t = at<double>(e, kTonnes);
    const std::string n = str(e + kKey);
    if (!n.empty() && std::isfinite(s) && std::isfinite(t) && (s > 0 || t > 0)) out.push_back({n, s / 3600, t, std::max(0, at<int>(e, kRecovered))});
    walk(at<uintptr_t>(e, kRight), out, deep + 1);
}
bool live(uintptr_t site, std::vector<Machine>& out) {
    if (!at<uint8_t>(site, kBookOn) || at<uint64_t>(site, kBookCount) > 5000) return false;
    walk(at<uintptr_t>(site, kBookRoot), out, 0);
    return true;
}
void broke(unsigned long code) {
    if (!g_broken) ml->Log(MOD, "fault 0x%08lX in what the hours go into: not measured until the next start", code);
    g_broken = true; g_seen.forget();
}
}  // namespace

void activity_tick(uintptr_t site, int player, ULONGLONG ms, Work& all, Work* here) {
    if (g_broken || !site) return;
    __try { tick_(site, player, ms, all, here); } __except (EXCEPTION_EXECUTE_HANDLER) { broke(GetExceptionCode()); }
}
void activity_drop() { g_seen.forget(); g_at = 0; g_driven = -1; g_m3.clear(); g_around.clear(); g_behind.clear(); g_mine_known = g_pulls = false; g_clock = 0; g_fell_at = -100; }
Job activity_now() { return g_seen.now(); }
bool read_live_logbook(uintptr_t site, std::vector<Machine>& out) {
    out.clear();
    if (g_broken || !site) return false;
    __try { return live(site, out); } __except (EXCEPTION_EXECUTE_HANDLER) { broke(GetExceptionCode()); return false; }
}
}  // namespace mm
