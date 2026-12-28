// Money Matters: loads that never arrive. The game itself lays every loose grain that comes to rest outside a load onto the
// ground, one call each. The grains are followed from the load they lay in to that call, so what is counted is ore on the
// ground and whose bed it came out of. What ends in a hopper, another bed, a plant or a sale never gets there. The hooks
// only look. A game moves only its own player's loads: a guest's mod tells the host; a guest without it is judged from what
// can be seen of a machine lying on its side, and only that.
#include "mm.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>

namespace mm {
namespace {
constexpr double kGrain = 0.00125;                       // m3, every grain
constexpr double kLoaded = 0.2, kLeast = 2, kPart = 0.2, kMuch = 5, kBack = 0.7;       // tonnes; parts of the load and of the heap
constexpr double kPlant = 30, kReach = 15, kJump = 15;   // metres
constexpr ULONGLONG kQuiet = 4000, kPortions = 15000, kLongest = 180000, kHeapLife = 1200000;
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
struct Haul {
    uintptr_t machine = 0;
    int index = -1, sim = -1, driver = -1;
    ULONGLONG driver_at = 0, tipped_at = 0, given_at = 0, loaded_at = 0, jumped_at = 0;
    bool station = false, hauler = false, sold = false, down = false;
    double fell = 0, fell_worth = 0;                     // what its last fall lost, until it is loaded again
    double at[3] = {}, tonnes = 0, mark = 0;             // mark: what it held when it was last seen being loaded
    uint32_t given = 0;                                  // grains that went from it into another load
    std::deque<double> past;                             // the last 4 s
    std::vector<Spot> picked;                            // where it was loaded
    Pour pour;
    ULONGLONG gone_at = 0; double before = 0; Ores ores; // another player's, on its side
};
struct Lip { float lo[3], hi[3]; int left = 0; };        // where a bed is pouring over its edge right now
struct Heap { double x, z, r; uint32_t n[64], all, back; int tick; double tonnes; std::string id, ore; bool tipped, told; ULONGLONG until; bool pile = false, fresh = false; };      // pile: a second load came to it, so nobody lost it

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
    int best = -1;
    double d1 = 15, d2 = 1e9;
    for (int k = 0; k < (int)g_hauls.size() && k < (int)loads.n && k <= kDirect; k++) {
        const uintptr_t l = load_at(loads, k);
        if (!at<uint8_t>(l, off::kLoadAwake)) continue;
        const double* c = &at<double>(l, off::kLoadPos);
        const double d = std::sqrt((c[0] - p[0]) * (c[0] - p[0]) + (c[1] - p[1]) * (c[1] - p[1]) + (c[2] - p[2]) * (c[2] - p[2]));
        if (d < d1) { d2 = best < 0 ? 1e9 : d1; d1 = d; best = k; } else d2 = std::min(d2, d);
    }
    if (best < 0 || d2 < d1 + 2) return;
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
Ores ore_in(uintptr_t site, int k, bool own, double* tonnes) {
    struct { double* m3; uint64_t n, cap; } v = {};
    const List mats = at<List>(site, off::kMaterials);
    const uintptr_t load = load_at(at<List>(site, off::kLoads), k);
    if (own) ((void* (*)(void*, uintptr_t, int))(base() + rva::kLoadVolumes))(&v, site, k);
    Ores o;
    *tonnes = 0;
    for (uint64_t m = 0; m < mats.n && m < 64; m++) {
        if (!g_ore[m]) continue;
        const double m3 = own ? (m < v.n ? v.m3[m] : 0) : ((double (*)(uintptr_t, int))(base() + rva::kColumnVolume))(load + off::kLoadBed, (int)m);
        if (!(m3 > 0.001) || m3 > 1e5) continue;
        const double t = m3 * at<float>(mats.p + m * off::kMaterialSize, off::kDensity) / 1000;
        *tonnes += t;
        if (own) continue;                               // its ores are counted grain by grain
        if (const std::string n = material_name(site, m); !n.empty()) o[n] = worth(site, m, t);
    }
    if (v.m3) ((void (*)(void*))(base() + rva::kFree))(v.m3);
    return o;
}
// the game's own word first (it lists what has fallen over, for "back on its wheels"), else how the machine stands.
// The bed is never asked: a raised one leans too
bool on_side(uintptr_t site, uintptr_t machine, int index) {
    const List fallen = at<List>(site, off::kFallen);
    if (fallen.p && index >= 0 && (uint64_t)index < fallen.n && at<uint8_t>(fallen.p + index)) return true;
    alignas(32) float o[24] = {};
    (*(void* (***)(void*, uintptr_t))machine)[off::kPoseSlot / 8](o, machine);
    return o[5] < 0.5f;                                  // one that never tells says 1: upright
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
void say(const std::string& name, bool tipped, double tonnes, const std::string& ore) {
    char t[160];
    snprintf(t, sizeof t, "%s %s %.0f t of %s", clip(name, 40).c_str(), tipped ? "tipped over and lost" : "dumped", tonnes, ore.empty() ? "ore" : ore_name(ore).c_str());
    if (yes("spill messages")) ml->Toast(t);
}
void take_back(Board& b, const std::string& id, bool tipped, double tonnes) {
    for (size_t i = b.spills.size(); i-- > 0;) {
        const Spill s = b.spills[i];
        if (s.id != id || s.tipped != tipped || std::abs(s.tonnes - tonnes) > 0.06) continue;
        for (Row& r : b.rows) {
            if (r.id != id) continue;
            int& n = tipped ? r.tips : r.dumps;
            n = std::max(0, n - 1); r.lost = std::max(0.0, r.lost - s.tonnes); r.lost_worth = std::max(0.0, r.lost_worth - s.worth);
        }
        b.spills.erase(b.spills.begin() + i);
        changed();
        return;
    }
}
void tell_host(char kind, const std::string& ore, double tonnes, bool tipped) {
    Act a;
    a.kind = kind; a.from = g_me; a.name = g_name; a.ore = ore; a.n = (int)std::lround(tonnes * 10); a.minutes = tipped;
    net_act(a, 0);
}

void judge(uintptr_t site, Board& b, Haul& h, bool tell, ULONGLONG ms) {
    const Pour& q = h.pour;
    double lost = 0, value = 0, most_t = 0;
    int most = -1;
    for (int m = 0; m < 64; m++) {
        if (!q.n[m]) continue;
        const Amount a = worth(site, m, tonnes_of(site, m, q.n[m]));
        lost += a.tonnes; value += a.value;
        if (a.tonnes > most_t) { most_t = a.tonnes; most = m; }
    }
    const double c[3] = {q.x / q.all, 0, q.z / q.all};
    const bool tipped = h.tipped_at && h.tipped_at + 5000 > q.began;
    const char* why = nullptr;
    if (lost < counts_from(q.full)) why = "too little";
    else if (h.given >= q.all && h.given_at + 2000 > q.began) why = "most went into something";
    else if (h.driver < 0) why = "nobody drove it";
    else if (!tipped && h.jumped_at && q.began + 1000 >= h.jumped_at && q.began < h.jumped_at + 5000) why = "it was put back on its place";
    else if (!(why = excused(site, q.picked, c)) && !tipped && at_plant(site, h.machine, c)) why = "at a plant";
    // a second load on the same heap: they are stocking it
    if (!why && !tipped)
        for (Heap& p : g_heaps) {
            if (p.tipped || flat(p.x, p.z, c) > kReach) continue;
            if (!p.pile) { if (p.told) tell_host('q', p.ore, p.tonnes, false); else take_back(b, p.id, false, p.tonnes); }
            p.pile = true; p.until = ms + kHeapLife;
            why = "a stockpile";
            if (g_heaps.size() < 40) { Heap next = {c[0], c[2], 0, {}, 1, 0, 0, 0, "", "", false, tell, ms + kHeapLife, true}; g_heaps.push_back(next); }      // piles in a row: the next one is measured from here
            break;
        }
    if (lost >= 1) ml->Log(MOD, "%s: %.1f of %.1f t on the ground at %.0f, %.0f%s: %s", name_of_machine(h.machine).c_str(), lost, q.full, c[0], c[2], tipped ? ", on its side" : "", why ? why : "a spill");
    if (why) return;
    const Who w = who(site, h.driver);
    const std::string ore = most < 0 ? "" : material_name(site, most);
    const int tick = at<int>(site, off::kTick);
    lost = std::round(lost * 10) / 10;                   // as the host will hear it, so that it can be taken back
    Heap* same = nullptr;                                // more of the same fall, when it is winched up: one tip-over
    if (tipped && h.fell > 0) {
        for (Heap& p : g_heaps) if (p.tipped && p.id == w.id && std::abs(p.tonnes - h.fell) < 0.06) same = &p;
        if (tell) tell_host('q', ore, h.fell, true); else take_back(b, w.id, true, h.fell);
        lost += h.fell; value += h.fell_worth;
    }
    if (tipped) { h.fell = lost; h.fell_worth = value; }
    if (tell) tell_host('p', ore, lost, tipped);
    else { add_spill(b, w.id, w.name, value, lost, tipped, tick); changed(); }
    say(w.name, tipped, lost, ore);
    if (same) { for (int m = 0; m < 64; m++) same->n[m] += q.n[m]; same->all += q.all; same->tonnes = lost; same->until = ms + kHeapLife; return; }
    Heap p = {c[0], c[2], std::clamp(2 * std::sqrt(q.far2 / q.all), 3.0, 15.0) + 2, {}, q.all, 0, tick, lost, w.id, ore, tipped, tell, ms + kHeapLife};
    memcpy(p.n, q.n, sizeof p.n);
    p.fresh = std::any_of(q.picked.begin(), q.picked.end(), [&](const Spot& s) { return flat(s.x, s.z, c) < p.r + 12; });    // the digger reaches it: what it digs there need not be this heap
    if (g_heaps.size() < 40) g_heaps.push_back(p);       // full: that one is not given back
}
// a heap that was loaded again was a stockpile, not a loss. A truck that fell over fell over, whatever becomes of the ore
void heaps(Board& b, ULONGLONG ms) {
    for (size_t i = 0; i < g_heaps.size(); i++) {
        Heap& h = g_heaps[i];
        const bool back = !h.fresh && !h.tipped && h.back >= h.all * kBack;
        if (!back && ms < h.until) continue;
        if (back && !h.pile) {
            ml->Log(MOD, "%.1f t at %.0f, %.0f were picked up again: not a spill", h.tonnes, h.x, h.z);
            if (h.told) tell_host('q', h.ore, h.tonnes, h.tipped); else take_back(b, h.id, h.tipped, h.tonnes);
        }
        g_heaps.erase(g_heaps.begin() + i);
        for (int8_t& g : g_heap) if (g == (int)i) g = -1; else if (g > (int)i) g--;
        i--;
    }
}
// another player's machine whose own game says nothing. Its bed empties here also while the ore only rolls about in it, so
// it must still be missing ten seconds later. Dumps are not judged: from here a dump looks like a delivery
void from_afar(uintptr_t site, Board& b, Haul& h, int k, double tonnes, Ores ores, bool side, bool jumped, ULONGLONG ms) {
    if (jumped || h.sold) { h.gone_at = 0; h.past.clear(); h.sold = false; }
    const double top = h.past.empty() ? 0 : *std::max_element(h.past.begin(), h.past.end());
    if (!side) { h.down = false; h.gone_at = 0; }
    if (!h.gone_at) {
        if (tonnes >= top - 0.05) h.ores = std::move(ores);
        if (side && !h.down && top - tonnes >= counts_from(top)) { h.gone_at = ms; h.before = top; h.down = true; }
        return;
    }
    if (ms - h.gone_at < 10000) return;
    h.gone_at = 0;
    const double lost = h.before - tonnes;
    if (lost < counts_from(h.before) || h.driver < 0 || excused(site, h.picked, h.at)) return;
    for (int o = 0; o < (int)g_hauls.size(); o++)        // may have been tipped into it
        if (o != k && !g_hauls[o].past.empty() && g_hauls[o].tonnes > g_hauls[o].past.front() + 1 && flat(g_hauls[o].at[0], g_hauls[o].at[2], h.at) < kReach) return;
    double value = 0;
    std::string most;
    for (auto& [m, a] : h.ores) { value += a.value; if (most.empty() || a.tonnes > h.ores[most].tonnes) most = m; }
    const Who w = who(site, h.driver);
    add_spill(b, w.id, w.name, value * lost / h.before, lost, true, at<int>(site, off::kTick));
    changed();
    say(w.name, true, lost, most);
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

// on the host: a guest's mod saw its own player lose a load ('p'), or load it again ('q')
void spill_heard(const Act& a) {
    Board* b = current();
    if (!b || !g_at || b->kind == Kind::Host || a.from.empty() || a.n < (int)(kLeast * 10) || a.n > 5000 || a.minutes < 0 || a.minutes > 1) return;
    const double tonnes = a.n / 10.0;
    if (a.kind == 'q') { take_back(*b, a.from, a.minutes == 1, tonnes); return; }
    static std::map<std::string, std::pair<ULONGLONG, int>> said;
    auto& [since, n] = said[a.from];
    if (GetTickCount64() - since > 10000) { since = GetTickCount64(); n = 0; }
    if (++n > 3) return;                                 // a truck and its trailer are two
    ml->Log(MOD, "%s's game tells: %.1f t of %s %s", a.name.c_str(), tonnes, a.ore.c_str(), a.minutes ? "tipped over" : "dumped");
    const List mats = at<List>(g_at, off::kMaterials);
    for (uint64_t m = 0; m < mats.n && m < 64; m++) {
        if (!g_ore[m] || material_name(g_at, m) != a.ore) continue;
        add_spill(*b, a.from, a.name, worth(g_at, m, tonnes).value, tonnes, a.minutes == 1, at<int>(g_at, off::kTick));
        changed();
        say(a.name, a.minutes == 1, tonnes, a.ore);
        return;
    }
}

static void spill_look(uintptr_t site, Board& b, ULONGLONG ms, int me, bool online) {
    if (!g_in || g_broken || at<uint8_t>(site, off::kResim)) return;
    const bool tell = b.kind == Kind::Host;              // the host keeps the board: it hears of this player's own spills
    const List loads = at<List>(site, off::kLoads), machines = at<List>(site, off::kMachines), sims = at<List>(site, off::kSimulators), trucks = at<List>(site, off::kTrucks), mats = at<List>(site, off::kMaterials);
    static ULONGLONG read_at;
    if (ms >= read_at) {
        read_at = ms + 2000;
        char t[24] = "", *end;
        ml->Setting(MOD, "loading area", t, sizeof t);
        for (char& c : t) if (c == ',') c = '.';
        const double v = strtod(t, &end);
        g_grace = end == t || !std::isfinite(v) ? 12 : std::clamp(v, 0.0, 200.0);
    }
    if (!loads.p || loads.n > 4096 || machines.n > 4096 || mats.n > 64) { spill_drop(); return; }
    if (g_at == site && g_hauls.size() < loads.n) g_hauls.resize((size_t)loads.n);     // one was delivered: the others go on
    if (g_at != site || g_hauls.size() != loads.n) {
        if (g_at != site) g_heaps.clear();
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
        if (h.machine == m && h.sim != sim) {                // its driver got out or in: another game moves it from here on. Finish what this one saw
            Pour& q = h.pour;
            if ((h.sim < 0 || h.sim == me) && q.began) {
                if (q.full == 0) { q.full = std::max(h.tonnes, h.past.empty() ? 0 : *std::max_element(h.past.begin(), h.past.end())); q.picked = h.picked; }
                if (q.full > 0) judge(site, b, h, tell, ms);
            } else if (h.sim >= 0 && h.sim != me && h.gone_at && !tell && !net_counts(h.sim)) {
                double left = 0;
                Ores o = ore_in(site, k, false, &left);
                h.gone_at = ms - 10000;
                from_afar(site, b, h, k, left, std::move(o), true, false, ms);
            }
        }
        if (h.machine != m || h.sim != sim) { h = {}; h.machine = m; h.sim = sim; h.hauler = i != index.end() && hauls(name_of_machine(m), sells(m, k)); }
        h.index = i == index.end() ? -1 : i->second;
        h.station = h.index < 0 || (uint64_t)h.index == at<uint64_t>(site, off::kFeeder);
        for (uint64_t t = 0; t < trucks.n && t < 64; t++) h.station |= at<int>(trucks.p + t * off::kTruckSize, off::kTruckLoad) == k;
        if (!std::isfinite(p[0]) || !std::isfinite(p[2])) { h.past.clear(); h.pour = {}; continue; }
        const bool jumped = !h.past.empty() && flat(p[0], p[2], h.at) > kJump, own = sim < 0 || sim == me;
        if (jumped) h.jumped_at = ms;
        memcpy(h.at, p, sizeof h.at);
        if (h.station || (!own && tell)) { h.past.clear(); continue; }
        double tonnes = 0;
        Ores ores = ore_in(site, k, own, &tonnes);
        h.tonnes = tonnes;
        if (h.hauler) {
            // who drives it, or drove it a minute ago: people jump out
            int driver = -1;
            if (!own) driver = sim;
            else if (seated && (m == mine || flat(p[0], p[2], my_place) < 12)) driver = me;
            if (driver >= 0) { h.driver = driver; h.driver_at = ms; } else if (ms - h.driver_at > 60000) h.driver = -1;
            // where it was loaded; already loaded when first seen counts as loaded there
            const double top = h.past.empty() ? 0 : *std::max_element(h.past.begin(), h.past.end());
            Pour& q = h.pour;
            const bool more = tonnes > top + kLoaded || tonnes > h.mark + 0.5;       // or slowly, by a conveyor
            if (more) { h.mark = tonnes; h.fell = 0; } else if (tonnes < 0.3) h.mark = 0;
            const bool side = (tonnes >= 1 || q.began || h.gone_at) && on_side(site, m, h.index);
            if (more && q.began && !side) { q.picked.push_back({p[0], p[2]}); q.full = std::max(q.full, tonnes); }     // a little rolls off while it is loaded
            if (more && (!q.began || !side) && !h.gone_at && std::none_of(h.picked.begin(), h.picked.end(), [&](const Spot& s) { return flat(s.x, s.z, p) < 3; })) {
                h.picked.push_back({p[0], p[2]});
                if (h.picked.size() > 40) h.picked.erase(h.picked.begin());
            }
            if (side) h.tipped_at = ms;
            if (!own) { if (!net_counts(sim)) from_afar(site, b, h, k, tonnes, std::move(ores), side, jumped, ms); }
            else {
                loaded |= tonnes >= 1 || q.began;
                if (at<uint8_t>(load, off::kLoadAwake)) g_busy = ms;
                if (q.began && q.full == 0) { q.full = std::max(top, tonnes); q.picked = h.picked; }
                if (q.began && (ms - q.last > (tonnes < 0.3 ? kQuiet : kPortions) || ms - q.began > kLongest)) { if (q.full > 0) judge(site, b, h, tell, ms); q = {}; h.mark = tonnes; }
            }
            if (tonnes >= 0.3 || q.began || h.gone_at) h.loaded_at = ms;
            else if (ms - h.loaded_at > 10000) h.picked.clear();          // not at once: the last of it may still be in the air
        }
        h.past.push_back(tonnes);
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
