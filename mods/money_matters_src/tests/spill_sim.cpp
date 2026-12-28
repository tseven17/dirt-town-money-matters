// Drives game/spill.cpp with a made-up site: the hooks and the tick as the game calls them. cl ... tests/spill_sim.cpp core/scores.cpp
#include "../game/mm.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cmath>
static ULONGLONG g_ms = 1000000;
static ULONGLONG sim_ticks() { return g_ms; }
#define GetTickCount64 sim_ticks
#include "../game/spill.cpp"
using namespace mm;
static int fails;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
struct Fake { void** vt; double x, y, z; float up; const char* name; float left = 0; };
static void* pos_of(double* o, Fake* m) { o[0] = m->x; o[1] = m->y; o[2] = m->z; return o; }
static void* pose_of(float* o, Fake* m) { memset(o, 0, 96); o[0] = o[10] = 1; o[5] = m->up; o[1] = m->left; return o; }
static bool bed_sells = true;
static void* bed_of(uint8_t* o, Fake*) { o[0x120] = 1; *(int*)o = 0; o[0x87] = bed_sells; return o; }
static void* g_vt[80];
static Fake truck{g_vt, 0, 0, 0, 1, "haul_truck_1"}, loader{g_vt, 8, 0, 0, 1, "wheel_loader_1"}, walker{g_vt, 0, 0, 0, 1, "walker"};
static uintptr_t list[3] = {(uintptr_t)&truck, (uintptr_t)&loader, (uintptr_t)&walker};
static uint8_t *S, *L, *img, *mats; static Grain* G; static int8_t* H; static uint8_t fallen[3];
static int sims[3] = {0, 0, 0}; static double remote_t = 0; static bool heard = false;
static std::vector<Act> sent; static Board board; static MLApi api; static uintptr_t mine = (uintptr_t)&truck;
static int removed;
static bool o_harvest(uintptr_t) { return true; }
static uint64_t o_remove(uintptr_t, uint32_t i, uint32_t) { G[i].alive = 0; H[i] = -1; removed++; return 1; }
static bool o_spawn(uintptr_t, const float* p, const float*, uint32_t m) { for (int i = 0; i < kGrains - 1; i++) if (!G[i].alive) { G[i] = {}; memcpy(G[i].p, p, 12); G[i].material = m; G[i].alive = 1; H[i] = -1; return true; } return false; }
static void (*land)(uint32_t); static void* hk[4];
static int hook(const char*, uint32_t s, uint32_t, void* fn, void** orig) {
    if (s == rva::kHarvestCall) { hk[0] = fn; *orig = (void*)&o_harvest; } else if (s == rva::kPourCall) { hk[3] = fn; *orig = (void*)&o_spawn; }
    else { hk[s == rva::kLandCalls[0] ? 1 : 2] = fn; *orig = (void*)&o_remove; } return 1; }
static void* volumes(double** out, uintptr_t, int k) { static double v[3]; v[0] = v[1] = v[2] = 0; for (int i = 0; i < kGrains - 1; i++) if (G[i].alive && H[i] == k) v[G[i].material] += kGrain; out[0] = v; out[1] = (double*)3; return out; }
static double column(uintptr_t, int m) { return m == 1 ? remote_t / 2 : 0; }
static uintptr_t machine_of(uintptr_t, int k) { return k < 2 ? list[k] : 0; }
static int selling(uintptr_t, float x, float) { return x > 900 ? 0 : -1; }
static void nofree(void*) {}
static void stub(uint32_t r, void* f) { uint8_t* p = img + r; p[0] = 0x48; p[1] = 0xB8; memcpy(p + 2, &f, 8); p[10] = 0xFF; p[11] = 0xE0; }
namespace mm {
const MLApi* ml = &api; bool g_off; std::recursive_mutex g_lock; std::string g_me = "me", g_name = "Me";
bool yes(const char*, bool o) { return o; } void changed() {} Board* current() { return &board; }
void net_act(const Act& a, uint64_t) { sent.push_back(a); } bool net_heard(int) { return heard; } bool net_counts(int) { return heard; }
Who who(uintptr_t, int p) { return p < 0 ? Who{} : p == 0 ? Who{"me", "Me"} : Who{"guest", "Guest"}; }
Amount worth(uintptr_t, uint64_t m, double t) { return {t * (m ? 200 : 10), t}; }
std::string material_name(uintptr_t, uint64_t m) { return m == 2 ? "red_ore" : m ? "blue_ore_2" : "soil"; }
bool place(uintptr_t m, double* p) { pos_of(p, (Fake*)m); return true; } }
#ifndef OLDSIM
namespace mm { static int host_speaks = 3; int net_host_speaks() { return host_speaks; } }
#endif
static float* lup(int k) { return (float*)(L + k * off::kLoadSize + off::kLoadUp); }
static void bed(float y, float z) { lup(0)[0] = 0; lup(0)[1] = y; lup(0)[2] = z; }        // how the bed stands
static bool online = false;
static double* lp(int k) { return (double*)(L + k * off::kLoadSize + off::kLoadPos); }
static void step(int n) {
    static int s;
    while (n--) {
        g_ms += 17; s++;
        lp(0)[0] = truck.x; lp(0)[1] = truck.y; lp(0)[2] = truck.z; lp(1)[0] = loader.x; lp(1)[2] = loader.z;
        for (int i = 0; i < kGrains - 1; i++) if (G[i].alive && H[i] >= 0) { G[i].p[0] = (float)lp(H[i])[0]; G[i].p[1] = 2; G[i].p[2] = (float)lp(H[i])[2]; }
        ((HarvestFn)hk[0])((uintptr_t)S);
        if (s % 15 == 0) spill_tick((uintptr_t)S, board, g_ms, 0, online || sims[0] != 0);
    }
}
static void fill(int k, int n, int m = 1) { for (int i = 0; n && i < kGrains - 1; i++) if (!G[i].alive) { G[i] = {}; G[i].alive = 1; G[i].material = m; H[i] = (int8_t)k; n--; } }
static void fall(int k, int n) { for (int i = 0; n > 0;) { int c = 0; for (; i < kGrains - 1 && c < 100; i++) if (G[i].alive && H[i] == k) { H[i] = -1; G[i].p[0] -= 1; G[i].p[1] = 1; c++; n--; } if (!c) break; step(1); } step(4);
    for (int i = 0; i < kGrains - 1; i++) if (G[i].alive && H[i] < 0) ((RemoveFn)hk[1 + i % 2])((uintptr_t)S + off::kGrainPool, i, G[i].material); }
static void drive(double x) { while (std::abs(truck.x - x) > .1) { truck.x += std::clamp(x - truck.x, -0.6, 0.6); step(2); } step(60); }
static void reset() { memset(G, 0, sizeof(Grain) * (kGrains - 1)); memset(H, -1, kGrains - 1); truck.x = truck.z = 0; truck.y = 0; truck.up = loader.up = 1; truck.left = 0; bed(1, 0); online = heard = false; remote_t = 0; list[0] = (uintptr_t)&truck; loader.x = 8; fallen[0] = 0; board.rows.clear(); board.spills.clear(); sent.clear(); mine = (uintptr_t)&truck; sims[0] = 0; board.kind = Kind::Mine; spill_drop(); L[off::kLoadAwake] = L[off::kLoadSize + off::kLoadAwake] = 0; step(60); }
static Row row0() { return board.rows.empty() ? Row{} : board.rows[0]; }
static int tips() { return board.rows.empty() ? 0 : row0().tips; } static int dumps() { return board.rows.empty() ? 0 : row0().dumps; }
#ifdef OLDSIM
static int ways() { return 0; }
#else
static int ways() { return row0().ways; }
#endif
int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    auto mem = [](size_t n, DWORD p = PAGE_READWRITE) { return (uint8_t*)VirtualAlloc(nullptr, n, MEM_COMMIT | MEM_RESERVE, p); };
    S = mem(0x30000); L = mem(4096); mats = mem(4096); G = (Grain*)mem(sizeof(Grain) * kGrains); H = (int8_t*)mem(kGrains); img = mem(0x1D00000, PAGE_EXECUTE_READWRITE);
    g_vt[off::kPosSlot / 8] = (void*)&pos_of; g_vt[off::kPoseSlot / 8] = (void*)&pose_of; g_vt[off::kBedSlot / 8] = (void*)&bed_of;
    auto put = [](uint32_t o, void* p, uint64_t n) { at<List>((uintptr_t)S, o) = {(uintptr_t)p, n}; };
    put(off::kLoads, L, 2); put(off::kMachines, list, 3); put(off::kSimulators, sims, 3); put(off::kMaterials, mats, 3); put(off::kGrainList, G, kGrains - 1); put(off::kGrainHome, H, kGrains - 1); put(off::kFallen, fallen, 3);
    at<uint64_t>((uintptr_t)S, off::kFeeder) = 99; at<uint64_t>((uintptr_t)S, off::kWalkers) = 2;
    for (int m = 0; m < 3; m++) { at<float>((uintptr_t)mats + m * off::kMaterialSize, off::kDensity) = 2000; at<float>((uintptr_t)mats + m * off::kMaterialSize, off::kPrice) = m ? 200.f : 10.f; }
    stub(rva::kLoadVolumes, (void*)&volumes); stub(rva::kColumnVolume, (void*)&column); stub(rva::kLoadMachine, (void*)&machine_of); stub(rva::kSellingAt, (void*)&selling); stub(rva::kFree, (void*)&nofree);
    api.game = (decltype(api.game))img; api.HookCall = hook; api.Log = [](const char*, const char* f, ...) { va_list a; va_start(a, f); printf("   "); vprintf(f, a); puts(""); va_end(a); };
    api.Toast = [](const char* t) { printf("   toast: %s\n", t); }; api.Controlled = [](uintptr_t) { return mine; };
    api.Setting = [](const char*, const char*, char* o, int) -> decltype(api.Setting(0, 0, 0, 0)) { *o = 0; return {}; };
    api.MachineName = [](uintptr_t m, char* o, int n) { return snprintf(o, n, "%s", ((Fake*)m)->name); };
    
    spill_start();
    puts("dumped on the way"); reset(); fill(0, 8000); step(60); drive(100); fall(0, 8000); step(1000); CHECK(dumps() == 1 && tips() == 0 && !board.rows.empty() && std::abs(row0().lost - 20) < .2);
    puts("loaded again: given back"); { loader.x = 96; float p[3] = {96, 0, 0}, v[3] = {}; for (int i = 0; i < 6000; i++) { o_spawn(0, p, v, 1); if (i % 100 == 99) { step(3); for (int j = 0; j < kGrains - 1; j++) if (G[j].alive && H[j] < 0) H[j] = 1; step(3); } } step(60); CHECK(dumps() == 0 && board.spills.empty() && !board.rows.empty() && row0().lost < .01); }
    puts("dumped where it was loaded"); reset(); fill(0, 8000); step(60); drive(8); fall(0, 8000); step(1000); CHECK(dumps() == 0);
    puts("a little further: counts"); reset(); fill(0, 8000); step(60); drive(20); fall(0, 8000); step(1000); CHECK(dumps() == 1);
    puts("tipped over"); reset(); fill(0, 8000); step(60); drive(100); truck.up = .1f; fallen[0] = 1; step(30); fall(0, 6000); step(1000); CHECK(tips() == 1 && dumps() == 0 && !board.rows.empty() && std::abs(row0().lost - 15) < .2);
    puts("at a selling point"); reset(); fill(0, 8000); step(60); drive(950); fall(0, 8000); step(1000); CHECK(dumps() == 0);
    puts("loaded elsewhere after an honest trip"); reset(); fill(0, 8000); step(60); drive(100); for (int i = 0; i < kGrains - 1; i++) if (G[i].alive) { G[i].alive = 0; H[i] = -1; } step(700); drive(200); fill(0, 8000); step(60); drive(100); fall(0, 8000); step(1000); CHECK(dumps() == 1);
    puts("a bucket pours beside a loaded truck"); reset(); fill(0, 8000); step(60); drive(100); loader.x = 104; L[off::kLoadSize + off::kLoadAwake] = 1; { float p[3] = {103, 2, 0}, v[3] = {}; for (int r = 0; r < 20; r++) { for (int i = 0; i < 100; i++) ((SpawnFn)hk[3])((uintptr_t)S + off::kGrainPool, p, v, 1); step(2); } } fall(0, 0); step(1000); CHECK(board.rows.empty());
    puts("in three portions: one dump"); reset(); fill(0, 12000); step(60); drive(100); fall(0, 4000); step(350); fall(0, 4000); step(350); fall(0, 4000); step(900); CHECK(dumps() == 1 && std::abs(row0().lost - 30) < .3);
    puts("a stockpile: the second load takes the first back"); reset(); fill(0, 8000); step(60); drive(100); fall(0, 8000); step(1000); CHECK(dumps() == 1); for (int r = 0; r < 2; r++) { drive(0); step(700); fill(0, 8000); step(60); drive(104); fall(0, 8000); step(1000); CHECK(dumps() == 0 && row0().lost < .01); }
    puts("knocked over under a slow conveyor"); reset(); truck.x = 100; step(60); for (int i = 0; i < 100; i++) { fill(0, 60); step(15); } truck.x = 105; truck.up = .1f; fallen[0] = 1; step(30); fall(0, 5000); step(900); CHECK(tips() == 0 && dumps() == 0);
    puts("put back on its place with ore left behind"); reset(); fill(0, 8000); step(60); drive(100); truck.x = 300; step(20); fall(0, 5000); step(1200); CHECK(dumps() == 0);
    puts("an unknown name: only a bed that sells"); { truck.name = "gh_94h"; bed_sells = false; reset(); fill(0, 8000); step(60); drive(100); fall(0, 8000); step(1000); CHECK(dumps() == 0); bed_sells = true; reset(); fill(0, 8000); step(60); drive(100); fall(0, 8000); step(1000); CHECK(dumps() == 1); truck.name = "haul_truck_1"; }
    puts("dirt"); reset(); fill(0, 8000, 0); step(60); drive(100); fall(0, 8000); step(1000); CHECK(dumps() == 0);
    puts("a loader's bucket"); reset(); mine = (uintptr_t)&loader; fill(1, 3000); step(60); loader.x = 100; step(60); fall(1, 3000); step(1000); CHECK(dumps() == 0 && board.rows.empty());
    puts("into another load"); reset(); fill(0, 8000); step(60); drive(100); loader.x = 100; for (int i = 0; i < kGrains - 1; i++) if (G[i].alive) { H[i] = 1; if (i % 100 == 0) step(1); } step(1000); CHECK(dumps() == 0);
    puts("a few tonnes shaken off"); reset(); fill(0, 8000); step(60); drive(100); fall(0, 1200); step(1000); CHECK(dumps() == 0 && ways() == 1 && std::abs(row0().lost - 3) < .1);
    puts("11 t out of a 90 t truck: a spill, however big the truck"); reset(); fill(0, 36000); step(60); drive(100); bed(.8f, .6f); fall(0, 4600); step(1000); CHECK(dumps() == 1 && std::abs(row0().lost - 11.5) < .2);
    puts("2.5 t over the edge of it: not yet"); reset(); fill(0, 36000); step(60); drive(100); fall(0, 1000); step(1000); CHECK(board.rows.empty());
    puts("over the edge, never seen in the bed"); reset(); fill(0, 8000); step(60); drive(100); L[off::kLoadAwake] = 1; bed(.8f, .6f);
    for (int r = 0; r < 40; r++) { for (int i = 0, c = 0; i < kGrains - 1 && c < 100; i++) if (G[i].alive && H[i] == 0) { G[i].alive = 0; H[i] = -1; c++; } step(2); float p[3] = {98, 2, 0}, v[3] = {}; for (int i = 0; i < 100; i++) ((SpawnFn)hk[3])((uintptr_t)S + off::kGrainPool, p, v, 1); step(2); }
    L[off::kLoadAwake] = 0; fall(0, 0); step(1000); CHECK(dumps() == 1 && !board.rows.empty() && std::abs(row0().lost - 10) < .5);
    puts("a guest tells the host"); reset(); board.kind = Kind::Host; fill(0, 8000); step(60); drive(100); fall(0, 8000); step(1000); CHECK(board.rows.empty() && sent.size() == 1 && sent[0].kind == 'p' && sent[0].n == 200);
    if (sent.size() == 1) { Act a = sent[0]; a.from = "guest"; board.kind = Kind::Mine; spill_heard(a); CHECK(dumps() == 1 && row0().id == "guest" && row0().lost_worth == 4000); a.kind = 'q'; spill_heard(a); CHECK(dumps() == 0 && board.spills.empty()); }
    puts("a guest without the mod, on its side"); reset(); sims[0] = 1; remote_t = 20; step(60); truck.x = 0; for (int i = 0; i < 100; i++) { truck.x += 1; step(5); } fallen[0] = 1; step(30); remote_t = 2; step(900); CHECK(tips() == 1 && dumps() == 0);
    puts("the same, the ore only rolled about"); reset(); sims[0] = 1; remote_t = 20; step(60); for (int i = 0; i < 100; i++) { truck.x += 1; step(5); } fallen[0] = 1; step(30); remote_t = 2; step(120); remote_t = 19.5; step(900); CHECK(tips() == 0);
    puts("the same, it has the mod"); reset(); sims[0] = 1; heard = true; remote_t = 20; step(60); for (int i = 0; i < 100; i++) { truck.x += 1; step(5); } fallen[0] = 1; step(30); remote_t = 2; step(900); CHECK(tips() == 0);
    // from the second review
    heard = false; remote_t = 0;
    auto tip = [](int n) { truck.up = .1f; fallen[0] = 1; step(30); fall(0, n); };
    auto dig = [](double x, int n) { float p[3] = {(float)x, 0, 0}, v[3] = {}; loader.x = x; for (int i = 0; i < n; i++) { o_spawn(0, p, v, 1); if (i % 100 == 99) { step(3); for (int j = 0; j < kGrains - 1; j++) if (G[j].alive && H[j] < 0) H[j] = 1; step(3); } } step(60); };
    puts("tipped over, and the driver got out"); reset(); fill(0, 8000); step(60); drive(100); tip(6000); step(200); sims[0] = 1; step(1000); CHECK(tips() == 1 && std::abs(row0().lost - 15) < .2);
    puts("more slides out while it is winched up: one tip-over"); reset(); fill(0, 14000); step(60); drive(100); tip(8000); step(2350); fall(0, 6000); step(1000); CHECK(tips() == 1 && board.spills.size() == 1 && std::abs(row0().lost - 35) < .3);
    puts("tipped over and loaded again: it stays"); reset(); fill(0, 8000); step(60); drive(100); tip(8000); step(1000); dig(98, 7000); CHECK(tips() == 1 && row0().lost < .01);
    puts("dumped soon after leaving, the digging goes on"); reset(); fill(0, 8000); step(60); drive(15); fall(0, 8000); step(1000); CHECK(dumps() == 1); truck.x = 60; dig(11, 6000); CHECK(dumps() == 1);
    puts("piles in a row"); reset(); for (int r = 0; r < 5; r++) { fill(0, 8000); step(60); drive(100 + 10 * r); fall(0, 8000); step(1000); drive(0); step(700); } CHECK(dumps() == 0 && board.spills.empty());
    puts("a guest that floods the host"); reset(); for (int i = 0; i < 2000; i++) { Act s; s.kind = 'p'; s.from = "flood"; s.name = "Flood"; s.ore = "blue_ore_2"; s.n = 5000; spill_heard(s); } CHECK(dumps() == 3);
    puts("loaded at two places, a little rolls off, knocked over at the second"); reset(); fill(0, 4000); step(60); drive(100); fall(0, 100); fill(0, 4000); step(60); tip(7000); step(1000); CHECK(tips() == 0 && dumps() == 0);
    puts("a machine is delivered meanwhile"); reset(); fill(0, 8000); step(60); drive(100); tip(6000); step(100); at<List>((uintptr_t)S, off::kLoads).n = 3; step(1000); CHECK(tips() == 1); at<List>((uintptr_t)S, off::kLoads).n = 2;
    // each of these was missed before 1.4
    auto on_side_now = [] { truck.up = .1f; fallen[0] = 1; step(30); };
    auto vanish = [](int k, int n) { for (int i = 0; n && i < kGrains - 1; i++) if (G[i].alive && H[i] == k) { G[i].alive = 0; H[i] = -1; n--; } };
    auto lost_is = [](double t) { return std::abs(row0().lost - t) < .3; };
    puts("a guest with the mod parked it, then it rolls over by itself"); reset(); online = heard = true; sims[0] = 1; remote_t = 20; step(60); for (int i = 0; i < 100; i++) { truck.x += 1; step(5); } mine = (uintptr_t)&walker; walker.x = 500; remote_t = 0; fill(0, 8000); sims[0] = 0; step(200); tip(6000); step(600); CHECK(tips() == 1 && row0().id == "guest" && lost_is(15));
    puts("parked for two minutes, then it rolls over"); reset(); fill(0, 8000); step(60); drive(100); mine = (uintptr_t)&walker; step(7500); tip(6000); step(600); CHECK(tips() == 1 && lost_is(15));
    puts("parked for a quarter of an hour: nobody's"); reset(); fill(0, 8000); step(60); drive(100); mine = (uintptr_t)&walker; step(54000); tip(6000); step(600); CHECK(board.rows.empty());
    walker.x = 0;
    puts("gets in again at the bend and rolls over right there"); reset(); online = true; fill(0, 8000); step(60); drive(100); sims[0] = 1; remote_t = 20; heard = true; step(300); sims[0] = 0; step(1500); tip(6000); step(600); CHECK(tips() == 1 && row0().id == "me" && lost_is(15));
    puts("over 54 degrees sideways, the game does not call it fallen"); reset(); fill(0, 8000); step(60); drive(100); truck.up = .59f; truck.left = .81f; step(30); fall(0, 3000); step(600); CHECK(tips() == 1 && dumps() == 0 && lost_is(7.5));
    puts("only its rear lies down"); reset(); fill(0, 8000); step(60); drive(100); bed(.05f, .99f); step(30); fall(0, 3000); step(600); CHECK(tips() == 1 && lost_is(7.5));
    puts("a side dumper with its bed up is no tip-over"); reset(); fill(0, 8000); step(60); drive(100); bed(.5f, .866f); step(30); fall(0, 7000); step(1000); CHECK(tips() == 0 && dumps() == 1);
    puts("bumps: a little each time, added up"); reset(); fill(0, 8000); step(60); drive(100); fall(0, 500); step(1000); CHECK(board.rows.empty()); drive(200); fall(0, 500); step(1000); CHECK(ways() == 1 && dumps() == 0 && lost_is(2.5));
    puts("a little on each of two trips is not added up"); reset(); fill(0, 8000); step(60); drive(100); fall(0, 500); step(1000); drive(950); vanish(0, 7500); step(900); drive(0); fill(0, 8000); step(60); drive(100); fall(0, 500); step(1000); CHECK(board.rows.empty());
    puts("twice over the edge at the same bend: no stockpile"); reset(); for (int r = 0; r < 2; r++) { fill(0, 8000); step(60); drive(100); fall(0, 2400); step(1000); drive(950); vanish(0, 5600); step(900); drive(0); } CHECK(ways() == 2 && dumps() == 0 && lost_is(12));
    puts("1.5 t in a tip-over"); reset(); fill(0, 8000); step(60); drive(100); tip(600); step(600); CHECK(tips() == 1 && lost_is(1.5));
    puts("on its side, and nothing lost"); reset(); fill(0, 8000); step(60); drive(100); on_side_now(); step(600); truck.up = 1; fallen[0] = 0; step(900); CHECK(board.rows.empty());
    puts("sent back four seconds after it rolled over"); reset(); fill(0, 8000); step(60); drive(100); tip(6000); step(230); list[0] = 0; step(600); CHECK(tips() == 1 && lost_is(15));
    puts("set upright and sold right after"); reset(); fill(0, 8000); step(60); drive(100); tip(6000); step(40); truck.up = 1; fallen[0] = 0; step(20); spill_sold(0); vanish(0, 2000); step(600); CHECK(tips() == 1 && lost_is(15));
    puts("the ore is never seen landing: water, or off the map"); reset(); fill(0, 8000); step(60); drive(100); on_side_now(); vanish(0, 6000); step(600); CHECK(tips() == 1 && lost_is(15));
    puts("drives off the edge of the map and is brought back"); reset(); fill(0, 8000); step(60); drive(100); for (int i = 0; i < 40; i++) { truck.y -= 1; if (i == 32) vanish(0, 8000); step(4); } truck.y = 0; truck.x = 20; step(900); CHECK(tips() == 1 && lost_is(20));
    puts("down a long hill with all its ore"); reset(); fill(0, 8000); step(60); drive(100); for (int i = 0; i < 40; i++) { truck.y -= 1; step(20); if (i == 20) fall(0, 400); } step(900); CHECK(board.rows.empty());
    puts("two kinds of ore"); reset(); fill(0, 4000); fill(0, 4000, 2); step(60); drive(100); on_side_now(); vanish(0, 8000); step(600); CHECK(tips() == 1 && lost_is(20));
    puts("dirt and ore: only the ore"); reset(); fill(0, 4000, 0); fill(0, 4000); step(60); drive(100); tip(8000); step(600); CHECK(tips() == 1 && lost_is(10));
    puts("dirt only, on its side"); reset(); fill(0, 8000, 0); step(60); drive(100); tip(8000); step(600); CHECK(board.rows.empty());
    puts("a modded truck with a road roller's name"); truck.name = "mj_dt10"; reset(); fill(0, 8000); step(60); drive(100); fall(0, 8000); step(1000); CHECK(dumps() == 1); truck.name = "haul_truck_1";
    puts("a loader falls over with a full bucket"); reset(); mine = (uintptr_t)&loader; fill(1, 3000); step(60); loader.x = 100; step(1300); loader.up = .1f; step(30); fall(1, 3000); step(600); CHECK(tips() == 1 && lost_is(7.5));
    puts("the same where it filled the bucket"); reset(); mine = (uintptr_t)&loader; fill(1, 1500); step(60); fill(1, 1500); step(60); loader.up = .1f; step(30); fall(1, 3000); step(600); CHECK(board.rows.empty());
    puts("it falls over into another truck"); reset(); fill(0, 8000); step(60); drive(100); loader.x = 104; on_side_now(); for (int i = 0; i < kGrains - 1; i++) if (G[i].alive) { H[i] = 1; if (i % 100 == 0) step(1); } step(600); CHECK(board.rows.empty());
    puts("into another truck, and no grain was seen going over"); reset(); fill(0, 8000); step(60); drive(100); loader.x = 104; step(60); on_side_now(); vanish(0, 8000); fill(1, 8000); step(1500); CHECK(board.rows.empty());
    puts("half into another truck"); reset(); fill(0, 8000); step(60); drive(100); loader.x = 104; on_side_now(); for (int i = 0, n = 0; i < kGrains - 1 && n < 4000; i++) if (G[i].alive) { H[i] = 1; if (++n % 100 == 0) step(1); } vanish(0, 4000); step(600); CHECK(tips() == 1 && lost_is(10));
    puts("it falls over beside the crusher and into it"); loader.name = "crusher_1"; reset(); fill(0, 8000); step(60); drive(100); loader.x = 104; on_side_now(); vanish(0, 8000); step(600); CHECK(board.rows.empty()); loader.name = "wheel_loader_1";
    puts("teleported with its ore"); reset(); fill(0, 8000); step(60); drive(100); truck.x = 400; step(900); CHECK(board.rows.empty());
    puts("put upright by the game, the ore stays with it"); reset(); fill(0, 8000); step(60); drive(100); on_side_now(); truck.x = 400; truck.up = 1; fallen[0] = 0; step(900); CHECK(board.rows.empty());
    puts("the game hangs while it rolls over"); reset(); fill(0, 8000); step(60); drive(100); vanish(0, 6000); g_ms += 6000; truck.up = .1f; fallen[0] = 1; step(600); CHECK(tips() == 1 && lost_is(15));
    puts("paused in the middle"); reset(); fill(0, 8000); step(60); drive(100); tip(3000); g_ms += 900000; fall(0, 3000); step(600); CHECK(tips() == 1 && lost_is(15));
    puts("it slides out for half a minute: every tonne once"); reset(); fill(0, 8000); step(60); drive(100); on_side_now(); for (int r = 0; r < 14; r++) { fall(0, 500); step(100); } step(600); CHECK(tips() == 1 && board.spills.size() == 1 && lost_is(17.5));
    puts("pulled up later, and more is lost then"); truck.up = 1; fallen[0] = 0; step(900); on_side_now(); fall(0, 1000); step(600); CHECK(tips() == 1 && lost_is(20));
    puts("a save is loaded, or someone joins, with it on its side"); reset(); fill(0, 8000); truck.up = .1f; fallen[0] = 1; step(900); CHECK(board.rows.empty()); spill_drop(); step(900); CHECK(board.rows.empty());
    puts("a dump on a stockpile, then it falls over"); reset(); fill(0, 8000); step(60); drive(100); bed(.8f, .6f); fall(0, 7000); step(400); tip(1000); step(1000); CHECK(tips() == 1 && dumps() == 1 && lost_is(20));
    puts("a guest without the mod is set upright after five seconds"); reset(); sims[0] = 1; remote_t = 20; step(60); for (int i = 0; i < 100; i++) { truck.x += 1; step(5); } step(1300); fallen[0] = 1; step(30); remote_t = 2; step(300); fallen[0] = 0; step(900); CHECK(tips() == 1 && row0().id == "guest" && lost_is(18));
    puts("the same, brought back by the game"); reset(); sims[0] = 1; remote_t = 20; step(60); for (int i = 0; i < 100; i++) { truck.x += 1; step(5); } step(1300); fallen[0] = 1; step(30); remote_t = 2; step(240); fallen[0] = 0; truck.x = 400; step(900); CHECK(tips() == 1 && lost_is(18));
    puts("truck and trailer side by side: the nearer one poured"); loader.name = "trailer_2"; reset(); fill(0, 8000); step(60); drive(100); loader.x = 101; L[off::kLoadAwake] = L[off::kLoadSize + off::kLoadAwake] = 1; bed(.8f, .6f);
    for (int r = 0; r < 40; r++) { vanish(0, 100); step(2); float p[3] = {99, 2, 0}, v[3] = {}; for (int i = 0; i < 100; i++) ((SpawnFn)hk[3])((uintptr_t)S + off::kGrainPool, p, v, 1); step(2); } fall(0, 0); step(1000); CHECK(dumps() == 1 && lost_is(10)); loader.name = "wheel_loader_1";
    // falls as the game's own log of 2026-12-27 has them: over to 175 degrees and upright again after 87 ticks, with a quarter of the ore gone
    puts("rolls right over and is upright again after a second and a half"); reset(); fill(0, 12560); step(60); drive(100); truck.up = -.996f; truck.left = .09f; fallen[0] = 1; step(10); fall(0, 3200); step(41); truck.up = 1; truck.left = 0; fallen[0] = 0; step(30); drive(300); step(600); CHECK(tips() == 1 && dumps() == 0 && ways() == 0 && lost_is(8));
    puts("the same, a guest without the mod"); reset(); sims[0] = 1; remote_t = 31; step(60); for (int i = 0; i < 100; i++) { truck.x += 1; step(5); } step(1300); truck.up = -.99f; fallen[0] = 1; step(30); remote_t = 23; step(57); truck.up = 1; fallen[0] = 0; step(900); CHECK(tips() == 1 && row0().id == "guest" && lost_is(8));
#ifndef OLDSIM
    puts("the guest's game told of the first part, the host sees the rest: one tip-over"); reset(); online = heard = true; sims[0] = 1; remote_t = 20; step(60); for (int i = 0; i < 100; i++) { truck.x += 1; step(5); } fallen[0] = 1; truck.up = .1f; step(30); { Act s; s.kind = 'p'; s.from = "guest"; s.name = "Guest"; s.ore = "blue_ore_2"; s.n = 100; s.minutes = 1; g_ms += 11000; spill_heard(s); } remote_t = 0; fill(0, 4000); mine = (uintptr_t)&walker; sims[0] = 0; step(60); fall(0, 2000); step(600); CHECK(tips() == 1 && board.rows.size() == 1 && lost_is(15));
    puts("a guest tells of ore over the edge"); reset(); board.kind = Kind::Host; fill(0, 8000); step(60); drive(100); fall(0, 1200); step(1000); CHECK(sent.size() == 1 && sent[0].to == "way" && sent[0].minutes == 0 && sent[0].n == 30);
    if (sent.size() == 1) { Act s = sent[0]; s.from = "guest"; board.kind = Kind::Mine; g_ms += 11000; spill_heard(s); CHECK(ways() == 1 && dumps() == 0); s.kind = 'q'; spill_heard(s); CHECK(ways() == 0 && row0().lost < .01); }
    for (int speaks : {2, 3}) { printf("a guest's tip-over is picked up, the host speaks %d\n", speaks); reset(); host_speaks = speaks; board.kind = Kind::Host; fill(0, 8000); step(60); drive(100); tip(8000); step(1000); dig(98, 7000); CHECK(sent.size() == (size_t)speaks - 1 && (speaks == 2 || (sent[1].kind == 'q' && sent[1].to == "ore"))); }
#endif
    reset(); fill(0, 60000); step(60); LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); for (int i = 0; i < 1000; i++) { g_step = 0; follow((uintptr_t)S); } QueryPerformanceCounter(&b);
    printf("one look at 65535 grain slots, 60000 alive: %.3f ms\n", (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart / 1000);
    printf(fails ? "%d check(s) failed\n" : "all spill checks passed\n", fails); return fails != 0;
}
