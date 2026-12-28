// Money Matters: loads that never arrive. Two measures. (1) The game itself lays every loose grain that comes to rest
// outside a load onto the ground, one call each; the grains are followed from the load they lay in to that call. What ends
// in a hopper, another bed, a plant or a sale never gets there. (2) For a machine on its side: what the bed held before,
// less what it holds now and what went into other loads. That also sees ore no grain was followed for, and ore off the map.
// The hooks only look. A game moves only its own player's loads: a guest's mod tells the host; a guest without it is judged
// from what can be seen of a machine lying on its side, and only that.
#include "mm.h"
#include "plain.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>

namespace mm {
namespace {
constexpr double kGrain = 0.00125;                       // m3, every grain
constexpr double kLoaded = 0.2, kLeast = 2, kPart = 0.2, kMuch = 5, kBack = 0.7;       // tonnes; parts of the load and of the heap
constexpr double kTip = 0.5, kFar = 2;                   // tonnes a tip-over counts from; the same seen in another player's game
constexpr double kWayLeast = 1, kWayPart = 0.1, kWayMuch = 3;                          // ore over the edge, added up over the trip
constexpr double kPlant = 30, kReach = 15, kJump = 15;   // metres
constexpr ULONGLONG kQuiet = 4000, kPortions = 15000, kLongest = 180000, kHeapLife = 1200000;
constexpr ULONGLONG kTipQuiet = 2500, kTipLongest = 8000, kFilling = 20000, kLeft = 60000, kParked = 600000, kHanded = 180000;
constexpr int kGrains = 65536, kDirect = 127;            // the game keeps a grain's load in a signed byte
struct Grain { float p[3]; uint32_t material; float v[3]; uint32_t alive; uint32_t rest[4]; };
static_assert(sizeof(Grain) == 48);
struct Spot { double x, z; };
struct Pour {
    ULONGLONG began = 0, last = 0;
    uint32_t n[64] = {}, all = 0;
    double x = 0, z = 0, far2 = 0, full = 0;             // sums; the load before
    std::vector<Spot> picked;
};
struct Seen { double y = 0, tonnes = 0; double held[64] = {}; };
struct Beside { uintptr_t machine; int sim; double held; };
struct Haul {
    uintptr_t machine = 0;
    int index = -1, sim = -1, driver = -1;
    ULONGLONG driver_at = 0, given_at = 0, loaded_at = 0, jumped_at = 0, raised_at = 0, handed_at = 0;
    ULONGLONG filled_at = 0;                             // seen being loaded, not merely found loaded
    bool station = false, hauler = false, tool = false, sold = false, down = false, met = false, named = false;     // tool: a bucket or blade, only its tip-overs are asked for
    double fell = 0, fell_worth = 0, said = 0;           // what its last fall lost, until it is loaded again
    double at[3] = {}, tonnes = 0, mark = 0;             // mark: what it held when it was last seen being loaded
    uint32_t given = 0;                                  // grains that went from it into another load, lately
    int64_t net[64] = {};                                // the same less what came from other loads, by material, ever
    double held[64] = {};                                // what it holds plus net: only digging adds to it, only a loss takes from it
    std::deque<Seen> past;                               // the last 4 s
    std::vector<Spot> picked;                            // where it was loaded
    Pour pour;
    ULONGLONG over = 0, moved_at = 0, upright_at = 0;    // on its side since, ore last left it
    double before[64] = {}, gone = 0, over_at[3] = {}, over_t = 0;
    std::vector<Beside> beside;                          // the other loads as they were then
    double booked[64] = {};                              // of this fall, judged already
    bool level = false;                                  // its bed was seen level: its axes can be trusted
    bool known = false, filling = false;                 // whose fall it was; it was being loaded
    double way[64] = {};                                 // over the edge on this trip, too little to count so far
    ULONGLONG gone_at = 0;                               // another player's, on its side
};
struct Lip { float lo[3], hi[3]; int left = 0; };        // where a bed is pouring over its edge right now
struct Heap { double x, z, r; uint32_t n[64], all, back; int tick; double tonnes; std::string id, ore; char what; bool told; ULONGLONG until; bool pile = false, fresh = false; };      // pile: a second load came to it, so nobody lost it

double g_grace = 12;                                     // metres around where it was loaded: a truck's length, so a dump right after leaving counts
bool g_in, g_broken;
uintptr_t g_at;                                          // the site all of this is about
std::vector<Haul> g_hauls;
std::vector<Heap> g_heaps;
Lip g_lip[kDirect + 1];
int16_t g_origin[kGrains];                               // the load it last lay in, -1 none
int8_t g_heap[kGrains];                                  // the heap it was dug from, -1 none
uint8_t g_was[kGrains];                                  // its material + 1 when last seen, 0 dead
float g_last[kGrains][3];
bool g_ore[64];
ULONGLONG g_busy;                                        // something was pouring
unsigned g_step;
bool g_watching;
int g_mine;                                              // this player's number

uintptr_t base() { return (uintptr_t)ml->game; }
double counts_from(double full) { return std::max(kLeast, std::min(full * kPart, kMuch)); }       // a fifth of the load, but 5 t is a spill out of any truck
double flat(double x, double z, const double* b) { return std::hypot(x - b[0], z - b[2]); }
uintptr_t load_at(const List& loads, int k) { return loads.p + (uint64_t)k * off::kLoadSize; }
void forget_grain(uint32_t i) { g_origin[i] = -1; g_heap[i] = -1; g_was[i] = 0; }
void forget_grains() {
    memset(g_origin, 0xFF, sizeof g_origin); memset(g_heap, 0xFF, sizeof g_heap); memset(g_was, 0, sizeof g_was);
    for (Lip& l : g_lip) l.left = 0;
}
double tonnes_of(uintptr_t site, int m, double grains) { return grains * kGrain * at<float>(at<List>(site, off::kMaterials).p + m * off::kMaterialSize, off::kDensity) / 1000; }

// ---- the hooks: numbers only, nothing on the heap but g_hauls, which only the tick changes
bool watching(uintptr_t site) { return g_in && !g_broken && !g_off && site == g_at && !at<uint8_t>(site, off::kResim); }

// a grain is about to become ground
void landed(uintptr_t site, uint32_t i, uint32_t material) {
    if (i >= kGrains) return;
    const int k = g_origin[i];
    const List grains = at<List>(site, off::kGrainList);
    if (watching(site) && g_watching && material < 64 && g_ore[material] && i < grains.n) {
        const float* p = at<Grain>(grains.p + (uint64_t)i * sizeof(Grain)).p;
        for (Heap& h : g_heaps) if (h.back && h.n[material] && std::hypot(p[0] - h.x, p[2] - h.z) < h.r) { h.back--; break; }      // put down again
        if (k >= 0 && k < (int)g_hauls.size() && g_hauls[k].hauler && !g_hauls[k].station && std::isfinite(p[0]) && std::isfinite(p[2])) {
            Pour& q = g_hauls[k].pour;
            const ULONGLONG ms = GetTickCount64();
            if (!q.began) q.began = ms;
            q.last = g_busy = ms;
            q.n[material]++; q.all++;
            q.x += p[0]; q.z += p[2];
            const double dx = p[0] - q.x / q.all, dz = p[2] - q.z / q.all;
            q.far2 += dx * dx + dz * dz;
        }
    }
    forget_grain(i);
}
// a bed pours a grain over its edge: it was never seen lying in the bed. The awake load it is at, when there is no doubt
void poured(uintptr_t site, const float* p) {
    if (!watching(site)) return;
    g_busy = GetTickCount64();
    const List loads = at<List>(site, off::kLoads);
    int best = -1, next = -1;
    double d1 = 15, d2 = 1e9;
    for (int k = 0; k < (int)g_hauls.size() && k < (int)loads.n && k <= kDirect; k++) {
        const uintptr_t l = load_at(loads, k);
        if (!at<uint8_t>(l, off::kLoadAwake)) continue;
        const double* c = &at<double>(l, off::kLoadPos);
        const double d = std::sqrt((c[0] - p[0]) * (c[0] - p[0]) + (c[1] - p[1]) * (c[1] - p[1]) + (c[2] - p[2]) * (c[2] - p[2]));
        if (d < d1) { d2 = best < 0 ? 1e9 : d1; next = best; d1 = d; best = k; } else if (d < d2) { d2 = d; next = k; }
    }
    if (best < 0 || (d2 < d1 + 2 && !(g_hauls[best].hauler && next >= 0 && g_hauls[next].hauler))) return;      // truck and trailer: the nearer one
    Lip& l = g_lip[best];
    for (int a = 0; a < 3; a++) {
        l.lo[a] = l.left ? std::min(l.lo[a], p[a]) : p[a];
        l.hi[a] = l.left ? std::max(l.hi[a], p[a]) : p[a];
    }
    l.left = 3;
}
void born(int i, const Grain& g, int home) {
    g_origin[i] = -1; g_heap[i] = -1;
    if (home < 0)
        for (int k = 0; k <= kDirect; k++) {
            const Lip& l = g_lip[k];
            if (l.left && g.p[0] > l.lo[0] - 0.8f && g.p[0] < l.hi[0] + 0.8f && g.p[1] > l.lo[1] - 1.5f && g.p[1] < l.hi[1] + 0.8f && g.p[2] > l.lo[2] - 0.8f && g.p[2] < l.hi[2] + 0.8f) { g_origin[i] = (int16_t)k; return; }
        }
    if (home >= 0 && home < (int)g_hauls.size() && g_hauls[home].hauler) return;       // a bed's own ore coming loose, not dug
    for (size_t h = 0; h < g_heaps.size(); h++)
        if (g_heaps[h].n[g.material] && std::hypot(g.p[0] - g_heaps[h].x, g.p[2] - g_heaps[h].z) < g_heaps[h].r) { g_heap[i] = (int8_t)h; return; }
}
// after the game took this step's grains over from the graphics card: which load each lies in
void follow(uintptr_t site) {
    if (!watching(site)) return;
    if (!g_watching) return;
    const ULONGLONG ms = GetTickCount64();
    if (g_step++ % (ms - g_busy < 5000 || !g_heaps.empty() ? 2 : 8)) return;
    const List grains = at<List>(site, off::kGrainList), homes = at<List>(site, off::kGrainHome);
    if (!grains.p || !homes.p) return;
    const int n = (int)std::min<uint64_t>({grains.n, homes.n, kGrains});
    const Grain* g = (const Grain*)grains.p;
    const int8_t* home = (const int8_t*)homes.p;
    for (int i = 0; i < n; i++) {
        if (!g[i].alive) { if (g_was[i]) forget_grain(i); continue; }
        const uint32_t m = g[i].material;
        if (m >= 64 || !g_ore[m]) { if (g_was[i]) forget_grain(i); continue; }
        float* p = g_last[i];
        if (g_was[i] != m + 1 || std::abs(p[0] - g[i].p[0]) + std::abs(p[1] - g[i].p[1]) + std::abs(p[2] - g[i].p[2]) > 4) born(i, g[i], home[i]);
        g_was[i] = (uint8_t)(m + 1);
        memcpy(p, g[i].p, 12);
        const int h = home[i];
        if (h < 0) continue;
        if (g_heap[i] >= 0) { if (g_heap[i] < (int)g_heaps.size()) g_heaps[g_heap[i]].back++; g_heap[i] = -1; }
        const int from = g_origin[i];
        if (from >= 0 && from != h && from < (int)g_hauls.size()) {
            Haul& a = g_hauls[from];
            if (ms - a.given_at > 10000) a.given = 0;
            a.given++; a.given_at = ms;
            a.net[m]++;
            if (h < (int)g_hauls.size()) g_hauls[h].net[m]--;
        }
        g_origin[i] = (int16_t)h;
    }
    for (Lip& l : g_lip) if (l.left) l.left--;
}
void broke(const char* where, unsigned long code) {
    if (!g_broken) ml->Log(MOD, "fault 0x%08lX in %s: spills are not counted until the next start", code, where);
    g_broken = true;
}
using HarvestFn = bool (*)(uintptr_t);
using RemoveFn = uint64_t (*)(uintptr_t, uint32_t, uint32_t);
using SpawnFn = bool (*)(uintptr_t, const float*, const float*, uint32_t);
HarvestFn g_harvest;
RemoveFn g_remove[2];
SpawnFn g_spawn;
void safe_follow(uintptr_t site) { __try { follow(site); } __except (EXCEPTION_EXECUTE_HANDLER) { broke("the grains", GetExceptionCode()); } }
void safe_landed(uintptr_t site, uint32_t i, uint32_t m) { __try { landed(site, i, m); } __except (EXCEPTION_EXECUTE_HANDLER) { broke("a grain landing", GetExceptionCode()); } }
void safe_poured(uintptr_t site, const float* p) { __try { poured(site, p); } __except (EXCEPTION_EXECUTE_HANDLER) { broke("a bed pouring", GetExceptionCode()); } }
bool on_harvest(uintptr_t site) {
    const bool r = g_harvest(site);
    if (!g_broken) safe_follow(site);
    return r;
}
template <int K> uint64_t on_land(uintptr_t grains, uint32_t i, uint32_t material) {
    if (!g_broken) safe_landed(grains - off::kGrainPool, i, material);
    return g_remove[K](grains, i, material);
}
bool on_pour(uintptr_t grains, const float* p, const float* v, uint32_t material) {
    const bool r = g_spawn(grains, p, v, material);
    if (r && !g_broken) safe_poured(grains - off::kGrainPool, p);
    return r;
}

// ---- the tick, four times a second
double ore_in(uintptr_t site, int k, bool own, double* by) {
    struct { double* m3; uint64_t n, cap; } v = {};
    const List mats = at<List>(site, off::kMaterials);
    const uintptr_t load = load_at(at<List>(site, off::kLoads), k);
    if (own) ((void* (*)(void*, uintptr_t, int))(base() + rva::kLoadVolumes))(&v, site, k);
    double tonnes = 0;
    memset(by, 0, 64 * sizeof(double));
    for (uint64_t m = 0; m < mats.n && m < 64; m++) {
        if (!g_ore[m]) continue;
        const double m3 = own ? (m < v.n ? v.m3[m] : 0) : ((double (*)(uintptr_t, int))(base() + rva::kColumnVolume))(load + off::kLoadBed, (int)m);
        if (!(m3 > 0.001) || m3 > 1e5) continue;
        tonnes += by[m] = m3 * at<float>(mats.p + m * off::kMaterialSize, off::kDensity) / 1000;
    }
    if (v.m3) ((void (*)(void*))(base() + rva::kFree))(v.m3);
    return tonnes;
}
struct Stand { bool side = false, raised = false; };
// the game's own word first (it lists what has fallen over, for "back on its wheels"), then how the machine stands: over 45
// degrees sideways or 60 any way. The bed alone only when it is all but upright on edge: the rear of an articulated truck
// can lie down while its cab stands, but a side dumper leans its bed 60 degrees on purpose
Stand stand(uintptr_t site, uintptr_t machine, int index, uintptr_t load, bool bed, bool was, bool& level) {
    Stand r;
    const List fallen = at<List>(site, off::kFallen);
    r.side = fallen.p && index >= 0 && (uint64_t)index < fallen.n && at<uint8_t>(fallen.p + index);
    alignas(32) float o[24] = {};
    (*(void* (***)(void*, uintptr_t))machine)[off::kPoseSlot / 8](o, machine);
    r.side |= o[5] < 0.5f || std::abs(o[1]) > (was ? 0.6f : 0.707f);        // one that never tells says upright
    const float* u = &at<float>(load, off::kLoadUp);
    const float a = std::hypot(u[0], u[1], u[2]), c = std::hypot(o[4], o[5], o[6]);
    if (!bed || !(a > 0.9f && a < 1.1f)) return r;
    level |= u[1] > 0.7f;
    r.side |= level && u[1] < 0.15f;
    r.raised = !r.side && c > 0.9f && (u[0] * o[4] + u[1] * o[5] + u[2] * o[6]) / (a * c) < 0.94f;      // 20 degrees
    return r;
}
// the bed the game sells from, not a bucket: asked as the game's own sale does
bool sells(uintptr_t m, int k) {
    __try {
        alignas(32) uint8_t o[0x200] = {};
        (*(void* (***)(void*, uintptr_t))m)[off::kBedSlot / 8](o, m);
        return o[0x120] && *(int*)o == k && o[0x87];
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
std::string name_of_machine(uintptr_t m) { char t[96] = ""; return ml->MachineName(m, t, sizeof t) > 0 ? t : ""; }

const char* excused(uintptr_t site, const std::vector<Spot>& picked, const double* c) {
    if (((int (*)(uintptr_t, float, float))(base() + rva::kSellingAt))(site + off::kSellPoints, (float)c[0], (float)c[2]) >= 0) return "at a selling point";
    for (const Spot& s : picked) if (flat(s.x, s.z, c) < g_grace) return "where it was loaded";
    return nullptr;
}
bool at_plant(uintptr_t site, uintptr_t self, const double* c) {
    const List machines = at<List>(site, off::kMachines), trucks = at<List>(site, off::kTrucks), loads = at<List>(site, off::kLoads);
    for (uint64_t i = 0; i < machines.n && i < 4096; i++) {
        const uintptr_t m = at<uintptr_t>(machines.p + i * 8);
        double p[3];
        if (m && m != self && (i == at<uint64_t>(site, off::kFeeder) || is_plant(name_of_machine(m))) && place(m, p) && flat(p[0], p[2], c) < kPlant) return true;
    }
    for (uint64_t t = 0; t < trucks.n && t < 64; t++) {
        const int k = at<int>(trucks.p + t * off::kTruckSize, off::kTruckLoad);
        if (k >= 0 && (uint64_t)k < loads.n && flat(at<double>(load_at(loads, k), off::kLoadPos), at<double>(load_at(loads, k), off::kLoadPos + 16), c) < kReach) return true;
    }
    return false;
}
const char* called(char what) { return what == 't' ? "tipped over" : what == 'w' ? "lost on the way" : "dumped"; }
void say(const std::string& name, char what, double tonnes, const std::string& ore) {
    char t[160];
    const std::string of = ore.empty() ? "ore" : ore_name(ore);
    if (what == 'w') print(t, sizeof t, "%s lost %.*f t of %s on the way", clip(name, 40).c_str(), tonnes < 10, tonnes, of.c_str());
    else print(t, sizeof t, "%s %s %.*f t of %s", clip(name, 40).c_str(), what == 't' ? "tipped over and lost" : "dumped", tonnes < 10, tonnes, of.c_str());
    if (yes("spill messages")) ml->Toast(t);
}
// 'p' a spill, 'q' taken back. minutes 1: tipped over. A host before 1.4 takes ore lost on the way for a dump
void tell_host(char kind, const std::string& ore, double tonnes, char what, const char* more = "") {
    Act a;
    a.kind = kind; a.from = g_me; a.name = g_name; a.ore = ore; a.n = (int)std::lround(tonnes * 10); a.minutes = what == 't'; a.to = what == 'w' ? "way" : more;
    net_act(a, 0);
}
void take_back(Board& b, const std::string& id, char what, double tonnes) { if (take_spill_back(b, id, tonnes, what == 't', what == 'w')) changed(); }

// why nothing was counted, for whoever asks. At most twenty lines a minute
void refused(const Haul& h, const char* what, double lost, double full, const double* c, const char* why) {
    static ULONGLONG since;
    static int n;
    const ULONGLONG ms = GetTickCount64();
    if (ms - since > 60000) { if (n > 20) ml->Log(MOD, "%d more lines about spills left out", n - 20); since = ms; n = 0; }
    if (lost < 0.3 || ++n > 20) return;
    ml->Log(MOD, "%s: %.1f of %.1f t %s at %.0f, %.0f, not counted: %s", name_of_machine(h.machine).c_str(), lost, full, what, c[0], c[2], why);
}
void book(uintptr_t site, Board& b, Haul& h, char what, const double* n, double full, const double* c, const Pour* q, bool tell, ULONGLONG ms) {
    double lost = 0, value = 0;
    int most = -1;
    for (int m = 0; m < 64; m++) {
        if (!(n[m] > 0)) continue;
        lost += n[m]; value += worth(site, m, n[m]).value;
        if (most < 0 || n[m] > n[most]) most = m;
    }
    const Who w = who(site, h.driver);
    if (w.id.empty() || most < 0) { refused(h, called(what), lost, full, c, "its driver is not known"); return; }
    ml->Log(MOD, "%s: %.1f of %.1f t %s at %.0f, %.0f: counted for %s", name_of_machine(h.machine).c_str(), lost, full, called(what), c[0], c[2], w.name.c_str());
    const std::string ore = material_name(site, most);
    const int tick = at<int>(site, off::kTick);
    const bool handed = what == 't' && h.fell <= 0 && h.handed_at && ms - h.handed_at < kHanded;       // the game that moved it before may have told of the first part
    lost = std::round(lost * 10) / 10;                   // as the host will hear it, so that it can be taken back
    Heap* same = nullptr;                                // more of the same fall, when it is winched up: one tip-over
    if (what == 't' && h.fell > 0) {
        for (Heap& p : g_heaps) if (p.what == 't' && p.id == w.id && std::abs(p.tonnes - h.fell) < 0.06) same = &p;
        if (tell) tell_host('q', ore, h.fell, 't'); else take_back(b, w.id, 't', h.fell);
        lost += h.fell; value += h.fell_worth;
    }
    if (what == 't') { h.fell = lost; h.fell_worth = value; }
    if (tell) tell_host('p', ore, lost, what, handed ? "more" : "");
    else { if (!handed || !add_to_tip(b, w.id, value, lost, tick, 10800)) add_spill(b, w.id, w.name, value, lost, what == 't', tick, what == 'w'); changed(); }
    if (what != 't' || h.said <= 0 || lost > h.said * 1.3) { say(w.name, what, lost, ore); if (what == 't') h.said = lost; }
    if (!q || !q->all) return;                           // nothing was seen landing: no heap to watch
    if (same) { memcpy(same->n, q->n, sizeof same->n); same->all = q->all; same->tonnes = lost; same->until = ms + kHeapLife; return; }
    const double x = q->x / q->all, z = q->z / q->all;
    Heap p = {x, z, std::clamp(2 * std::sqrt(q->far2 / q->all), 3.0, 15.0) + 2, {}, q->all, 0, tick, lost, w.id, ore, what, tell, ms + kHeapLife};
    memcpy(p.n, q->n, sizeof p.n);
    p.fresh = std::any_of(q->picked.begin(), q->picked.end(), [&](const Spot& s) { return std::hypot(s.x - x, s.z - z) < p.r + 12; });    // the digger reaches it: what it digs there need not be this heap
    if (g_heaps.size() < 40) g_heaps.push_back(p);       // full: that one is not given back
}
double sum_of(const double* v) { double s = 0; for (int m = 0; m < 64; m++) s += v[m]; return s; }
void look_beside(Haul& h) { h.beside.clear(); for (const Haul& o : g_hauls) h.beside.push_back({o.machine, o.sim, sum_of(o.held)}); }
// what loads beside it grew since it fell, without being seen to take grains from another
double grown(const Haul& h, const double* c) {
    double rose = 0;
    for (size_t k = 0; k < g_hauls.size() && k < h.beside.size(); k++) {
        const Haul& o = g_hauls[k];
        const Beside& was = h.beside[k];
        if (&o == &h || !o.machine || o.machine != was.machine || o.sim != was.sim || o.station || flat(o.at[0], o.at[2], c) > kReach) continue;
        if (const double d = sum_of(o.held) - was.held; d > 0.3) rose += d;
    }
    return rose;
}
// it lies on its side, or did a moment ago: by what is missing. True when that is settled
bool judge_tip(uintptr_t site, Board& b, Haul& h, bool tell, ULONGLONG ms, bool last) {
    const Pour& q = h.pour;
    const double* c = h.over_at;
    const bool plant = at_plant(site, h.machine, c);     // some may have gone into it: only what is seen on the ground
    double n[64] = {}, all[64] = {}, lost = 0, missing = 0;
    for (int m = 0; m < 64; m++) missing += std::max(0.0, h.before[m] - h.held[m]);
    const double part = plant || missing <= 0 ? 0 : std::max(0.0, 1 - grown(h, c) / missing);
    for (int m = 0; m < 64; m++) {
        if (!g_ore[m]) continue;
        const double ground = q.n[m] ? tonnes_of(site, m, q.n[m]) : 0;
        n[m] = std::max(ground, (h.before[m] - h.held[m]) * part);
        n[m] = std::max(0.0, n[m] - h.booked[m]);        // what was in the air last time has landed since: not twice
        lost += n[m]; all[m] = h.booked[m] + n[m];
    }
    if (lost < kTip) { if (last) refused(h, "lost on its side", lost, h.over_t, c, "too little"); return false; }
    const char* why = nullptr;
    if (!h.known) why = "nobody drove it for ten minutes";
    else if (tell && h.driver != g_mine) why = "it lay there already when this player took it over";
    else if (h.filling) why = "it was being loaded";
    else if (excused(site, {}, c)) why = "at a selling point";
    if (why) refused(h, "lost on its side", lost, h.over_t, c, why);
    else book(site, b, h, 't', n, h.over_t, c, &q, tell, ms);
    memcpy(h.booked, all, sizeof h.booked);
    h.moved_at = ms;
    return true;
}
// ore on the ground from one that stands
void judge(uintptr_t site, Board& b, Haul& h, bool tell, ULONGLONG ms) {
    const Pour& q = h.pour;
    double n[64] = {}, lost = 0;
    for (int m = 0; m < 64; m++) if (q.n[m]) lost += n[m] = tonnes_of(site, m, q.n[m]);
    const double c[3] = {q.x / q.all, 0, q.z / q.all};
    const bool raised = h.raised_at && h.raised_at + 5000 > q.began, most = lost >= q.full * kBack;
    const char what = raised || most ? 'd' : 'w';        // a bed that stays down does not dump
    const char* why = nullptr;
    if (h.given >= q.all && h.given_at + 2000 > q.began) why = "most went into something";
    else if (h.driver < 0 || q.began > h.driver_at + kLeft) why = "nobody drove it";
    else if (h.jumped_at && q.began + 1000 >= h.jumped_at && q.began < h.jumped_at + 5000) why = "it was put back on its place";
    else if (!(why = excused(site, q.picked, c)) && at_plant(site, h.machine, c)) why = "at a plant";
    if (!why && what == 'd' && lost < counts_from(q.full)) why = "too little";
    if (!why && what == 'w') {
        for (const Heap& p : g_heaps) if (p.what == 'd' && flat(p.x, p.z, c) < kReach) why = "the rest of a dump";
        if (!why) {
            double sum = 0;
            for (int m = 0; m < 64; m++) sum += h.way[m] += n[m];
            if (sum < std::max(kWayLeast, std::min(q.full * kWayPart, kWayMuch))) { refused(h, "over the edge", lost, q.full, c, "too little so far, added up until it is loaded again"); return; }
            book(site, b, h, 'w', h.way, q.full, c, sum < lost + 0.05 ? &q : nullptr, tell, ms);       // from several places: no one heap to watch
            memset(h.way, 0, sizeof h.way);
            return;
        }
    }
    // a second load on the same heap: they are stocking it
    if (!why)
        for (Heap& p : g_heaps) {
            if (p.what != 'd' || flat(p.x, p.z, c) > kReach) continue;
            if (!p.pile) { if (p.told) tell_host('q', p.ore, p.tonnes, 'd'); else take_back(b, p.id, 'd', p.tonnes); }
            p.pile = true; p.until = ms + kHeapLife;
            why = "a stockpile";
            if (g_heaps.size() < 40) { Heap next = {c[0], c[2], 0, {}, 1, 0, 0, 0, "", "", 'd', tell, ms + kHeapLife, true}; g_heaps.push_back(next); }      // piles in a row: the next one is measured from here
            break;
        }
    if (why) refused(h, "on the ground", lost, q.full, c, why);
    else book(site, b, h, 'd', n, q.full, c, &q, tell, ms);
}
// a heap that was loaded again was a stockpile, not a loss. A truck that fell over fell over: it stays, but its ore is not lost
void heaps(Board& b, ULONGLONG ms) {
    for (size_t i = 0; i < g_heaps.size(); i++) {
        Heap& h = g_heaps[i];
        const bool back = !h.fresh && h.back >= h.all * kBack;
        if (!back && ms < h.until) continue;
        if (back && !h.pile) {
            ml->Log(MOD, "%.1f t at %.0f, %.0f were picked up again: %s", h.tonnes, h.x, h.z, h.what == 't' ? "the tip-over stays, its ore is not lost" : "not a spill");
            if (h.what != 't') { if (h.told) tell_host('q', h.ore, h.tonnes, h.what); else take_back(b, h.id, h.what, h.tonnes); }
            else {
                if (!h.told) { if (tip_ore_back(b, h.id, h.tonnes)) changed(); }
                else if (net_host_speaks() >= 3) tell_host('q', h.ore, h.tonnes, 't', "ore");       // an older host would take the whole tip-over back
                for (Haul& o : g_hauls) if (std::abs(o.fell - h.tonnes) < 0.06) o.fell = o.fell_worth = o.said = 0;
            }
        }
        g_heaps.erase(g_heaps.begin() + i);
        for (int8_t& g : g_heap) if (g == (int)i) g = -1; else if (g > (int)i) g--;
        i--;
    }
}
// another player's machine whose own game says nothing. Its bed empties here also while the ore only rolls about in it, so
// it must still be missing ten seconds later, whether it was set upright meanwhile or not. Dumps are not judged: from here
// a dump looks like a delivery
void from_afar(uintptr_t site, Board& b, Haul& h, double top, bool side, bool jumped, bool now, ULONGLONG ms) {
    if (h.sold) { h.gone_at = 0; h.over = 0; h.down = true; h.past.clear(); return; }
    if (jumped && !h.gone_at) { h.over = 0; return; }
    if (side && !h.over) {
        h.over = ms; h.over_t = top; memcpy(h.over_at, h.at, sizeof h.over_at); look_beside(h);
        memcpy(h.before, h.held, sizeof h.before);
        for (const Seen& l : h.past) if (l.tonnes >= top - 0.01) memcpy(h.before, l.held, sizeof h.before);
    }
    double lost = 0, n[64];
    for (int m = 0; m < 64; m++) lost += n[m] = std::max(0.0, h.before[m] - h.held[m]);
    if (!h.gone_at) {
        if (h.over && !h.down && lost >= kFar) { h.gone_at = ms; h.down = true; }
        else if (!side) { h.over = 0; h.down = false; }
        if (!h.gone_at) return;
    }
    if (!now && !jumped && ms - h.gone_at < 10000) return;
    const bool early = jumped && ms - h.gone_at < 2000;  // moved away at once: it may only have rolled about
    h.gone_at = 0;
    const char* why = nullptr;
    if (lost < kFar) why = "it only rolled about";
    else if (early) why = "it was put back on its place at once";
    else if (h.driver < 0) why = "nobody drove it";
    else if (h.filled_at && h.over - h.filled_at < kFilling && !h.picked.empty() && flat(h.picked.back().x, h.picked.back().z, h.over_at) < g_grace) why = "it was being loaded";
    else if (excused(site, {}, h.over_at)) why = "at a selling point";
    if (!why && grown(h, h.over_at) > 1) why = "it went into another load";
    if (why) refused(h, "lost on its side", std::max(lost, 0.3), h.over_t, h.over_at, why);
    else book(site, b, h, 't', n, h.over_t, h.over_at, nullptr, false, ms);
    h.fell = h.fell_worth = h.said = 0;
}
}  // namespace

void spill_start() {
    forget_grains();
    int in = ml->HookCall(MOD, rva::kHarvestCall, rva::kHarvest, (void*)&on_harvest, (void**)&g_harvest);
    in += ml->HookCall(MOD, rva::kLandCalls[0], rva::kRemoveGrain, (void*)&on_land<0>, (void**)&g_remove[0]);
    in += ml->HookCall(MOD, rva::kLandCalls[1], rva::kRemoveGrain, (void*)&on_land<1>, (void**)&g_remove[1]);
    in += ml->HookCall(MOD, rva::kPourCall, rva::kSpawnGrain, (void*)&on_pour, (void**)&g_spawn);
    g_in = in == 4;
    if (!g_in) ml->Log(MOD, "%d of 4 grain hooks in: spills are not counted", in);
}
void spill_drop() { g_hauls.clear(); g_heaps.clear(); g_at = 0; g_watching = false; }
void spill_sold(int load) { if (load >= 0 && load < (int)g_hauls.size()) g_hauls[load].sold = true; }

// does this game count its own player's spills? Else a host must judge from what it sees
bool spill_counts() { return g_in && !g_broken; }

// on the host: a guest's mod saw its own player lose a load ('p'), or load it again ('q')
void spill_heard(const Act& a) {
    Board* b = current();
    if (!b || !g_at || b->kind == Kind::Host || a.from.empty() || a.n < (int)(kTip * 10) || a.n > 5000 || a.minutes < 0 || a.minutes > 1) return;
    const double tonnes = a.n / 10.0;
    const char what = a.minutes ? 't' : a.to == "way" ? 'w' : 'd';
    if (a.kind == 'q') { if (what == 't' && a.to == "ore") { if (tip_ore_back(*b, a.from, tonnes)) changed(); } else take_back(*b, a.from, what, tonnes); return; }
    static std::map<std::string, std::pair<ULONGLONG, int>> said;
    auto& [since, n] = said[a.from];
    if (GetTickCount64() - since > 10000) { since = GetTickCount64(); n = 0; }
    if (++n > 3) return;                                 // a truck and its trailer are two
    ml->Log(MOD, "%s's game tells: %.1f t of %s %s", a.name.c_str(), tonnes, a.ore.c_str(), called(what));
    const List mats = at<List>(g_at, off::kMaterials);
    for (uint64_t m = 0; m < mats.n && m < 64; m++) {
        if (!g_ore[m] || material_name(g_at, m) != a.ore) continue;
        const int tick = at<int>(g_at, off::kTick);
        const double value = worth(g_at, m, tonnes).value;
        if (what != 't' || a.to != "more" || !add_to_tip(*b, a.from, value, tonnes, tick, 10800)) add_spill(*b, a.from, a.name, value, tonnes, what == 't', tick, what == 'w');
        changed();
        say(a.name, what, tonnes, a.ore);
        return;
    }
}

static void spill_look(uintptr_t site, Board& b, ULONGLONG ms, int me, bool online) {
    if (!g_in || g_broken || at<uint8_t>(site, off::kResim)) return;
    g_mine = me;
    const bool tell = b.kind == Kind::Host;              // the host keeps the board: it hears of this player's own spills
    const List loads = at<List>(site, off::kLoads), machines = at<List>(site, off::kMachines), sims = at<List>(site, off::kSimulators), trucks = at<List>(site, off::kTrucks), mats = at<List>(site, off::kMaterials);
    static ULONGLONG read_at;
    if (ms >= read_at) {
        read_at = ms + 2000;
        char t[24] = "", *end;
        ml->Setting(MOD, "loading area", t, sizeof t);
        for (char& c : t) if (c == ',') c = '.';
        const double v = to_double(t, &end);
        g_grace = end == t || !std::isfinite(v) ? 12 : std::clamp(v, 0.0, 200.0);
    }
    if (!loads.p || loads.n > 4096 || machines.n > 4096 || mats.n > 64) { spill_drop(); return; }
    if (g_at == site) g_hauls.resize((size_t)loads.n);   // one was delivered or taken away: the others go on
    else {
        g_heaps.clear();
        g_at = site;
        g_hauls.assign((size_t)loads.n, {});
        forget_grains();
        for (uint64_t m = 0; m < 64; m++) g_ore[m] = m < mats.n && at<float>(mats.p + m * off::kMaterialSize, off::kPrice) >= 100;     // soil and gravel may be tipped anywhere
    }
    std::map<uintptr_t, int> index;
    for (uint64_t i = 0; i < machines.n; i++) if (const uintptr_t m = at<uintptr_t>(machines.p + i * 8)) index[m] = (int)i;
    const long long walker = at<long long>(site, off::kWalkers) + me;
    const uintptr_t mine = ml->Controlled(site);
    double my_place[3] = {};
    const bool seated = mine && index.count(mine) && index[mine] != walker && place(mine, my_place);
    auto machine_of = (uintptr_t (*)(uintptr_t, int))(base() + rva::kLoadMachine);
    bool loaded = false;
    for (int k = 0; k < (int)loads.n; k++) {
        const uintptr_t load = load_at(loads, k), m = machine_of(site, k);
        Haul& h = g_hauls[k];
        const auto i = index.find(m);
        const int sim = i == index.end() ? -1 : !online ? me : (uint64_t)i->second < sims.n ? at<int>(sims.p + (uint64_t)i->second * 4) : -1;
        const double* p = &at<double>(load, off::kLoadPos);
        const bool was_own = h.sim < 0 || h.sim == me, own = sim < 0 || sim == me;
        // it changes hands, is sold or is gone: finish what was seen until then, with the numbers of the last look
        if (h.machine && (h.machine != m || h.sim != sim || h.sold)) {
            if (was_own) {
                if (h.over) judge_tip(site, b, h, tell, ms, true);
                else if (Pour& q = h.pour; q.began) {
                    double top = h.tonnes;
                    for (const Seen& l : h.past) top = std::max(top, l.tonnes);
                    if (q.full == 0) { q.full = top; q.picked = h.picked; }
                    if (q.full > 0) judge(site, b, h, tell, ms);
                }
            } else if (h.gone_at && !tell && !net_counts(h.sim)) { const bool sold = h.sold; h.sold = false; from_afar(site, b, h, 0, true, false, true, ms); h.sold = sold; }
            h.pour = {}; h.past.clear(); h.over = h.gone_at = 0; h.down = false;
        }
        if (h.machine != m) {
            h = {}; h.machine = m; h.sim = sim;
            if (i != index.end()) {
                const std::string name = name_of_machine(m);
                h.hauler = hauls(name, sells(m, k));
                h.tool = !h.hauler && !is_plant(name);
            }
        } else if (h.sim != sim) { h.sim = sim; h.handed_at = ms; }        // who drove it and where it was loaded still holds
        h.index = i == index.end() ? -1 : i->second;
        h.station = h.index < 0 || (uint64_t)h.index == at<uint64_t>(site, off::kFeeder);
        for (uint64_t t = 0; t < trucks.n && t < 64; t++) h.station |= at<int>(trucks.p + t * off::kTruckSize, off::kTruckLoad) == k;
        if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) { h.past.clear(); h.pour = {}; continue; }
        const bool jumped = !h.past.empty() && flat(p[0], p[2], h.at) > kJump;
        if (jumped) h.jumped_at = ms;
        memcpy(h.at, p, sizeof h.at);
        if (h.station) { h.past.clear(); continue; }
        double tonnes = 0, now[64];
        if (own || !tell) {
            tonnes = ore_in(site, k, own, now);
            h.tonnes = tonnes;
            for (int m2 = 0; m2 < 64; m2++) h.held[m2] = g_ore[m2] ? now[m2] + (h.net[m2] ? tonnes_of(site, m2, (double)h.net[m2]) : 0) : 0;
        }
        if (h.sold) { h.sold = false; h.mark = tonnes; memset(h.way, 0, sizeof h.way); }
        if (h.hauler || h.tool) {
            if (jumped && !h.over && !h.gone_at) h.past.clear();        // whatever it held on the other side does not compare
            double top = 0, high = p[1];
            for (const Seen& l : h.past) { top = std::max(top, l.tonnes); high = std::max(high, l.y); }
            Pour& q = h.pour;
            const Stand s = tonnes >= 0.3 || top >= 0.3 || q.began || h.over || h.gone_at || (tell && !own) ? stand(site, m, h.index, load, h.hauler, h.over != 0, h.level) : Stand{};
            const bool side = s.side || (own && high - p[1] > 20);       // off a cliff, or off the map
            if (s.raised) h.raised_at = ms;
            // who drives it, or drove it last: people jump out. Whoever pulls it up did not tip it over
            int driver = -1;
            if (!own) driver = sim;
            else if (seated && (m == mine || flat(p[0], p[2], my_place) < 12)) driver = me;
            if (driver >= 0 && ((!side && !h.over) || h.driver < 0)) { h.driver = driver; h.driver_at = ms; }
            if (!own && tell) continue;                  // that player's own game sees to it
            if (!h.named && tonnes >= 1) { h.named = true; ml->Log(MOD, "%s carries ore: %s", name_of_machine(m).c_str(), h.hauler ? "spills are looked for" : "no bed that sells, only tip-overs are looked for"); }
            // where it was loaded; already loaded when first seen counts as loaded there, but not as being loaded
            const bool found = !h.met || h.past.empty();
            const bool more = !h.over && (found ? tonnes > h.mark + 0.5 : tonnes > top + kLoaded || tonnes > h.mark + 0.5);       // or slowly, by a conveyor
            if (more) {
                if (!found && !side) h.filled_at = ms;
                if (h.mark < 0.3) memset(h.way, 0, sizeof h.way);
                h.mark = tonnes; if (!side) h.fell = h.fell_worth = h.said = 0;
            } else if (tonnes < 0.3) h.mark = 0;
            if (more && q.began && !side) { q.picked.push_back({p[0], p[2]}); q.full = std::max(q.full, tonnes); }     // a little rolls off while it is loaded
            if (more && !side && !h.gone_at && !(found && !h.picked.empty())) {
                std::erase_if(h.picked, [&](const Spot& o) { return flat(o.x, o.z, p) < 3; });        // the last one stands for now
                h.picked.push_back({p[0], p[2]});
                if (h.picked.size() > 40) h.picked.erase(h.picked.begin());
            }
            h.met = true;
            if (!own) { if (!net_counts(sim)) from_afar(site, b, h, std::max(top, tonnes), side, jumped, false, ms); }
            else {
                loaded |= tonnes >= 1 || q.began || h.over;
                if (at<uint8_t>(load, off::kLoadAwake)) g_busy = ms;
                if (side && !h.over && (top >= 0.3 || tonnes >= 0.3)) {
                    memcpy(h.before, h.held, sizeof h.before);
                    h.over_t = tonnes;
                    const bool dumping = q.began && q.began + 5000 < ms;       // that was before it fell
                    if (dumping) { if (q.full == 0) { q.full = std::max(top, tonnes); q.picked = h.picked; } judge(site, b, h, tell, ms); q = {}; }
                    else for (const Seen& l : h.past) if (l.tonnes > h.over_t) { h.over_t = l.tonnes; memcpy(h.before, l.held, sizeof h.before); }
                    h.over = h.moved_at = ms; h.gone = 0;
                    memcpy(h.over_at, h.at, sizeof h.over_at);
                    look_beside(h);
                    memset(h.booked, 0, sizeof h.booked);
                    h.known = h.driver >= 0 && ms - h.driver_at <= kParked;
                    h.filling = h.filled_at && ms - h.filled_at < kFilling && !h.picked.empty() && flat(h.picked.back().x, h.picked.back().z, h.over_at) < g_grace;
                    ml->Log(MOD, "%s is on its side or falling with %.1f t at %.0f, %.0f, driver %d", name_of_machine(m).c_str(), h.over_t, p[0], p[2], h.driver);
                }
                if (h.over) {
                    if (side) h.upright_at = ms;
                    double gone = 0;
                    for (int m2 = 0; m2 < 64; m2++) gone += std::max(0.0, h.before[m2] - h.held[m2]);
                    if (std::abs(gone - h.gone) > 0.05) { h.gone = gone; h.moved_at = ms; }
                    const bool quiet = ms - h.moved_at > kTipQuiet && ms - q.last > kTipQuiet, up = ms - h.upright_at > 5000;
                    if (quiet || ms - h.over > kTipLongest) {
                        const bool done = (h.gone >= kTip || q.all) && judge_tip(site, b, h, tell, ms, up && quiet);
                        if (done && !up) h.over = ms;
                    }
                    if (up && quiet) { h.over = 0; q = {}; h.mark = tonnes; h.past.clear(); }
                } else if (h.tool) q = {};
                else {
                    if (q.began && q.full == 0) { q.full = std::max(top, tonnes); q.picked = h.picked; }
                    if (q.began && (ms - q.last > (tonnes < 0.3 ? kQuiet : kPortions) || ms - q.began > kLongest)) { if (q.full > 0) judge(site, b, h, tell, ms); q = {}; h.mark = tonnes; }
                }
            }
            if (tonnes >= 0.3 || q.began || h.gone_at || h.over) h.loaded_at = ms;
            else if (ms - h.loaded_at > 10000) h.picked.clear();          // not at once: the last of it may still be in the air
        }
        Seen l;
        l.y = p[1]; l.tonnes = tonnes; memcpy(l.held, h.held, sizeof l.held);
        h.past.push_back(l);
        if (h.past.size() > 16) h.past.pop_front();
    }
    heaps(b, ms);
    static ULONGLONG loaded_at;
    if (loaded) loaded_at = ms;
    const bool watch = ms - loaded_at < 15000 || !g_heaps.empty();      // the last of it may still be in the air
    if (watch && !g_watching) forget_grains();           // the numbers were not followed meanwhile
    g_watching = watch;
}
void spill_tick(uintptr_t site, Board& b, ULONGLONG ms, int me, bool online) {
    __try { spill_look(site, b, ms, me, online); } __except (EXCEPTION_EXECUTE_HANDLER) { broke("the look at the loads", GetExceptionCode()); }
}
}  // namespace mm
