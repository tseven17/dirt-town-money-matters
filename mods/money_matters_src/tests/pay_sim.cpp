// pay.cpp: a host and two guests, one of them without the mod, on a made-up game that books sales as the real one does
#include "mm.h"
#include "pay.h"
#include <cstdarg>
namespace mm {
const MLApi* ml; bool g_off; static std::vector<Who> here{{"H", "Host"}, {"G", "Guest"}, {"X", "Third"}};
std::vector<Who> present() { return here; }
void changed() {}
static double nobody = 1;
static std::map<std::string, unsigned long long> held; static bool watched = true;
unsigned long long net_held(const std::string& id) { return held[id]; }
bool account_watched() { return watched; }
static int told_; void work_account(bool saved) { told_ += saved ? 1 : 100; }
std::string money_text(double v) { return "$" + std::to_string((long long)v); }
double work_nobodys(double money, const std::string& id) { return id == "X" ? money : money * nobody; }
}
using namespace mm; using namespace pay_at;
static int fails;
#define CHECK(x) do { if (!(x)) { fails++; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)
static uint8_t site_[0x20000]; static uintptr_t site = (uintptr_t)site_;
static double (*own)(double, int, const void*), (*peer)(double, int, const void*);
static double game_share(double t, int n, const void*) { static const double c[] = {1, 1.5, 1.75, 2}; return t * c[std::min(n, 4) - 1] / n; }
static int hook(const char*, uint32_t s, uint32_t, void* f, void** o) { (s == kOwnCall ? own : peer) = (double (*)(double, int, const void*))f; *o = (void*)&game_share; return 1; }
static void lg(const char*, const char* f, ...) { va_list a; va_start(a, f); printf("   "); vprintf(f, a); puts(""); va_end(a); }
static double& money = at<double>((uintptr_t)site_, kMoney);
static double sale(double total, bool mine, bool truck, int crew = 3) {           // what it brings this player right away
    const double was = money;
    pay_next(pay_share(site, mine, truck, crew));
    money += (mine ? own : peer)(total, crew, nullptr);
    pay_next(Share::Game);
    return money - was;
}
int main() {
    static MLApi api = {}; api.version = 5; api.Log = lg; api.HookCall = hook; api.Toast = [](const char* t) { printf("   toast: %s\n", t); }; ml = &api;
    at<uint64_t>(site, kCrewCount) = 3;
    pay_start(); CHECK(pay_available());
    CHECK(sale(1200, true, false) == 700 && sale(1200, false, false) == 700 && sale(1200, true, true) == 700);        // off: the game's way
    pay_set(true);
    CHECK(sale(1200, true, false) == 1200 && sale(1200, false, false) == 0 && sale(1200, true, true) == 0);
    at<uint64_t>(site, kCrewCount) = 0; CHECK(sale(1200, true, false, 1) == 1200 && sale(1200, true, true, 1) == 1200); at<uint64_t>(site, kCrewCount) = 3;      // alone
    // ore outside a job: only a part of this player's own sale is paid now, never of what others are to do with it
    at<uint64_t>(site, kCrewCount) = 0; { const Share s = pay_share(site, true, false, 1); pay_next(s, 0.5); CHECK(own(1200, 1, nullptr) == 600 && peer(1200, 1, nullptr) == 1200); pay_next(Share::Game); CHECK(own(1200, 1, nullptr) == 1200); pay_next(s, 7); CHECK(own(1200, 1, nullptr) == 1200); pay_next(Share::Game); }
    at<uint64_t>(site, kCrewCount) = 3; pay_next(Share::All, 0.5); CHECK(own(1200, 3, nullptr) == 600); pay_next(Share::None, 0.5); CHECK(own(1200, 3, nullptr) == 0); pay_next(Share::Game);
    // the host splits a truck: 300 its own, 600 the guest's, 300 nobody's
    pay_new_game(); money = 0; unsigned long long now_ = 1000; auto pass = [&](unsigned long long t) { now_ += t; pay_present(here, now_); };
    pass(0); held["G"] = held["X"] = 999;
    PayTaken guest; CHECK(guest.due(pay_list(true), "G") == 0);
    auto part = [](const char* id, double m) { Sale s; s.id = id; s.money = m; return s; };
    pay_truck({part("H", 300), part("G", 600), part("", 300), part("", 0)}, "H"); pay_tick(site); pay_tick(site);
    CHECK(money == 400 && at<double>(site, kEarned) == 400);
    pass(100); CHECK(pay_list(true).sums.empty()); held["G"] = held["X"] = now_; pass(100);      // only once they have said that they hold their share back
    PayList l = pay_list(true); CHECK(l.sums["G"] == 700 && l.sums["X"] == 100 && !l.sums.count("H"));
    CHECK(guest.due(l, "G") == 700 && guest.due(l, "G") == 0);
    pay_truck({part("n:Guest", 50)}, "H"); pay_rename("n:Guest", "G"); CHECK(guest.due(pay_list(false), "G") == 50);
    {   // whose own game pays the share gets nothing more: silent, or saying so
        const auto sums = pay_list(true).sums; auto same = [&] { return pay_list(true).sums == sums; };
        held["X"] = 0; pay_truck({part("X", 500)}, "H"); pass(199000); CHECK(same()); pass(2000); CHECK(same()); held["X"] = now_; pass(100); CHECK(same());
        held["X"] = 0; pay_truck({part("X", 500)}, "H"); here.pop_back(); pass(100); CHECK(same()); here.push_back({"X", "Third"}); pass(100);          // and leaves
        // who held it back and left right after the sale has it coming; so has who left before it; and the end of the game loses nothing
        held["X"] = now_; pay_truck({part("X", 5)}, "H"); here.pop_back(); held["X"] = 0; pass(100); CHECK(pay_list(true).sums["X"] == sums.at("X") + 5);
        pay_truck({part("X", 5)}, "H"); CHECK(pay_list(true).sums["X"] == sums.at("X") + 10); here.push_back({"X", "Third"}); pass(100);
        CHECK(pay_list(true).joined["X"] == sums.at("X") + 10);
        held["X"] = now_; pay_truck({part("X", 5)}, "H"); CHECK(pay_settle() && !pay_settle() && pay_list(true).sums["X"] == sums.at("X") + 15 && pay_list(true).joined["X"] == sums.at("X") + 10);
        PayTaken first; CHECK(first.due(pay_list(true), "X") == 5);      // sold before its first word from the host
    }
    // as a guest
    money = 0; pay_heard({"z", true, {}}, "G"); pay_heard({"z", true, {{"G", 250}}}, "G"); pay_heard({"z", true, {{"G", 250}}}, "G"); pay_tick(site); CHECK(money == 250);
    pay_account(false); pay_heard({"z", true, {{"G", 250}}}, "G"); pay_tick(site); CHECK(money == 500);        // the game closed before it wrote the account
    pay_account(true); pay_account(false); pay_heard({"z", true, {{"G", 250}}}, "G"); pay_tick(site); CHECK(money == 500 && told_ == 201);
    // where its saving cannot be hooked: paid at once, and never again
    watched = false; CHECK(pay_heard({"z", true, {{"G", 300}}}, "G")); pay_tick(site); pay_account(false); CHECK(!pay_heard({"z", true, {{"G", 300}}}, "G")); pay_tick(site); CHECK(money == 550); watched = true;
    // a guest whose host has not spoken yet: what is sure at once, the rest when it is known
    money = 0; pay_unsure(true, false); pay_set(false);
    CHECK(sale(1200, true, false) == 700 && sale(1200, false, false) == 700);
    pay_unsure(false, true); pay_set(true); pay_tick(site); CHECK(money == 1200);      // its own sale whole, nothing of the other's
    pay_unsure(true, true); money = 0; sale(1200, true, false); sale(1200, false, false); pay_unsure(false, false); pay_tick(site); pay_tick(site); CHECK(money == 1400);
    pay_unsure(true, true); money = 0; sale(1200, false, false); pay_end(); pay_tick(site); CHECK(money == 700);      // gone again before the host spoke: nothing missing
    pay_unsure(true, true); sale(1200, false, false); money = 100; pay_unsure(false, true); pay_tick(site); CHECK(money == 0);      // spent already: not below nothing
    // alone, but someone who left has filled the hopper; and a loaded game goes on with its sums
    at<uint64_t>(site, kCrewCount) = 0; pay_next(pay_share(site, true, true, 1, true)); CHECK(own(1200, 1, nullptr) == 0); pay_next(Share::Game);
    { const PayList had{"old", false, {{"G", 40}}}; pay_new_game(had); CHECK(pay_list(true).game == "old" && pay_list(true).sums == had.sums);
      const PayList one = pay_list(true); pay_present({{"G", "Guest"}}, now_); pay_new_game(one); pay_present({{"G", "Guest"}}, now_); const PayList two = pay_list(true);
      CHECK(one.run > 1700000000 && two.run > one.run && two.from.at("G") == 40 && two.joined.at("G") == 40);      // each start is a run of its own
      // the scores file was older than what a guest was paid: from then on they are paid again
      PayTaken g; g.sums["old G"] = 90; g.runs["old G"] = one.run; CHECK(g.due(two, "G") == 0); held["G"] = now_ + 1000; pay_grown(); pay_truck({part("G", 25)}, "H"); pay_present({{"G", "Guest"}}, now_ += 100); CHECK(pay_grown() && !pay_grown() && g.due(pay_list(true), "G") == 25); }
    at<uint64_t>(site, kCrewCount) = 3;
    g_off = true; CHECK(sale(1200, true, false) == 700 && sale(1200, false, false) == 700);
    g_off = false; nobody = 0.5; here = {{"H", "Host"}, {"X", "Third"}}; pay_new_game(); money = 0; pay_truck({part("", 200)}, "H"); pay_tick(site); CHECK(money == 50);      // unnamed ore is not for a job either
    printf(fails ? "%d FAILED\n" : "pay sim passed\n", fails);
    return fails != 0;
}
