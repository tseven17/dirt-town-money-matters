// The host's rule for respawning: as the game has it, at a cost that climbs, or not at all. Backspace opens a window that
// one call draws, so a refusal answers "cancel" in its place. The station board's orders come through lock.cpp's hook. The
// price is the game's own recovery fee, set to ours: its windows show it and its own code takes it. Sending a machine back
// and ordering it again would go around all this, so the second of a kind costs the same. Each game holds its own player to it.
#include "mm.h"
#include "plain.h"
#include "respawn.h"
#include "lock.h"
#include <map>

namespace mm {
namespace {
using namespace respawn_at;
template <class F> F fn(uint32_t rva) { return (F)((uintptr_t)ml->game + rva); }

RespawnRule g_rule;
Climb g_climb;
bool g_ready;
const char* g_why = "not started";
uintptr_t g_at;                                          // the site
int g_player_no, g_loaded_tick;
float g_own_fee, g_our_fee = -1;                         // the map's own; what stands there because of us, -1 nothing
double g_paid;
std::set<std::string> g_had;                             // the kinds this player has ordered or sent back in this game
struct Wait { std::string row, name; int before; ULONGLONG done; bool again, here; };    // done: when the game was through with the order; here: it has come, only the price is open
std::vector<Wait> g_wait;                                // ordered and not there yet: only then it counts, and is paid

std::string g_game;                                      // as a guest: the host's game
struct Left { Climb climb; std::set<std::string> had; ULONGLONG at; };
std::map<std::string, Left> g_left;                      // games of others left in this session
void put_away() {
    if (!g_game.empty()) g_left[g_game] = {g_climb, g_had, GetTickCount64()};
    g_game.clear();
}

void fee_back() {
    if (g_our_fee >= 0 && g_at && at<float>(g_at, kFee) == g_our_fee) at<float>(g_at, kFee) = g_own_fee;
    g_our_fee = -1;
}
void fee_back_safe() { __try { fee_back(); } __except (EXCEPTION_EXECUTE_HANDLER) {} }
void respawn_fault(const char* where, unsigned long code) {                 // only this goes off
    if (!g_ready) return;
    g_ready = false;
    fee_back_safe();
    g_why = "the rule switched itself off after a fault";
    ml->Log(MOD, "respawn: fault 0x%08lX in %s: as the game has it until the next start", code, where);
}
uintptr_t machine(uintptr_t site, long long n) {
    const List l = at<List>(site, off::kMachines);
    return l.p && n >= 0 && (uint64_t)n < l.n ? at<uintptr_t>(l.p + n * 8) : 0;
}
std::string row_of(uintptr_t site, long long n) { return machine(site, n) ? str(fn<uintptr_t (*)(uintptr_t, uint64_t)>(kClass)(site, n)) : ""; }
int count_of(uintptr_t site, const std::string& row) {
    int c = 0;
    const uint64_t n = std::min<uint64_t>(at<List>(site, off::kMachines).n, 4096);
    for (uint64_t i = 0; i < n; i++) c += row_of(site, i) == row;
    return c;
}
void arrivals(uintptr_t site) {                          // which of the ordered ones have come. Each one that comes counts for one order
    for (size_t i = 0; i < g_wait.size(); i++) {
        Wait& w = g_wait[i];
        if (w.here || count_of(site, w.row) <= w.before) continue;
        w.here = true;
        for (Wait& o : g_wait) if (!o.here && o.row == w.row) o.before++;
    }
}
bool vehicle(const std::string& row, std::string& name) {                   // not an attachment or a pipe
    struct { uintptr_t p; uint64_t n; } cat = {};
    fn<void* (*)(void*)>(lock_at::kCatalog)(&cat);
    if (!cat.p || cat.n > 20000) return false;
    for (uint64_t i = 0; i < cat.n; i++) {
        const uintptr_t r = cat.p + i * lock_at::kCatalogRow;
        const char *id = at<const char*>(r), *shown = at<const char*>(r, lock_at::kShown);
        if (!id || row != id) continue;
        name = shown && *shown ? shown : id;
        const uint8_t kind = at<uint8_t>(r, lock_at::kKind);
        return kind == 0 || kind == 2;
    }
    return false;
}
std::string money(double v) {
    std::string s = std::to_string((long long)v);
    for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, ",");
    return "$" + s;
}
int target(uintptr_t site, uintptr_t request) {          // the machine on the map an order is about, -1 a new one
    if (const int m = at<int>(request, lock_at::kMachine); m >= 0) return m;
    if (at<uint8_t>(request, lock_at::kFresh)) return -1;
    return fn<int (*)(uintptr_t, int, uintptr_t)>(lock_at::kMine)(site, at<int>(site, lock_at::kPlayer), request);
}

// ---- the board
bool refuses(uintptr_t site, uintptr_t request) {
    if (g_rule.mode < kTeleNoVehicles) return false;
    const bool bring = at<uint8_t>(request, lock_at::kBring) != 0;
    const int m = target(site, request);
    if (m < 0 || !machine(site, m)) return false;
    Move v;
    v.moves = !bring || at<uint8_t>(request, kToStation);
    v.station = row_of(site, m) == "forward_station";
    const double away = fn<double (*)(uintptr_t, uint64_t, bool)>(kAway)(site, m, true), near_by = at<float>(site, kFreeWithin);
    v.field = away < 0 || away > near_by;
    v.task = fn<bool (*)(uintptr_t, uint64_t)>(kTaskHolds)(site, m);
    if (!move_refused(g_rule.mode, v)) return false;
    char t[160];
    if (v.station) print(t, sizeof t, "Teleporting is off in this game: the forward station has to be moved by road");
    else print(t, sizeof t, "Teleporting is off in this game: first bring it within %.0f m of the forward station", near_by);
    ml->Toast(t);
    ml->Log(MOD, "respawn: %s of machine %d refused, %.0f m away", bring ? "bringing" : "sending back", m, away);
    return true;
}
void ordered(uintptr_t site, uintptr_t request) {
    const bool bring = at<uint8_t>(request, lock_at::kBring) != 0;
    const int m = target(site, request);
    const std::string row = m >= 0 ? row_of(site, m) : str(request);
    std::string name;
    if (row.empty() || at<uint8_t>(site, kUnderWay) || !vehicle(row, name)) return;
    if (m >= 0) { if (!bring) g_had.insert(row); return; }
    if (!bring) return;
    const bool again = g_had.count(row) || fn<int (*)(uintptr_t, int, uintptr_t)>(lock_at::kMine)(site, at<int>(site, lock_at::kPlayer), request) >= 0;
    arrivals(site);                                      // one that has just come is not to count as there before its price is taken
    if (g_rule.mode == kTeleAllowed) g_had.insert(row);
    else if (g_wait.size() < 16) g_wait.push_back({row, name, count_of(site, row), 0, again || std::any_of(g_wait.begin(), g_wait.end(), [&](const Wait& o) { return o.here && o.row == row; }), false});
}

// ---- the window
using AskFn = int (*)(int, int, int, int, double);
AskFn g_ask;
bool on_foot(uintptr_t site) {
    const uintptr_t in = ml->Controlled(site);
    return !in || in == machine(site, at<long long>(site, off::kWalkers) + g_player_no);
}
bool key_no(int why) {
    if (!g_at || !g_ready || g_off) return false;
    const bool foot = on_foot(g_at);
    if (!key_refused(g_rule.mode, why, !foot)) return false;
    static ULONGLONG said;
    if (const ULONGLONG ms = GetTickCount64(); ms >= said) {
        said = ms + 1500;
        ml->Toast(foot ? "Respawning is off in this game: walk, or get a lift" : "Respawning is off in this game: drive it, tow it or haul it");
    }
    return true;
}
bool key_no_safe(int why) { __try { return key_no(why); } __except (EXCEPTION_EXECUTE_HANDLER) { respawn_fault("the window", GetExceptionCode()); return false; } }
int on_ask(int why, int a, int b, int c, double fee) { return key_no_safe(why) ? 2 : g_ask(why, a, b, c, fee); }

// ---- the price
void tick(uintptr_t site, int player, ULONGLONG ms) {
    static ULONGLONG last;
    const double passed = last && ms > last ? std::min<double>((double)(ms - last), 250) / 1000 : 0;       // a pause does not cool it
    last = ms;
    if (!site) { put_away(); g_at = 0; g_our_fee = -1; g_wait.clear(); return; }        // that site's memory is gone
    const int loaded = at<int>(site, off::kLoadedTick);
    if (site != g_at || (!is_guest() && loaded != g_loaded_tick)) {
        if (site != g_at) g_our_fee = -1; else fee_back();
        put_away();
        g_at = site; g_loaded_tick = loaded; g_climb = {}; g_had.clear(); g_wait.clear(); g_paid = at<double>(site, kPaid);
    }
    g_player_no = player;
    if (at<uint8_t>(site, off::kResim)) return;
    if (g_rule.mode == kTeleAllowed) { fee_back(); g_wait.clear(); g_paid = at<double>(site, kPaid); return; }
    if (const double p = at<double>(site, kPaid); p != g_paid) { if (p > g_paid) g_climb.paid(); g_paid = p; }
    g_climb.play(g_rule, passed);
    float& fee = at<float>(site, kFee);
    if (g_our_fee < 0 || fee != g_our_fee) g_own_fee = fee;
    fee = g_our_fee = (float)respawn_price(g_rule, g_climb.steps);
    static ULONGLONG look;
    if (g_wait.empty() || ms < look) return;
    look = ms + 250;
    const bool busy = at<uint8_t>(site, kUnderWay) != 0; // the game is still at the last one
    if (!busy) { arrivals(site); for (Wait& o : g_wait) if (!o.done) o.done = ms; }
    const auto came = std::find_if(g_wait.begin(), g_wait.end(), [](const Wait& o) { return o.here; });
    if (came != g_wait.end()) {
        const Wait w = *came;
        g_wait.erase(came);
        g_had.insert(w.row);
        if (!w.again || g_rule.cost <= 0) return;
        const double took = fn<double (*)(uintptr_t)>(kCharge)(site);
        g_paid = at<double>(site, kPaid);
        if (took <= 0) return;
        g_climb.paid();
        ml->Log(MOD, "respawn: %s ordered again for %.0f", w.row.c_str(), took);
        ml->Toast((clip(w.name, 50) + " again: " + money(took) + ". The next one costs " + money(respawn_price(g_rule, g_climb.steps))).c_str());
    } else if (!busy) std::erase_if(g_wait, [&](const Wait& o) { return ms > o.done + 5000; });         // the game did not bring it: one that comes later is someone else's
}
bool board_hooked() { return lock_board_hooked(); }
}  // namespace

void respawn_start() {
    if (!ml->HookCall(MOD, kAskCall, kAsk, (void*)&on_ask, (void**)&g_ask)) g_why = "the respawn window could not be hooked";
    else if (!board_hooked()) g_why = "the station board's button could not be hooked";
    else g_ready = true;
    if (!g_ready) ml->Log(MOD, "respawn: %s: as the game has it", g_why);
}
void respawn_tick(uintptr_t site, int player, unsigned long long ms) {
    if (!g_ready) return;
    __try { tick(site, player, ms); } __except (EXCEPTION_EXECUTE_HANDLER) { respawn_fault("the tick", GetExceptionCode()); }
}
void respawn_game(const std::string& game) {
    if (game.empty() || game == g_game) return;
    g_game = game;
    const auto l = g_left.find(game);
    if (l == g_left.end()) return;
    const int cooled = g_rule.cool > 0 ? (int)std::min<ULONGLONG>((GetTickCount64() - l->second.at) / (g_rule.cool * 60000ull), 40) : 0;
    g_climb.steps = std::min(40, g_climb.steps + std::max(0, l->second.climb.steps - cooled));
    g_had.insert(l->second.had.begin(), l->second.had.end());
    g_left.erase(l);
}
void respawn_set(const RespawnRule& r) {
    if (r == g_rule) return;
    g_rule = sane(r);
    ml->Log(MOD, "respawn: teleporting %s, %d first, %d%% more each time, a step less every %d min", tele_word(g_rule.mode), g_rule.cost, g_rule.climb, g_rule.cool);
}
void respawn_stop() { if (g_ready) { g_ready = false; g_why = "Money Matters is off"; fee_back_safe(); } }
bool respawn_available(const char** why) { if (why) *why = g_ready ? "" : g_why; return g_ready; }
double respawn_next() { return respawn_price(g_rule, g_climb.steps); }
bool respawn_refuses(uintptr_t site, uintptr_t request) {
    if (!g_ready) return false;
    __try { return refuses(site, request); } __except (EXCEPTION_EXECUTE_HANDLER) { respawn_fault("an order", GetExceptionCode()); return false; }
}
void respawn_ordered(uintptr_t site, uintptr_t request) {
    if (!g_ready) return;
    __try { ordered(site, request); } __except (EXCEPTION_EXECUTE_HANDLER) { respawn_fault("an order", GetExceptionCode()); }
}
}  // namespace mm
