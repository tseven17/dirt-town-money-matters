// The host's rule for respawning: as the game has it, at a cost that climbs, or not at all. Backspace opens a window that
// one call draws, so a refusal answers "cancel" in its place. The station board's orders come through lock.cpp's hook. The
// price is the game's own recovery fee, set to ours: its windows show it and its own code takes it. Each game holds its own player to it.
#include "mm.h"
#include "plain.h"
#include "respawn.h"
#include "lock.h"
#include <map>
#include <utility>

namespace mm {
namespace {
using namespace respawn_at;
template <class F> F fn(uint32_t rva) { return (F)((uintptr_t)ml->game + rva); }

RespawnRule g_rule;
Climb g_climb;
bool g_ready;
const char* g_why = TrMark("not started");
uintptr_t g_at;                                          // the site
int g_player_no, g_loaded_tick;
float g_own_fee, g_our_fee = -1;                         // the map's own; what stands there because of us, -1 nothing
double g_paid;
bool g_look_again;                                       // the mod was off: what was paid for meanwhile does not raise the price

std::string g_game;                                      // as a guest: the host's game
struct Left { Climb climb; ULONGLONG at; };
std::map<std::string, Left> g_left;                      // games of others left in this session
void put_away() {
    if (!g_game.empty()) g_left[g_game] = {g_climb, GetTickCount64()};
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
    g_why = TrMark("the rule switched itself off after a fault");
    ml->Log(MOD, "respawn: fault 0x%08lX in %s: as the game has it until the next start", code, where);
}
uintptr_t machine(uintptr_t site, long long n) {
    const List l = at<List>(site, off::kMachines);
    return l.p && n >= 0 && (uint64_t)n < l.n ? at<uintptr_t>(l.p + n * 8) : 0;
}
std::string row_of(uintptr_t site, long long n) { return machine(site, n) ? row_text(fn<uintptr_t (*)(uintptr_t, uint64_t)>(kClass)(site, n)) : ""; }
int target(uintptr_t site, uintptr_t request) {          // the machine on the map an order is about, -1 a new one
    if (const int m = at<int>(request, lock_at::kMachine); m >= 0) return m;
    if (at<uint8_t>(request, lock_at::kFresh)) return -1;
    return fn<int (*)(uintptr_t, int, uintptr_t)>(lock_at::kMine)(site, at<int>(site, lock_at::kPlayer), request);
}

// ---- the board
bool refuses(uintptr_t site, uintptr_t request) {
    if (g_rule.mode == kTeleAllowed) return false;
    const bool bring = at<uint8_t>(request, lock_at::kBring) != 0;
    const int m = target(site, request);
    if (m < 0 || !machine(site, m)) return false;
    Move v;
    v.back = !bring;
    v.moves = !bring || at<uint8_t>(request, kToStation);
    v.station = row_of(site, m) == "forward_station";
    const double away = fn<double (*)(uintptr_t, uint64_t, bool)>(kAway)(site, m, true), near_by = at<float>(site, kFreeWithin);
    v.field = away < 0 || away > near_by;
    v.task = fn<bool (*)(uintptr_t, uint64_t)>(kTaskHolds)(site, m);
    if (!move_refused(g_rule.mode, v)) return false;
    char t[300];
    if (g_rule.mode == kTelePaid) print(t, sizeof t, Tr("Respawning costs money in this game: first bring it within %.0f m of the forward station"), near_by);
    else if (v.station) print(t, sizeof t, Tr("Teleporting is off in this game: the forward station has to be moved by road"));
    else print(t, sizeof t, Tr("Teleporting is off in this game: first bring it within %.0f m of the forward station"), near_by);
    t7lang::Toast(ml, t);
    ml->Log(MOD, "respawn: %s of machine %d refused, %.0f m away", bring ? "bringing" : "sending back", m, away);
    return true;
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
        t7lang::Toast(ml, foot ? Tr("Respawning is off in this game: walk, or get a lift") : Tr("Respawning is off in this game: drive it, tow it or haul it"));
    }
    return true;
}
bool key_no_safe(int why) { __try { return key_no(why); } __except (EXCEPTION_EXECUTE_HANDLER) { respawn_fault("the window", GetExceptionCode()); return false; } }
int on_ask(int why, int a, int b, int c, double fee) { if (!t7keys::On()) return g_ask(why, a, b, c, fee); return key_no_safe(why) ? 2 : g_ask(why, a, b, c, fee); }

// ---- the price
void tick(uintptr_t site, int player, ULONGLONG ms) {
    static ULONGLONG last;
    const double passed = last && ms > last ? std::min<double>((double)(ms - last), 250) / 1000 : 0;       // a pause does not cool it
    last = ms;
    if (!site) { put_away(); g_at = 0; g_our_fee = -1; return; }        // that site's memory is gone
    const int loaded = at<int>(box(site, off::kStartBox), off::kLoadedTick);
    if (site != g_at || (!is_guest() && loaded != g_loaded_tick)) {
        if (site != g_at) g_our_fee = -1; else fee_back();
        put_away();
        g_at = site; g_loaded_tick = loaded; g_climb = {}; g_paid = at<double>(box(site, off::kAccountBox), kPaid);
    }
    if (std::exchange(g_look_again, false)) g_paid = at<double>(box(site, off::kAccountBox), kPaid);
    g_player_no = player;
    if (at<uint8_t>(site, off::kResim)) return;
    if (g_rule.mode == kTeleAllowed) { fee_back(); g_paid = at<double>(box(site, off::kAccountBox), kPaid); return; }
    if (const double p = at<double>(box(site, off::kAccountBox), kPaid); p != g_paid) { if (p > g_paid) g_climb.paid(); g_paid = p; }
    g_climb.play(g_rule, passed);
    float& fee = at<float>(site, kFee);
    if (g_our_fee < 0 || fee != g_our_fee) g_own_fee = fee;
    fee = g_our_fee = (float)respawn_price(g_rule, g_climb.steps);
}
}  // namespace

void respawn_start() {
    if (!ml->HookCall(MOD, kAskCall, kAsk, (void*)&on_ask, (void**)&g_ask)) g_why = TrMark("the respawn window could not be hooked");
    else if (!lock_board_hooked()) g_why = TrMark("the station board's button could not be hooked");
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
    g_left.erase(l);
}
void respawn_set(const RespawnRule& r) {
    if (r == g_rule) return;
    g_rule = sane(r);
    ml->Log(MOD, "respawn: teleporting %s, %d first, %d%% more each time, a step less every %d min", tele_word(g_rule.mode), g_rule.cost, g_rule.climb, g_rule.cool);
}
void respawn_rest(uintptr_t site) {
    g_look_again = true;
    if (site && site == g_at) fee_back_safe(); else g_our_fee = -1;
}
void respawn_stop() { if (g_ready) { g_ready = false; g_why = TrMark("Money Matters is off"); fee_back_safe(); } }
bool respawn_available(const char** why) { if (why) *why = g_ready ? "" : g_why; return g_ready; }
double respawn_next() { return respawn_price(g_rule, g_climb.steps); }
bool respawn_refuses(uintptr_t site, uintptr_t request) {
    if (!g_ready) return false;
    __try { return refuses(site, request); } __except (EXCEPTION_EXECUTE_HANDLER) { respawn_fault("an order", GetExceptionCode()); return false; }
}
}  // namespace mm
