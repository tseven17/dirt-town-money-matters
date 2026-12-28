// work.cpp: the jobs file, when it is written, and the prices guests' sales are checked with, on a made-up site
#include "work.h"
#include "pay.h"
#include "upgrades.h"
#include <cstdarg>
#include <fstream>
#include <sstream>
namespace mm {
const MLApi* ml; bool g_off; std::recursive_mutex g_lock; Store g_store; std::string g_me = "1", g_name = "Hal";
static std::vector<Who> here{{"1", "Hal"}, {"2", "Ann"}};
static double price = 500, account; static PayTaken trucks;
std::vector<Who> present() { return here; }
bool yes(const char*, bool otherwise) { return otherwise; }
Board* current() { return nullptr; }
void changed() {}
void job_pop(const Task&, double) {}
std::string material_name(uintptr_t, uint64_t i) { return i ? "dirt" : "blue_ore_2"; }
Amount worth(uintptr_t, uint64_t i, double t) { return {t * (i ? 10 : price), t}; }
bool account_watched() { return true; }
PayTaken& pay_taken() { return trucks; }
void pay_give(uintptr_t, double m) { account += m; }
}
using namespace mm;
static int fails;
#define CHECK(x) do { if (!(x)) { fails++; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)
static void lg(const char*, const char* f, ...) { va_list a; va_start(a, f); printf("   "); vprintf(f, a); puts(""); va_end(a); }
static uint8_t site_[0x30000]; static uintptr_t site = (uintptr_t)site_;
static std::wstring dir; static unsigned long long ms = 1000;
static std::string in_file() { std::ifstream f((dir + L"money_matters_jobs.txt").c_str(), std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static bool has(const char* s) { return in_file().find(s) != std::string::npos; }
static void ticks(int seconds) { for (int i = 0; i < seconds * 4; i++) { at<int>(site, off::kTick) += 15; ms += 250; work_tick(site, ms, true, true); } }
static Offer offer(int n) { Offer o; o.n = n; o.want = Want::Ore; o.ore[0] = ore_name("blue_ore_2"); o.need[0] = 1000; o.worth = 500000; o.rate = 25; o.left = 1000000; return o; }
int main() {
    static MLApi api = {}; api.version = 5; api.Log = lg; api.Toast = [](const char*) {}; api.Setting = [](const char*, const char*, char* o, int n) { if (n) *o = 0; return 0; }; ml = &api;
    wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); dir = std::wstring(t) + L"mm_work_sim\\"; CreateDirectoryW(dir.c_str(), nullptr); DeleteFileW((dir + L"money_matters_jobs.txt").c_str());
    static List two[1] = {}; at<List>(site, off::kMaterials) = {(uintptr_t)two, 2}; at<uint8_t>(site, up_at::kReal) = 1; at<int>(site, off::kTick) = 1000;
    work_load(dir); work_begin(false, "save", "sums", 1000); ticks(1);
    // a change to the jobs alone is in the file within 5 seconds, whatever the scores do
    desk().book.offers = {offer(77)}; desk().dirty = true; ticks(6); CHECK(has("jO\t77\t"));
    // what the others are told is in the file before
    desk().ask({0, 't', 77}, 1700000000); CHECK(!has("jA\t77\t")); const std::string told = work_say({"1", "2"}); CHECK(told.find("jA\t77\t") != std::string::npos && has("jA\t77\t"));
    // guests' sales are checked with the prices of that moment
    desk().book.tasks[0].who = "2"; ticks(1);
    auto sells = [](int n, double told_at) { price = told_at; work_peer_sale(site, {at<int>(site, off::kTick), "2", 10 * price, 10}); return "jk\t1\njq\t" + std::to_string(n) + "\t" + std::to_string(10 * price) + "\t10\t0\tblue_ore_2\t10\n"; };
    std::string w = sells(5, 500); work_hear_guest(site, w, "2", "Ann"); CHECK(progress(desk().book.tasks[0]) == 10);
    w = sells(6, 900); work_hear_guest(site, w, "2", "Ann"); CHECK(progress(desk().book.tasks[0]) == 20);
    w = sells(7, 700); price = 300; work_hear_guest(site, w, "2", "Ann"); CHECK(progress(desk().book.tasks[0]) == 30);
    // the file cannot be written: the players hear it all the same, and it is written when it can be
    HANDLE lock = CreateFileW((dir + L"money_matters_jobs.txt.tmp").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    desk().book.pay.sums["1"] = 50; desk().version++; desk().dirty = true; CHECK(work_say({"1"}).find("jL\t1\t50") != std::string::npos && !has("jL\t1\t50") && desk().dirty);
    CloseHandle(lock); ticks(6); CHECK(has("jL\t1\t50") && !desk().dirty);
    work_pay(site); CHECK(account == 50 && has("jT\tsums 1\t50")); work_pay(site); CHECK(account == 50);     // and how far it was paid goes with it
    // the game crashes before it writes the account
    desk() = Desk{}; work_load(dir); work_account(false); work_begin(false, "save", "x", 1000); work_tick(site, ms += 250, true, true); work_pay(site); CHECK(account == 100);
    work_account(true); CHECK(desk().dirty); work_save(); desk() = Desk{}; work_load(dir); work_account(false); work_begin(false, "save", "x", 1000); work_tick(site, ms += 250, true, true); work_pay(site); CHECK(account == 100);
    // off in the settings and in a test drive nothing is paid into it
    at<uint8_t>(site, up_at::kEditor) = 1; desk().book.pay.sums["1"] = 80; work_tick(site, ms += 250, true, true); work_pay(site); CHECK(account == 100); at<uint8_t>(site, up_at::kEditor) = 0; work_tick(site, ms += 250, true, true); work_pay(site); CHECK(account == 130);
    DeleteFileW((dir + L"money_matters_jobs.txt").c_str()); RemoveDirectoryW(dir.c_str());
    printf(fails ? "%d FAILED\n" : "work sim passed\n", fails);
    return fails != 0;
}
