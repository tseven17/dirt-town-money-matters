// upgrades.cpp against a made-up game image
#include "mm.h"
#include "upgrades.h"
#include "boxes.h"
#include "read_file.h"
#include <thread>
#include <locale.h>
#include <cstdarg>
#include <functional>
#include <filesystem>
#include <fstream>
#include <sstream>
namespace fs = std::filesystem;
namespace mm {
const MLApi* ml; bool g_off; std::string g_me = "76561198000000123", g_name; std::recursive_mutex g_lock; static bool watched = true;
bool account_watched() { return watched; }
void fault(const char*, unsigned long) { g_off = true; }
std::string str(uintptr_t t) { const Text& s = at<Text>(t); return s.p && s.n < 512 ? std::string(s.p, (size_t)s.n) : std::string(); }
}
using namespace mm; using namespace up_at;
static int fails; static std::string toast;
#define CHECK(x) do { if (!(x)) { fails++; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)
static uintptr_t site, seat; static int simulator, player;
static uint8_t *img;
static void lg(const char*, const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); puts(""); va_end(a); }
static void tst(const char* t) { toast = t; }
static uintptr_t ctl(uintptr_t) { return seat; }
static int sim(uintptr_t, uintptr_t) { return simulator; }
static int ses(int* p) { if (p) *p = player; return player != 0; }
static uintptr_t mem(size_t n) { return (uintptr_t)calloc(1, n); }
static uintptr_t machine(int kind, uintptr_t block) { uintptr_t m = mem(0x3000); at<uintptr_t>(m) = (uintptr_t)img + kModels[kind].vtable; at<uintptr_t>(m, kModels[kind].holder) = block; return m; }
static uint64_t (*step_)(uintptr_t); static uintptr_t (*settings_)(); static int hooks_in = 1;
static std::function<void()> inside;                     // what the game's step sees
static uint64_t game_step(uintptr_t s) { upgrades_tick(s, false); if (inside) inside(); return 77; }
static uint8_t real_settings[0x400]; static uintptr_t game_settings() { return (uintptr_t)real_settings; }
static int hook(const char*, uint32_t at_, uint32_t, void* fn, void** orig) {
    if (at_ == rva::kSeatCall) { settings_ = (uintptr_t(*)())fn; *orig = (void*)&game_settings; }
    else { step_ = (uint64_t(*)(uintptr_t))fn; *orig = (void*)&game_step; }
    return hooks_in;
}
static void ticks(int n) { for (int i = 0; i < n; i++) { at<int>(site, off::kTick)++; if (step_(site) != 77) fails++; } }
static fs::path dir;
static std::string slurp(const fs::path& p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
namespace mm { uintptr_t seat_for_test(uintptr_t real, const float* usual); }
static bool is(float a, double b) { return a > b * 0.9999 && a < b * 1.0001; }
static HANDLE hold(const fs::path& p) { return CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); }      // as a scanner or a backup does
int main(int argc, char** argv) {
    setlocale(LC_ALL, "de-DE");                          // writes 1,5: the record must not
    static MLApi api = {}; api.version = 5; api.Log = lg; api.Toast = tst; api.Controlled = ctl; api.Simulator = sim; api.Session = ses; api.HookCall = hook; api.MachineName = [](uintptr_t, char* o, int n) { return snprintf(o, n, "a machine"); }; ml = &api;
    img = (uint8_t*)VirtualAlloc(nullptr, 0x2100000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); api.game = img;
    site = mem(0x30000); make_boxes(site);
    const uint32_t kBlade = kArms[0].at, kBladeForce = kArms[3].at, kLoaderArm = kArms[11].at, kTruckRoad = kModels[2].road, kModRoad = kModels[0].road;
    dir = fs::path(argv[0]).parent_path() / "mod_configs"; if (argc == 1) fs::remove_all(dir); fs::create_directories(dir);
    const fs::path file = dir / "money_matters_upgrades_39734395.txt";
    // a dozer block shared by two, a truck, a mod's machine with rams, the game's loader
    const uintptr_t db = mem(0x2000), tb = mem(0x2000), mb = mem(0x2000), lb = mem(0x2000), rb = mem(0x300);
    const uintptr_t ds = db + 0x70, ts = tb, ms = mb + 0xA0;
    at<float>(ds, kPower) = 150000; at<float>(ds, kRimpull) = 390000; at<float>(ds, kTopSpeed) = 2.6f; at<float>(ds, kStroke) = 0.4f; at<float>(ds, kStart) = 0.83f; at<float>(db, kBlade) = 0.5f; at<float>(db, kBladeForce) = 180000;
    at<float>(ts, kTorque) = 650; at<float>(ts, kDiff) = 4; at<float>(ts, kStart) = 1.4f; at<float>(tb + kTruckRoad, kBrake) = 5000; at<float>(tb + kTruckRoad, kMaxSpeed) = 28;
    at<float>(ms, kTorque) = 1000; at<float>(ms, kDiff) = 5; at<float>(mb + kModRoad, kBrake) = 9000; at<float>(mb + kModRoad, kMaxSpeed) = 20; at<uint8_t>(mb, kHasRoad) = 1;
    at<List>(mb, kRams) = {rb, 3}; for (int i = 0; i < 3; i++) { at<float>(rb + i * kRamSize, kRamRate) = 0.4f; at<float>(rb + i * kRamSize, kRamForce) = i == 2 ? 0 : 1500000.f; }
    at<float>(lb, kPower) = 200000; at<float>(lb, kLoaderArm) = 278600;
    const uintptr_t d1 = machine(1, db), d2 = machine(1, db), t1 = machine(2, tb), m1 = machine(0, mb), l1 = machine(5, lb);
    static uintptr_t list[5] = {d1, d2, t1, m1, l1}; at<List>(site, off::kMachines) = {(uintptr_t)list, 5};
    at<uint8_t>(box(site, off::kStartBox), kReal) = 1; double& account = at<double>(box(site, off::kAccountBox), kAccount); account = 1000000;
    float seen = 0; float* look = &at<float>(ds, kPower);
    inside = [&] { seen = *look; };
    auto power = [&] { return at<float>(ds, kPower); };
    auto in_step = [&](float* p) { look = p; ticks(1); return seen; };
    auto buys = [&](int k, int n) { for (int i = 0; i < n; i++) { upgrades_buy(k); ticks(1); } };

    if (argc > 1) {                                      // the next start
        upgrades_start(); upgrades_set(10); ticks(1); CHECK(upgrades_list()[1].level == 1 && slurp(file).find("level\tpull\t1") != std::string::npos && slurp(file).find("unsaved") == std::string::npos && !fs::exists(file.string() + ".paid"));
        return fails;
    }
    const char* why; CHECK(!upgrades_available(&why)); hooks_in = 0; upgrades_start(); CHECK(!upgrades_available(&why)); puts(why); hooks_in = 1; upgrades_start(); CHECK(!upgrades_available(&why) && *why);
    float *dp = &at<float>(ds, kPower);
    seat = d1; ticks(5); upgrades_buy(0); ticks(1);
    CHECK(account == 1000000 && in_step(dp) == 150000 && !fs::exists(file)); puts(toast.c_str());       // off: nothing
    upgrades_set(10); CHECK(upgrades_available());
    upgrades_buy(0); ticks(1); puts(toast.c_str());
    CHECK(account == 960000 && is(in_step(dp), 157500) && power() == 150000 && slurp(file).find("unsaved\tengine\t1") != std::string::npos);     // in the step ours, after it the machine's own
    upgrades_buy(0); ticks(3); CHECK(account == 908000 && is(seen, 165000) && power() == 150000);
    CHECK(upgrades_list().size() == 8 && upgrades_list()[0].level == 2 && upgrades_list()[0].can_buy && upgrades_list()[3].fits == false && upgrades_list()[0].here == "150 to 165 kW"); puts(upgrades_list()[0].here.c_str());
    upgrades_set(1); CHECK(is(in_step(dp), 157500)); upgrades_buy(0); ticks(1); CHECK(account == 908000); puts(toast.c_str());
    upgrades_set(0); CHECK(in_step(dp) == 150000); upgrades_set(10);
    // out, a passenger, another one of the kind
    seat = 0; CHECK(in_step(dp) == 150000); seat = d2; CHECK(is(in_step(dp), 165000)); simulator = 2; CHECK(in_step(dp) == 150000); simulator = 0;
    // Useful Functions sets another number between two steps, now and then: ours goes on top, and it finds its own again
    for (int i = 0; i < 50; i++) { at<float>(ds, kPower) = 450000; CHECK(is(in_step(dp), 495000) && power() == 450000); }
    at<float>(ds, kPower) = 150000; CHECK(is(in_step(dp), 165000));
    // blade: speed and strength
    account = 1e7; buys(6, 2); buys(7, 3); CHECK(is(in_step(&at<float>(db, kBlade)), 0.55) && is(in_step(&at<float>(db, kBladeForce)), 207000) && at<float>(db, kBlade) == 0.5f && at<float>(db, kBladeForce) == 180000);
    // a truck: faster with the same pull
    seat = t1; buys(2, 1); buys(3, 1);
    CHECK(is(in_step(&at<float>(tb + kTruckRoad, kMaxSpeed)), 28 * 1.05) && is(in_step(&at<float>(ts, kDiff)), 4 / 1.05) && is(in_step(&at<float>(ts, kTorque)), 650 * 1.1 * 1.05) && is(in_step(&at<float>(tb + kTruckRoad, kBrake)), 5250) && in_step(dp) == 150000);
    CHECK(at<float>(ts, kTorque) == 650 && at<float>(ts, kDiff) == 4 && at<float>(tb + kTruckRoad, kBrake) == 5000);
    // a mod's machine: each of its rams
    seat = m1; CHECK(is(in_step(&at<float>(rb + kRamSize, kRamRate)), 0.44) && is(in_step(&at<float>(rb + kRamSize, kRamForce)), 1725000) && in_step(&at<float>(rb + 2 * kRamSize, kRamForce)) == 0 && at<float>(rb, kRamRate) == 0.4f && is(in_step(&at<float>(mb + kModRoad, kBrake)), 9450));
    CHECK(upgrades_list()[6].fits && upgrades_list()[7].fits);
    // the game's loader: its arm by the seat's setting, "as it comes" or set by the player; everyone else gets the real sheet
    seat = l1; ticks(1); CHECK(is(in_step(&at<float>(lb, kLoaderArm)), 278600 * 1.15) && at<float>(lb, kLoaderArm) == 278600);
    float usual = 1.2f; at<float>((uintptr_t)real_settings, kSeatFirst + 4) = 2;
    const uintptr_t sheet = seat_for_test((uintptr_t)real_settings, &usual);
    CHECK(sheet != (uintptr_t)real_settings && is(at<float>(sheet, kSeatFirst), 1.32) && is(at<float>(sheet, kSeatFirst + 4), 2.2) && at<float>((uintptr_t)real_settings, kSeatFirst) == 0);
    usual = NAN; CHECK(seat_for_test((uintptr_t)real_settings, &usual) == (uintptr_t)real_settings); usual = 1; seat = m1; ticks(1); CHECK(seat_for_test((uintptr_t)real_settings, &usual) == (uintptr_t)real_settings);
    seat = 0; ticks(1); account = 865000;
    // not enough, a delivery awaited, a test drive, ticks replayed, a record that cannot be written: the money stays
    const double had = account;
    account = 10; upgrades_buy(1); ticks(1); CHECK(account == 10); puts(toast.c_str()); account = had;
    at<float>(box(site, off::kShopBox), kAwaited) = 5; upgrades_buy(1); ticks(1); CHECK(account == had); at<float>(box(site, off::kShopBox), kAwaited) = 0;
    at<uint8_t>(box(site, off::kStartBox), kReal) = 0; upgrades_buy(1); ticks(1); CHECK(account == had); at<uint8_t>(box(site, off::kStartBox), kReal) = 1;
    at<uint8_t>(site, off::kResim) = 1; upgrades_buy(5); ticks(3); CHECK(account == had); at<uint8_t>(site, off::kResim) = 0; ticks(1); CHECK(account == had - 6000);
    fs::path tmp = file; tmp += ".tmp"; fs::create_directory(tmp); const double before = account; upgrades_buy(1); ticks(1); CHECK(account == before && upgrades_list()[1].level == 0); puts(toast.c_str()); fs::remove(tmp);
    // the game never saved the account: the purchases go when the next game starts from the file
    seat = d1; CHECK(is(in_step(dp), 165000));
    upgrades_tick(0, false); CHECK(slurp(file).find("engine") == std::string::npos);
    account = 1000000; CHECK(in_step(dp) == 150000); upgrades_buy(0); ticks(1); CHECK(is(in_step(dp), 157500));
    CHECK(slurp(file).find("unsaved\tengine\t1\t40000.00\t1") != std::string::npos); upgrades_saved();       // at once: the game may be on its way out
    CHECK(slurp(file).find("level\tengine\t1") != std::string::npos && slurp(file).find("unsaved") == std::string::npos);
    upgrades_tick(0, false); CHECK(slurp(file).find("level\tengine\t1") != std::string::npos && slurp(file).find("unsaved") == std::string::npos);
    ticks(2); CHECK(upgrades_list()[0].level == 1 && is(in_step(dp), 157500));
    // where its saving cannot be hooked: bought is bought
    watched = false; seat = l1; upgrades_buy(5); ticks(1); upgrades_tick(0, false); CHECK(slurp(file).find("level\tstarter\t1") != std::string::npos && slurp(file).find("unsaved") == std::string::npos); ticks(1); CHECK(upgrades_list()[5].level == 1); watched = true; seat = d1;
    {   // the record is held as the game writes the account: for a moment, and then for longer
        account = 1e6; upgrades_buy(1); ticks(1); CHECK(slurp(file).find("unsaved\tpull\t1") != std::string::npos);
        const DWORD usual = GetPriorityClass(GetCurrentProcess()); SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS);      // these few times are measured: a build with low priority beside others would miss them
        HANDLE h = hold(file); std::thread t([&] { Sleep(45); CloseHandle(h); });
        { const Patient p; upgrades_saved(); } t.join(); CHECK(slurp(file).find("unsaved") == std::string::npos && slurp(file).find("level\tpull\t1") != std::string::npos);
        const std::string before = std::string("MoneyMatters upgrades 2\nlevel\tpull\t1\nunsaved\tpull\t1\t35000.00\t1\n");
        upgrades_buy(5); ticks(1); { std::ofstream f(file, std::ios::binary); f << before; } h = hold(file); const ULONGLONG at_ = GetTickCount64();
        { const Patient p; upgrades_saved(); } CHECK(GetTickCount64() - at_ < 160 && slurp(file) == before && fs::exists(file.string() + ".paid"));      // never long
        const ULONGLONG then = GetTickCount64(); CHECK(!write_file(file.wstring(), "x") && GetTickCount64() - then < 60);                             // elsewhere no waiting
        CloseHandle(h); CHECK(system(("\"\"" + std::string(argv[0]) + "\" again\"").c_str()) == 0); SetPriorityClass(GetCurrentProcess(), usual);
    }
    // the last machine of a kind goes during the step: nothing is written to it; back when one is there again
    inside = [&] { at<List>(site, off::kMachines).n = 0; }; ticks(1); CHECK(is(power(), 157500)); inside = [&] { seen = *look; }; at<List>(site, off::kMachines).n = 5; seat = 0; ticks(1); CHECK(power() == 150000 && seen == 150000);
    // the mod's switch: the machine's own numbers in the step and the game's own sheet; also when it is switched off while a number is lent
    seat = d2; for (int i = 0; i < 100; i++) { t7keys::g_on = false; CHECK(in_step(dp) == 150000 && power() == 150000 && settings_() == (uintptr_t)real_settings); t7keys::g_on = true; CHECK(is(in_step(dp), 157500) && power() == 150000); }
    inside = [&] { t7keys::g_on = false; }; ticks(1); CHECK(power() == 150000); inside = [&] { seen = *look; }; CHECK(in_step(dp) == 150000);
    { const std::string had = slurp(file); const double cash = account; upgrades_rest(false); upgrades_rest(true); CHECK(slurp(file) == had); t7keys::g_on = true; ticks(2); CHECK(is(in_step(dp), 157500) && account == cash && slurp(file) == had); }
    seat = d2; CHECK(is(in_step(dp), 157500)); upgrades_stop(); CHECK(in_step(dp) == 150000 && power() == 150000 && !upgrades_available());
    puts(fails ? "SIM FAILED" : "sim passed"); return fails;
}
