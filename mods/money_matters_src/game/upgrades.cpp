// Upgrades: a player pays for them out of their own account and they work on whatever machine that player drives. The
// numbers are the ones the game's drives and rams read every step. They lie in a block that all machines of a kind share in
// this game, so they are changed right before a step in which this player drives, and put back right after it: whatever
// another mod (Useful Functions) has set is the base, and it never sees ours. The other players' games never see the
// numbers, only how the machine moves. The host says whether and how far.
#include "mm.h"
#include "upgrades.h"
#include "../core/upgrade_rules.h"
#include <intrin.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <utility>

namespace mm {
namespace {
using namespace up_at;
uintptr_t in_game(uint32_t rva) { return (uintptr_t)ml->game + rva; }

bool g_up_ready;
const char* g_up_why = "not started";
int g_highest;                                           // the host's limit, 0 off
UpLoan g_loan;
uintptr_t g_up_site;
void up_fault(const char* where, unsigned long code) {   // only the upgrades go off
    if (!g_up_ready) return;
    g_up_ready = false;
    g_up_why = "they switched themselves off after a fault";
    ml->Log(MOD, "upgrades: fault 0x%08lX in %s: off until the next start", code, where);
}

// ---- the record of what was bought
UpRecord g_ups;
bool g_ups_known, g_ups_dirty;
ULONGLONG g_ups_at;
std::wstring ups_file() {
    wchar_t p[MAX_PATH + 1];
    DWORD n = GetModuleFileNameW(nullptr, p, MAX_PATH);
    while (n && p[n - 1] != L'\\') n--;
    return std::wstring(p, n) + L"mod_configs\\money_matters_upgrades_" + std::to_wstring(strtoull(g_me.c_str(), nullptr, 10) & 0xFFFFFFFF) + L".txt";
}
bool save_ups() {
    const std::wstring path = ups_file(), tmp = path + L".tmp";
    const std::string text = write_ups(g_ups);
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD put = 0;
    const bool ok = h != INVALID_HANDLE_VALUE && WriteFile(h, text.data(), (DWORD)text.size(), &put, nullptr) && put == text.size() && FlushFileBuffers(h);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    return ok && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
}
void load_ups() {
    const std::wstring path = ups_file();
    std::ifstream f(path.c_str(), std::ios::binary);
    std::stringstream s;
    if (f) s << f.rdbuf();
    else {
        if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return;       // there, but held by someone: again later
        const DWORD e = GetLastError();
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return;
    }
    if (f.bad()) return;
    g_ups_known = read_ups(s.str(), g_ups);
    static bool said;
    if (!g_ups_known && !said) { said = true; ml->Log(MOD, "upgrades: the record is not one of ours: left alone, nothing can be bought"); }
}
bool account_written(uint64_t& when) {                   // when the game last wrote the account down, 0 never. False: cannot say
    when = 0;
    if (!at<uint8_t>(in_game(kPlayerDirMade))) return false;
    const std::string dir = str(in_game(kPlayerDir));
    if (dir.empty()) return false;
    std::wstring w(dir.size(), 0);
    w.resize(MultiByteToWideChar(CP_UTF8, 0, dir.data(), (int)dir.size(), w.data(), (int)w.size()));
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW((w + L"/owned.toml").c_str(), GetFileExInfoStandard, &a)) return GetLastError() == ERROR_FILE_NOT_FOUND;
    when = (uint64_t)a.ftLastWriteTime.dwHighDateTime << 32 | a.ftLastWriteTime.dwLowDateTime;
    return true;
}
bool g_fresh = true;                                     // a game has begun: its account came out of the file
void keep_record() {
    if (g_me.empty() || GetTickCount64() < g_ups_at) return;
    g_ups_at = GetTickCount64() + 5000;
    if (!g_ups_known) load_ups();
    if (!g_ups_known) return;
    if (!g_ups.unsaved.empty()) {
        uint64_t when;
        if (!account_written(when)) return;              // later: a fresh game's shop stays shut until then
        if (up_confirm(g_ups, when)) g_ups_dirty = true;
    }
    if (g_fresh)
        for (const UpUnsaved& u : up_drop_unsaved(g_ups)) {
            g_ups_dirty = true;
            ml->Log(MOD, "upgrades: %s level %d is gone, the game never saved that %.0f was paid for it", up_kind(u.kind).id, u.level, u.price);
            ml->Toast((std::string(up_kind(u.kind).name) + " level " + std::to_string(u.level) + " was not saved before the game closed: your money is back").c_str());
        }
    g_fresh = false;
    if (g_ups_dirty && save_ups()) g_ups_dirty = false;
}

// ---- the machine
struct Drive { uintptr_t block = 0, spec = 0, road = 0; uint32_t vtable = 0; };
Drive drive_of(uintptr_t machine) {
    if (!machine) return {};
    const uintptr_t vt = at<uintptr_t>(machine) - (uintptr_t)ml->game;
    for (const Model& k : kModels) {
        if (vt != k.vtable) continue;
        const uintptr_t block = at<uintptr_t>(machine, k.holder);
        if (!block) return {};
        Drive d{block, block + k.spec, k.road ? block + k.road : 0, k.vtable};
        if (k.vtable == kModded && !at<uint8_t>(block, kHasRoad)) d.road = 0;
        return d;
    }
    return {};                                           // on foot, a trailer, a bike
}
bool alive(uintptr_t site, uintptr_t block) {            // some machine on this site still uses that block
    const List m = at<List>(site, off::kMachines);
    if (!m.p || m.n > 4096) return false;
    for (uint64_t i = 0; i < m.n; i++) if (drive_of(at<uintptr_t>(m.p + i * 8)).block == block) return true;
    return false;
}
int level_used(Up k) { return g_highest > 0 && g_ups_known ? std::min(g_ups.level[(int)k], g_highest) : 0; }
bool has(uintptr_t block, uint32_t o) { return block && at<float>(block, o) > 0; }
uint64_t rams(const Drive& d) {
    if (d.vtable != kModded) return 0;
    const List r = at<List>(d.block, kRams);
    return r.p && r.n <= 64 ? r.n : 0;
}
bool by_seat(const Drive& d) { return d.vtable == kExcavator || d.vtable == kLoader; }    // their arms go by the seat's setting
bool g_seat_in;
bool fits(Up k, const Drive& d) {
    if (!d.spec) return false;
    switch (k) {
    case Up::Engine: return has(d.spec, d.road ? kTorque : kPower);
    case Up::Pull: return !d.road && has(d.spec, kRimpull);
    case Up::Speed: return d.road ? has(d.road, kMaxSpeed) && has(d.spec, kDiff) : has(d.spec, kTopSpeed);
    case Up::Brakes: return has(d.road, kBrake);
    case Up::Response: return !d.road && (has(d.spec, kRise) || has(d.spec, kStroke));
    case Up::Starter: return has(d.spec, kStart);
    case Up::Hydraulics: if (by_seat(d)) return g_seat_in; [[fallthrough]];
    case Up::Force:
        if (rams(d)) return true;
        for (const Arm& a : kArms) if (a.vtable == d.vtable && a.force == (k == Up::Force)) return true;
        return false;
    }
    return false;
}
Drive g_in;                                              // what this player drives now, for the panel
struct Shown { float was, now; } g_shown[kUps];          // its own number and ours, 0 where there is no single one
float g_seat = 1;                                        // what the seat's hydraulic speed is multiplied with
std::string figures(int k) {
    const Shown& s = g_shown[k];
    if (!(s.was > 0) || !std::isfinite(s.now)) return "";
    static constexpr struct { float by; const char* unit; int digits; } as[kUps] = {{0.001f, "kW", 0}, {0.001f, "kN", 0}, {3.6f, "km/h", 0}, {1, "N m", 0}, {1, "s", 2}, {1, "s", 2}, {0, "", 0}, {0, "", 0}};
    const bool torque = k == (int)Up::Engine && g_in.road;
    const float by = torque ? 1 : as[k].by;
    char t[64];
    snprintf(t, sizeof t, "%.*f to %.*f %s", as[k].digits, s.was * by, as[k].digits, s.now * by, torque ? "N m" : as[k].unit);
    return t;
}
// before a step: what this player drives now, with what was bought for it
void lend(uintptr_t site) {
    int me = 0;
    ml->Session(&me);
    const uintptr_t m = site == g_up_site ? ml->Controlled(site) : 0;
    Drive d = m ? drive_of(m) : Drive{};
    if (d.spec && ml->Simulator(site, m) != me) d = {};  // someone else's game moves it: a passenger
    if (d.spec && !alive(site, d.block)) d = {};
    const bool other = d.block != g_in.block;
    g_in = d;
    g_seat = 1;
    memset(g_shown, 0, sizeof g_shown);
    if (!d.spec) return;
    double f[kUps];
    bool any = false;
    static double said[kUps];
    bool news = other;
    for (int i = 0; i < kUps; i++) {
        f[i] = fits((Up)i, d) ? up_factor((Up)i, level_used((Up)i)) : 1;
        any |= f[i] != 1; news |= f[i] != said[i]; said[i] = f[i];
    }
    std::vector<UpWant> w;
    auto want = [&](uintptr_t block, uint32_t o, double factor) { w.push_back({&at<float>(block, o), factor}); };
    auto show = [&](Up k, uintptr_t block, uint32_t o) { if (const float v = at<float>(block, o); fits(k, d)) g_shown[(int)k] = {v, (float)(v * f[(int)k])}; };
    const double engine = f[(int)Up::Engine], fast = f[(int)Up::Speed], quick = f[(int)Up::Response], arm = f[(int)Up::Hydraulics], force = f[(int)Up::Force];
    show(Up::Starter, d.spec, kStart);
    want(d.spec, kStart, f[(int)Up::Starter]);
    if (d.road) {                                        // faster: a longer final gear, and the torque to pull as before
        show(Up::Engine, d.spec, kTorque); show(Up::Speed, d.road, kMaxSpeed); show(Up::Brakes, d.road, kBrake);
        want(d.spec, kTorque, engine * fast);
        want(d.spec, kDiff, 1 / fast);
        want(d.road, kMaxSpeed, fast);
        want(d.road, kBrake, f[(int)Up::Brakes]);
    } else {
        show(Up::Engine, d.spec, kPower); show(Up::Pull, d.spec, kRimpull); show(Up::Speed, d.spec, kTopSpeed); show(Up::Response, d.spec, has(d.spec, kRise) ? kRise : kStroke);
        want(d.spec, kPower, engine);
        want(d.spec, kRimpull, f[(int)Up::Pull]);
        want(d.spec, kTopSpeed, fast);
        want(d.spec, kRise, quick);
        want(d.spec, kStroke, quick);
    }
    for (const Arm& a : kArms) if (a.vtable == d.vtable) want(d.block, a.at, a.force ? force : arm);
    const uintptr_t first = at<uintptr_t>(d.block, kRams);
    for (uint64_t i = 0, n = rams(d); i < n; i++) {
        want(first + i * kRamSize, kRamRate, arm);
        want(first + i * kRamSize, kRamForce, force);
    }
    if (by_seat(d)) g_seat = (float)arm;
    g_loan.lend(d.block, w);
    if (news && any) {
        char name[96] = "";
        ml->MachineName(m, name, sizeof name);
        std::string s;
        for (int i = 0; i < kUps; i++) if (f[i] != 1) s += std::string(s.empty() ? "" : ", ") + up_effect((Up)i, level_used((Up)i)) + (figures(i).empty() ? "" : " (" + figures(i) + ")");
        ml->Log(MOD, "upgrades: in %s: %s", name, s.c_str());
    }
}
void back(uintptr_t site) { if (g_loan.out()) g_loan.give_back([&](uintptr_t b) { return alive(site, b); }); }
void safe_lend(uintptr_t site) { __try { lend(site); } __except (EXCEPTION_EXECUTE_HANDLER) { up_fault("lending", GetExceptionCode()); } }
void safe_back(uintptr_t site) { __try { back(site); } __except (EXCEPTION_EXECUTE_HANDLER) { up_fault("giving back", GetExceptionCode()); } }
using StepFn = uint64_t (*)(uintptr_t);
StepFn g_step[2];
template <int K> uint64_t on_step(uintptr_t site) {
    safe_back(site);                                     // what waited since a block was gone
    if (g_up_ready && !g_off) safe_lend(site); else g_seat = 1;
    const uint64_t r = g_step[K](site);
    safe_back(site);
    return r;
}
// the main loop asks for the settings to read one number: the seat's hydraulic speed for the kind of machine driven, 0 for
// "as it comes", which lies in the caller's frame. It gets a sheet with that number multiplied
using SeatFn = uintptr_t (*)();
SeatFn g_settings;
uintptr_t seat_sheet(uintptr_t real, const float* usual) {
    static float sheet[kSeatFirst / 4 + 256];
    __try {
        const float f = g_seat, u = *usual;
        if (f == 1 || !g_up_ready || g_off || !(u >= 0.1f && u <= 10)) return real;
        for (int i = 0; i < kSeatKinds; i++) {
            const float v = at<float>(real, kSeatFirst + i * 4);
            sheet[kSeatFirst / 4 + i] = (v > 0 ? std::clamp(v, 0.5f, 3.0f) : u) * f;
        }
        return (uintptr_t)sheet;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return real; }
}
__declspec(noinline) uintptr_t on_settings() {
    const float* usual = (const float*)((uintptr_t)_AddressOfReturnAddress() + 8 + kSeatUsual);
    return seat_sheet(g_settings(), usual);
}

// ---- buying
int g_wish = -1;
UpAsk ask(uintptr_t site, Up k) {
    UpAsk a;
    a.host = g_highest; a.level = g_ups.level[(int)k]; a.known = g_ups_known;
    if (!site) return a;
    a.real = at<uint8_t>(site, kReal) && !at<uint8_t>(site, kEditor);
    a.busy = at<float>(site, kAwaited) > 0;              // the game's own shop waits then, too
    a.account = at<double>(site, kAccount);
    return a;
}
std::string why_not(uintptr_t site, Up k) {
    if (!site) return "Only in a game";
    return up_refusal(k, ask(site, k));
}
void buy(uintptr_t site) {
    if (g_wish < 0 || at<uint8_t>(site, off::kResim)) return;             // while the game replays ticks: the next one
    const Up k = (Up)std::exchange(g_wish, -1);
    if ((int)k >= kUps) return;
    if (const std::string no = why_not(site, k); !no.empty()) { ml->Toast((std::string(up_kind(k).name) + ": " + no).c_str()); return; }
    const int level = g_ups.level[(int)k] + 1;
    const double price = up_kind(k).price[level - 1];
    uint64_t when;                                       // the file's own date, not the clock: a clock can be set back
    if (!account_written(when)) { ml->Toast("Not bought: the game's account file cannot be read. You keep your money."); return; }
    up_add(g_ups, k, price, when);
    if (!save_ups()) {                                   // first the record, then the money
        up_undo(g_ups, k);
        g_ups_dirty = true;
        ml->Toast("Not bought: the record cannot be written. You keep your money.");
        return;
    }
    double& account = at<double>(site, kAccount);        // as the shop, a delivery and a recovery do it: the game saves it from here
    account -= price;
    ml->Log(MOD, "upgrades: %s level %d bought for %.0f at tick %d, %.2f left", up_kind(k).id, level, price, at<int>(site, off::kTick), account);
    ml->Toast((std::string(up_kind(k).name) + " level " + std::to_string(level) + " bought: " + up_effect(k, level)).c_str());
}

int g_was_tick, g_was_loaded;
void up_tick(uintptr_t site, bool guest) {
    if (!site) {                                         // the menu: the last site's memory is not looked at any more
        if (g_up_site) g_ups_at = 0;
        g_up_site = 0; g_in = {}; g_seat = 1; g_wish = -1; g_fresh = true;
        keep_record();                                   // before a game is loaded and saved again
        return;
    }
    const int t = at<int>(site, off::kTick), loaded = at<int>(site, off::kLoadedTick);
    if (site != g_up_site || (!guest && (loaded != g_was_loaded || t < g_was_tick - 120))) { g_fresh = true; g_ups_at = 0; }
    g_up_site = site; g_was_tick = t; g_was_loaded = loaded;
    keep_record();
    if (!g_fresh) buy(site);
}
}  // namespace

uintptr_t seat_for_test(uintptr_t real, const float* usual) { return seat_sheet(real, usual); }
void upgrades_start() {
    if (ml->version < 5 || !ml->Simulator || !ml->Session || !ml->Controlled) g_up_why = "the mod loader is too old";
    else {
        int in = ml->HookCall(MOD, rva::kStepCalls[0], rva::kStep, (void*)&on_step<0>, (void**)&g_step[0]);
        in += ml->HookCall(MOD, rva::kStepCalls[1], rva::kStep, (void*)&on_step<1>, (void**)&g_step[1]);
        g_seat_in = ml->HookCall(MOD, rva::kSeatCall, rva::kSeatSettings, (void*)&on_settings, (void**)&g_settings) != 0;
        if (in == 2) g_up_ready = true; else g_up_why = "the game's step could not be hooked";
        if (!g_seat_in) ml->Log(MOD, "upgrades: no hydraulic speed for the game's own excavator and loader");
    }
    if (!g_up_ready) ml->Log(MOD, "upgrades: %s: off", g_up_why);
}
void upgrades_tick(uintptr_t site, bool guest) {
    if (!g_up_ready) return;
    __try { up_tick(site, guest); }
    __except (EXCEPTION_EXECUTE_HANDLER) { up_fault("the tick", GetExceptionCode()); }
}
void upgrades_stop() {                                   // a step under way gives back what it has at its end
    if (!g_up_ready) return;
    g_up_ready = false;
    g_up_why = "Money Matters is off";
}
void upgrades_set(int highest) {
    highest = std::clamp(highest, 0, kUpLevels);
    if (highest == g_highest) return;
    g_highest = highest;
    if (highest) ml->Log(MOD, "upgrades: on, up to level %d", highest); else ml->Log(MOD, "upgrades: off");
}
bool upgrades_available(const char** why) {
    const char* w = !g_up_ready ? g_up_why : g_highest <= 0 ? "they are not switched on in this game" : "";
    if (why) *why = w;
    return !*w;
}
bool upgrades_levels(int (&level)[8]) {
    static_assert(kUps == 8);
    if (!g_up_ready || !g_ups_known) return false;
    for (int i = 0; i < kUps; i++) level[i] = g_ups.level[i];
    return true;
}
int upgrades_highest() { return g_up_ready ? g_highest : 0; }
void upgrades_buy(int kind) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    if (g_up_ready && kind >= 0 && kind < kUps) g_wish = kind;
}
static void fill_lines(std::vector<UpgradeLine>& v) {
    for (int i = 0; i < kUps; i++) {
        const Up k = (Up)i;
        UpgradeLine u;
        u.name = up_kind(k).name;
        u.level = g_ups.level[i];
        u.used = level_used(k);
        u.effect = up_effect(k, u.used);
        u.here = figures(i);
        for (int l = 0; l < kUpLevels; l++) (l < u.level ? u.paid : u.left) += up_kind(k).price[l];
        if (u.level < kUpLevels) { u.next = up_effect(k, u.level + 1); u.price = up_kind(k).price[u.level]; }
        u.why = why_not(g_up_site, k);
        u.can_buy = u.why.empty();
        u.fits = !g_in.spec || fits(k, g_in);
        v.push_back(u);
    }
}
static void fill_safe(std::vector<UpgradeLine>& v) {
    __try { fill_lines(v); } __except (EXCEPTION_EXECUTE_HANDLER) { up_fault("the list", GetExceptionCode()); }
}
bool account_date(uint64_t& when) { return account_written(when); }
std::vector<UpgradeLine> upgrades_list() {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    std::vector<UpgradeLine> v;
    if (g_up_ready) fill_safe(v);
    return v;
}
}  // namespace mm
