// respawn.cpp against a made-up game image
#include "mm.h"
#include "respawn.h"
#include "lock.h"
#include <cstdarg>
namespace mm {
const MLApi* ml; bool g_off; static bool guest_;
std::string str(uintptr_t t) { const Text& s = at<Text>(t); return s.p && s.n < 512 ? std::string(s.p, (size_t)s.n) : std::string(); }
std::string clip(const std::string& s, size_t n) { return s.substr(0, n); }
bool lock_board_hooked() { return true; }
bool is_guest() { return guest_; }
}
using namespace mm; using namespace respawn_at;
static int fails; static std::string toast; static int toasts;
#define CHECK(x) do { if (!(x)) { fails++; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)
static uint8_t site_[0x30000]; static uintptr_t site = (uintptr_t)site_, seat;
static uint8_t machines[8][16]; static uintptr_t list[8]; static std::string rows[8]; static Text texts[8]; static double away[8]; static bool task[8];
static int asked, charged; static ULONGLONG now_ = 1000;
struct Cat { const char *id, *name; uint64_t pad; uint8_t kind; uint8_t rest[7]; };
static Cat cats[] = {{"dozer", "Dozer", 0, 0}, {"bucket", "Bucket", 0, 1}, {"forward_station", "Forward station", 0, 0}, {"trailer", "Trailer", 0, 2}};
static uintptr_t cls(uintptr_t, uint64_t n) { texts[n] = {rows[n].c_str(), rows[n].size()}; return (uintptr_t)&texts[n]; }
static double dist(uintptr_t, uint64_t n, bool) { return away[n]; }
static bool holds(uintptr_t, uint64_t n) { return task[n]; }
static double charge(uintptr_t s) { charged++; const float f = at<float>(s, kFee); at<double>(s, kPaid) += f; return f; }
static void* catalog(void* o) { struct R { uintptr_t p; uint64_t n; }; *(R*)o = {(uintptr_t)cats, 4}; return o; }
static int mine(uintptr_t, int, uintptr_t row) { for (int i = 1; i < 8; i++) if (list[i] && rows[i] == str(row)) return i; return -1; }
static int ask(int, int, int, int, double fee) { asked++; return fee == 12.5 ? 1 : 0; }
static int (*window)(int, int, int, int, double);
static int hook(const char*, uint32_t, uint32_t, void* f, void** o) { window = (int (*)(int, int, int, int, double))f; *o = (void*)&ask; return 1; }
static void lg(const char*, const char* f, ...) { va_list a; va_start(a, f); printf("   "); vprintf(f, a); puts(""); va_end(a); }
struct Req { Text row; uint8_t pad[0x30]; uint8_t bring, f41, station, f43; int f44, machine; uint8_t fresh; };
static_assert(offsetof(Req, bring) == 0x40 && offsetof(Req, machine) == 0x48 && offsetof(Req, fresh) == 0x4C);
static void ticks(int n) { while (n--) { now_ += 250; respawn_tick(site, 0, now_); } }
static bool order(const char* row, bool bring, int m, bool to = true, bool fresh = false) {
    Req r = {}; r.row = {row, strlen(row)}; r.bring = bring; r.station = to; r.machine = m; r.fresh = fresh;
    if (respawn_refuses(site, (uintptr_t)&r)) return false;
    respawn_ordered(site, (uintptr_t)&r); return true;
}
static void put(int n, const char* row, double d) { rows[n] = row; away[n] = d; list[n] = (uintptr_t)machines[n]; }

int main() {
    uint8_t* img = (uint8_t*)VirtualAlloc(nullptr, 0x2000000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    auto stub = [&](uint32_t rva, void* f) { uint8_t* p = img + rva; p[0] = 0x48; p[1] = 0xB8; memcpy(p + 2, &f, 8); p[10] = 0xFF; p[11] = 0xE0; };
    stub(kClass, (void*)&cls); stub(kAway, (void*)&dist); stub(kTaskHolds, (void*)&holds); stub(kCharge, (void*)&charge); stub(lock_at::kCatalog, (void*)&catalog); stub(lock_at::kMine, (void*)&mine);
    static MLApi api = {}; api.version = 5; api.game = img; api.Log = lg; api.HookCall = hook; api.Controlled = [](uintptr_t) { return seat; };
    api.Toast = [](const char* t) { toast = t; toasts++; printf("   toast: %s\n", t); }; ml = &api;
    at<List>(site, off::kMachines) = {(uintptr_t)list, 8}; at<float>(site, kFee) = 100; at<float>(site, kFreeWithin) = 50;
    put(0, "walker", 0); put(1, "dozer", 400); put(2, "trailer", 20); put(3, "forward_station", 0); put(4, "bucket", 300);
    float& fee = at<float>(site, kFee);
    respawn_start(); CHECK(respawn_available());

    // allowed: the game's own way, untouched
    seat = list[1]; ticks(4);
    CHECK(fee == 100 && window(1, 0, 0, 0, 12.5) == 1 && order("dozer", true, 1) && order("dozer", false, 1) && order("dozer", true, -1, true, true)); ticks(4); CHECK(charged == 0 && toasts == 0);

    // paid: everything goes, at our price, which the game's own code takes
    respawn_set({kTelePaid, 500, 50, 20}); ticks(2);
    CHECK(fee == 500 && window(1, 0, 0, 0, 12.5) == 1 && order("dozer", true, 1));
    at<double>(site, kPaid) += fee; ticks(1); CHECK(fee == 750);     // it took one
    ticks(4 * 60 * 20); CHECK(fee == 500);                           // twenty minutes later
    // sent back and ordered again: paid when it is there, not before
    CHECK(order("trailer", false, 2)); list[2] = 0; CHECK(order("trailer", true, -1)); ticks(8); CHECK(charged == 0);
    put(2, "trailer", 5); ticks(2); CHECK(charged == 1 && fee == 750 && toast == "Trailer again: $500. The next one costs $750");
    CHECK(order("dozer", true, -1, true, true)); put(5, "dozer", 5); ticks(2); CHECK(charged == 2 && fee == 1130);       // a second one next to the first
    CHECK(order("dozer", true, -1, true, true)); ticks(4 * 70); CHECK(charged == 2);                                   // never came
    list[5] = 0; CHECK(order("bucket", true, -1, true, true)); put(5, "bucket", 5); ticks(4); CHECK(charged == 2); list[5] = 0;     // tools are free

    // refused because another order is under way: nothing to pay when someone else's of that kind arrives
    uint8_t& busy = at<uint8_t>(site, kUnderWay);
    busy = 1; CHECK(order("dozer", true, -1, true, true)); busy = 0; put(5, "dozer", 5); ticks(8); CHECK(charged == 2); list[5] = 0;
    // paid once the game is through with it, however long that takes; and nothing for one that comes long after
    CHECK(order("dozer", true, -1, true, true)); busy = 1; ticks(4 * 90); CHECK(charged == 2); put(5, "dozer", 5); busy = 0; ticks(2); CHECK(charged == 3); list[5] = 0;
    CHECK(order("dozer", true, -1, true, true)); ticks(4 * 6); put(5, "dozer", 5); ticks(8); CHECK(charged == 3); list[5] = 0;
    ticks(4 * 60 * 60);
    // the next one is ordered before the tick has seen the last one: both are paid, each once
    { const int was = charged; CHECK(order("dozer", true, -1, true, true)); busy = 1; ticks(4); put(5, "dozer", 5); busy = 0; CHECK(order("dozer", true, -1, true, true)); busy = 1; ticks(4); CHECK(charged == was + 1);
      put(6, "dozer", 5); busy = 0; ticks(8); CHECK(charged == was + 2);
      // and one that never came is not paid by the one after it
      CHECK(order("dozer", true, -1, true, true)); ticks(1); CHECK(order("dozer", true, -1, true, true)); ticks(1); put(7, "dozer", 5); ticks(4 * 8); CHECK(charged == was + 3); list[5] = list[6] = list[7] = 0; }
    ticks(4 * 60 * 90);
    // a guest who leaves and comes back goes on with the price
    guest_ = true; respawn_tick(0, 0, now_); ticks(1); respawn_game("h1"); CHECK(fee == 500 || fee == 100); ticks(1); CHECK(fee == 500);
    at<double>(site, kPaid) += fee; ticks(1); CHECK(fee == 750);
    respawn_tick(0, 0, now_); fee = 100; ticks(1); CHECK(fee == 500); respawn_game("h1"); ticks(1); CHECK(fee == 750);
    respawn_tick(0, 0, now_); fee = 100; ticks(1); respawn_game("h2"); ticks(1); CHECK(fee == 500);          // another host's game
    guest_ = false; respawn_tick(0, 0, now_); fee = 100; ticks(1);
    at<double>(site, kPaid) += fee; ticks(1); at<double>(site, kPaid) += fee; ticks(1);

    // no vehicles
    respawn_set({kTeleNoVehicles, 500, 50, 20}); ticks(1);
    asked = 0; CHECK(window(1, 0, 0, 0, 12.5) == 2 && asked == 0 && window(2, 0, 0, 0, 12.5) == 1 && window(3, 0, 0, 0, 12.5) == 1);
    seat = list[0]; CHECK(window(1, 0, 0, 0, 12.5) == 1); seat = 0; CHECK(window(1, 0, 0, 0, 12.5) == 1);       // on foot
    CHECK(!order("dozer", true, 1) && !order("dozer", false, 1) && !order("dozer", true, -1) && order("dozer", true, 1, false));   // the last: only another tool on it
    CHECK(!order("forward_station", true, 3) && order("trailer", false, 2) && !order("bucket", false, 4));
    away[1] = -1; CHECK(!order("dozer", true, 1)); away[1] = 50; CHECK(order("dozer", true, 1)); away[1] = 400;
    task[1] = true; CHECK(order("dozer", true, 1)); task[1] = false;
    // off
    respawn_set({kTeleOff, 0, 50, 20}); ticks(1); CHECK(window(1, 0, 0, 0, 12.5) == 2 && window(2, 0, 0, 0, 12.5) == 1 && fee == 0);
    // back to allowed, and the map's own fee is back; another site is left alone
    respawn_set({}); ticks(1); CHECK(fee == 100 && window(1, 0, 0, 0, 12.5) == 1);
    respawn_set({kTelePaid, 500, 50, 20}); ticks(1); CHECK(fee == 1130); fee = 200; ticks(1); CHECK(fee == 1130);     // still as high as it had climbed
    respawn_stop(); CHECK(fee == 200 && !respawn_available());
    CHECK(window(1, 0, 0, 0, 12.5) == 1 && order("dozer", true, 1));
    printf(fails ? "%d FAILED\n" : "respawn sim passed\n", fails);
    return fails != 0;
}
