// The mod's switch, with all of the mod but Steam: a made-up game that sells, saves and writes the account as the real one does, alone, as host and as guest.
// Nothing that was sold, bought or paid may be lost or counted twice, whenever it is switched off and on.
#include <windows.h>
#include "modloader.h"
static const MLApi* FakeBind();
#define MLBind FakeBind
#include "../game/mm.h"
#include "../../shared/t7_links.h"
namespace t7offers { static Found test_links; inline const Found& TestLinks(const char*) { return test_links; } }      // what Mud Town has to say comes from the test
#define Links TestLinks
#include "../game/main.cpp"
#undef Links
#include "../game/rescue.h"
#undef MLBind
#include "boxes.h"
#include <cstdarg>
#include <map>
using namespace mm;
static int fails, line_;
#define CHECK(x) do { line_ = __LINE__; if (!(x)) { fails++; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)
static bool near_(double a, double b) { return std::fabs(a - b) < 0.01; }

// ---- Steam: who is there, what was sent, what comes in
static uint64_t ids_[4] = {0, 101, 102, 103};             // by link handle
struct Sent { uint64_t to; Store s; std::string text; };
static std::vector<Sent> out_;
struct Msg { const void* data; int size; int pad; uint64_t who[17]; std::string text; };
static std::vector<Msg*> in_;
static int dropped_;
namespace mm {
void* steam_call(const char* name) {
    const std::string n = name;
    if (n.find("SteamNetworkingMessages_SteamAPI") != n.npos || n.find("SteamNetworkingSockets_SteamAPI") != n.npos) return (void*)+[]() -> void* { static int it; return &it; };
    if (n.find("SendMessageToUser") != n.npos) return (void*)+[](void*, const void* who, const void* d, uint32_t size, int, int) { Sent s; s.to = *(const uint64_t*)who; s.text.assign((const char*)d, size); CHECK(read_message(s.text, s.s)); out_.push_back(s); return 1; };
    if (n.find("ReceiveMessagesOnChannel") != n.npos) return (void*)+[](void*, int, void** m, int most) { int k = 0; for (; k < most && k < (int)in_.size(); k++) m[k] = in_[k]; in_.erase(in_.begin(), in_.begin() + k); return k; };
    if (n.find("Release") != n.npos) return (void*)+[](void* m) { delete (Msg*)m; dropped_++; };
    if (n.find("GetConnectionInfo") != n.npos) return (void*)+[](void*, uint32_t h, void* o) { *(uint64_t*)o = ids_[h]; return true; };
    if (n.find("RealTimeStatus") != n.npos) return (void*)+[](void*, uint32_t, void*, int, void*) { return 0; };
    if (n.find("GetSteamID64") != n.npos) return (void*)+[](const void* w) { return *(const uint64_t*)w; };
    if (n.find("SetSteamID64") != n.npos) return (void*)+[](void* w, uint64_t id) { *(uint64_t*)w = id; };
    return (void*)+[](void*, const void*) { return true; };          // accept, clear
}
void steam_self() { g_me = "100"; g_name = "Me"; }
}
static void hear(uint64_t from, const std::string& text) { Msg* m = new Msg{}; m->text = text; m->data = m->text.data(); m->size = (int)text.size(); m->who[0] = from; in_.push_back(m); }

// ---- the loader and the game
static MLApi api_;
static const MLApi* FakeBind() { return &api_; }
static uint8_t* img;
static uint8_t site_[0x40000];
static uintptr_t site = (uintptr_t)site_;
static int player_; static bool online_;
static std::map<std::string, std::string> ini_;
static std::map<uint32_t, void*> hook_;
static std::string toasts_;
static double& money() { return at<double>(box(site, off::kAccountBox), pay_at::kMoney); }
static double game_share(double t, int n, const void*) { static const double c[] = {1, 1.5, 1.75, 2}; n = std::max(n, 1); return t * c[std::min(n, 4) - 1] / n; }
static int crew() { return std::max(1, (int)at<uint64_t>(site, pay_at::kCrewCount)); }
static void paid(double m) { money() += m; at<double>(box(site, off::kAccountBox), pay_at::kEarned) += m; }
using ShareCall = double (*)(double, int, const void*);
static void book_(uintptr_t, uintptr_t sale, const char*, int, void*) { paid(((ShareCall)hook_[pay_at::kOwnCall])(at<double>(sale, off::kSaleMoney), crew(), nullptr)); }
static void peer_(uintptr_t, int, double, double m, int n, uint32_t, void*) { paid(((ShareCall)hook_[pay_at::kPeerCall])(m, n, nullptr)); }
static uint64_t one_() { return 1; }
static int hook(const char*, uint32_t from, uint32_t to, void* f, void** old) {
    hook_[from] = f;
    *old = to == rva::kBookSale ? (void*)&book_ : to == rva::kPeerSale ? (void*)&peer_ : to == pay_at::kShare ? (void*)&game_share : (void*)&one_;
    return 1;
}
static void* path_(uintptr_t* o, uintptr_t) { o[0] = (uintptr_t)"slot0"; o[1] = 5; return o; }
static double sell(double total, bool truck = false) {
    uint8_t sale[0x40] = {}; at<double>((uintptr_t)sale, off::kSaleMoney) = total; at<double>((uintptr_t)sale, off::kSaleTonnes) = total / 100;
    const double was = money();
    ((void (*)(uintptr_t, uintptr_t, const char*, int, void*))hook_[truck ? rva::kSellTruck : rva::kSellPoint])(site, (uintptr_t)sale, "", 0, nullptr);
    return money() - was;
}
static double other_sells(int who, double total) { const double was = money(); ((void (*)(uintptr_t, int, double, double, int, uint32_t, void*))hook_[rva::kPeerSaleCall])(site, who, total / 100, total, crew(), 1, nullptr); return money() - was; }
static uint8_t net_[0x2000]; static uintptr_t vt_[8]; static struct Conn { uintptr_t* vt; uint32_t handle; } conn_[4]; static uint8_t peer_box_[4][0x80]; static uintptr_t peers_[4];
static uint8_t crew_[4][off::kCrewSize]; static const char* const names_[] = {"Host", "Ann", "Bo", "Cy"};
// me: this game's number. Everyone else is there with the names above
static void session(int me, int n) {
    player_ = me; online_ = n > 1; int k = 0;
    memset(crew_, 0, sizeof crew_);
    for (int i = 0; i < n; i++) {
        at<int>((uintptr_t)crew_[i]) = i; at<Text>((uintptr_t)crew_[i], off::kCrewName) = {names_[i], strlen(names_[i])};
        if (i == me || (me && i)) continue;               // a guest has a link to the host only
        const int h = i ? i : 3; ids_[h] = i ? 100 + i : 200;
        conn_[h] = {vt_, (uint32_t)h}; memset(peer_box_[k], 0, sizeof *peer_box_); at<uintptr_t>((uintptr_t)peer_box_[k]) = (uintptr_t)&conn_[h]; at<int>((uintptr_t)peer_box_[k], off::kPeerSlot) = i; peers_[k] = (uintptr_t)peer_box_[k]; k++;
    }
    at<List>((uintptr_t)net_, off::kPeers) = {(uintptr_t)peers_, (uint64_t)k};
    at<List>(site, off::kCrew) = {(uintptr_t)crew_, (uint64_t)(n > 1 ? n : 0)};
}
static void step(int n = 1) {
    for (int i = 0; i < n; i++) {
        at<int>(site, off::kTick)++;
        ((uint64_t (*)(uintptr_t, uintptr_t))hook_[rva::kNetCalls[0]])((uintptr_t)net_, site);
        on_tick(site); on_frame(site);
    }
}
static void run(int ms) { int n = 0; for (const ULONGLONG end = GetTickCount64() + ms; GetTickCount64() < end || n < ms / 20; Sleep(10), n++) step(); }      // never only a few steps because the computer was busy
static void turn(int on) { t7keys::SetPower(on); on_frame(site); CHECK(t7keys::On() == (on != 0)); }
static void slot(const char* s) {
#ifdef T7_STAGING5
    at<const char*>(site, off::kSlot) = s;
#else
    at<Text>(site, off::kSlot) = {s, strlen(s)};
#endif
}
static void load(const char* save, int tick) { slot(save); at<int>(box(site, off::kStartBox), off::kLoadedTick) = tick; at<int>(site, off::kTick) = std::max(tick, 0); }
static void menu() { const Text was = at<Text>(site, off::kTitle); at<Text>(site, off::kTitle) = {"start", 5}; on_tick(site); on_frame(site); at<Text>(site, off::kTitle) = was; }
static void save(const char* to) { const Text t{to, strlen(to)}; ((uint64_t (*)(uintptr_t, uintptr_t, uint64_t))hook_[rva::kSaveCalls[0]])(site, (uintptr_t)&t, 0); uint8_t whole = 1; ((uint64_t (*)(uintptr_t, uint8_t*, uint64_t))hook_[rva::kSaveEndCall])(site, &whole, 0); }
static void account(bool leaving = false) { ((void (*)(uintptr_t, double))hook_[rva::kAccountCalls[leaving]])(site, money()); }
static std::string disk() { g_writer.done(3000); std::string t; read_file(scores_file(), t); return t; }
static Store on_disk() { Store s; CHECK(read_store(disk(), s)); return s; }
static double mine() { return overall_of(g_store, g_me).money; }
static double here() { const Board* b = current(); if (b) for (const Row& r : b->rows) if (r.id == g_me) return r.money; return 0; }
// the program starts anew, with what is on the disk. on: how the setting stands
static void restart(bool on) {
    g_writer.done(3000);
    ini_["mod on"] = on ? "true" : "false";
    g_uid.clear(); g_save.clear(); g_store = {}; g_read = g_dirty = g_soft = g_guest = g_rests = g_gap = false; g_site = 0; g_nsold = 0; g_present.clear(); g_own.clear(); g_tell_at = 0; pay_taken() = {}; pay_end(); pay_new_game({"none"}); in_.clear(); out_.clear();
    t7keys::Power(ml, MOD, &switched);
    g_apart = !t7keys::On(); if (!g_apart) load_scores();
}
static std::vector<Sent> sent_to(uint64_t id) { std::vector<Sent> v; for (auto& s : out_) if (s.to == id && s.s.acts.empty()) v.push_back(s); return v; }

static void alone() {
    session(0, 1); load("a.save", 1000); step(3); CHECK(current() && here() == 0);
    CHECK(sell(1000) == 1000); step(); CHECK(here() == 1000);
    // off: the books are on the disk, sales are the game's alone, and the game's memory is its own
    turn(0); step(); CHECK(near_(overall_of(on_disk(), "100").money, 1000) && !T7CostTable() && !t7keys::g_me.count);
    const std::string file = disk();
    { static uint8_t was[sizeof site_]; memcpy(was, site_, sizeof was); for (int i = 0; i < 300; i++) { on_tick(site); on_frame(site); } CHECK(!memcmp(was, site_, sizeof was)); }
    const double cash = money(); CHECK(sell(500) == 500 && sell(70, true) == 70 && money() == cash + 570); step(5); CHECK(here() == 1000 && disk() == file);
    turn(1); step(3); CHECK(here() == 1000 && mine() == 1000 && g_store.boards.size() == 1);      // nothing of what the account got meanwhile
    sell(200); step(); CHECK(here() == 1200);
    // a sale in the very step before it is switched off, and off and on before the next step
    sell(30); turn(0); step(); CHECK(here() == 1230); turn(1); step();
    sell(40); turn(0); turn(1); step(); CHECK(here() == 1270);
    // a hundred times
    for (int i = 0; i < 100; i++) { sell(1); turn(0); step(); sell(5); step(); turn(1); step(); sell(2); step(); } CHECK(near_(here(), 1570) && near_(mine(), 1570));
    // saved while off, into another slot too: the board goes with the save
    turn(0); step(); save("b.save"); const int at_ = at<int>(site, off::kTick); step(); CHECK(current()->save == "b.save"); account(); account(true); menu(); CHECK(g_uid.empty());
    CHECK(near_(overall_of(on_disk(), "100").money, 1570));
    load("b.save", at_); step(3); sell(9); step(); turn(1); step(2); CHECK(near_(here(), 1570) && g_store.boards.size() == 1); sell(100); step(); CHECK(near_(here(), 1670));
    // the save from before the last sale is loaded while it is off: that sale is undone, as ever
    at<int>(site, off::kTick) += 500; step(); turn(0); step(); load("b.save", at_); step(2); turn(1); step(); CHECK(near_(here(), 1570) && near_(mine(), 1570));
    // begun switched off: the file is not touched, whatever is sold and saved; on in the middle of the game it goes on
    sell(30); add_fed(*current(), g_me, "Me", 10, 1); step(); save("b.save"); const int then = at<int>(site, off::kTick); step(); menu(); const std::string before = disk();
    restart(false); load("b.save", then); step(3); sell(1000); step(3); save("c.save"); account(); step(); CHECK(disk() == before && g_store.boards.empty());
    slot("b.save"); at<int>(site, off::kTick) += 500; turn(1); step(3); CHECK(current()->hopper.empty() && near_(here(), 1600) && near_(mine(), 1600)); sell(1); step(); CHECK(near_(mine(), 1601));
    // switched off and closed at once, and started again
    sell(9); step(); turn(0); step(); restart(true); load("b.save", at<int>(site, off::kTick)); step(3); CHECK(near_(here(), 1610));
    // the file is held by another program when it is switched off: later
    { sell(10); HANDLE h = CreateFileW(scores_file().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); turn(0); step(); g_writer.done(3000); CloseHandle(h); g_save_at = 0; step(); g_writer.done(3000); g_save_at = 0; step(); CHECK(near_(overall_of(on_disk(), "100").money, 1620)); turn(1); step(); }
    // the fee for a respawn: the map's own, and one paid while it was off does not make the next one dearer
    ini_["teleporting"] = "paid"; ini_["respawn cost"] = "500"; at<float>(site, respawn_at::kFee) = 123; step(2); CHECK(at<float>(site, respawn_at::kFee) == 500);
    double& fees = at<double>(box(site, off::kAccountBox), respawn_at::kPaid);
    fees += 500; step(); CHECK(at<float>(site, respawn_at::kFee) == 750); turn(0); step(); CHECK(at<float>(site, respawn_at::kFee) == 123); fees += 123; step(); turn(1); step(2); CHECK(at<float>(site, respawn_at::kFee) == 750);
    ini_.erase("teleporting"); step(); CHECK(at<float>(site, respawn_at::kFee) == 123);
    menu();
}

static void host() {
    session(0, 3); load("h.save", 50); at<int>(site, off::kTick) = 60; run(700);
    auto guest_says = [](int g, bool held) { Store m; m.version = kSpeaks; m.pay.game = "guest"; m.pay.on = held; Profile p; p.id = std::to_string(100 + g); hear(100 + g, write_message(nullptr, {&p}, &m)); };
    ini_["buy modded vehicles"] = "true"; ini_["upgrades"] = "true"; ini_["teleporting"] = "off";
    guest_says(1, true); run(700); CHECK(net_held("101") && !net_held("102"));      // Ann has the mod, Bo has not
    PayTaken ann; double ann_got = 0; auto pay_ann = [&] { for (const Sent& s : sent_to(101)) if (!s.s.boards.empty()) ann_got += ann.due(s.s.pay, "101"); };
    pay_ann(); CHECK(!sent_to(101).empty() && sent_to(101).back().s.pay.on && sent_to(101).back().s.lock && sent_to(101).back().s.upgrades == 10 && sent_to(101).back().s.respawn.mode == kTeleOff && sent_to(102).empty());
    CHECK(sell(1200) == 1200 && other_sells(1, 1200) == 0); step(); const double cash = money();
    // a truck, filled by both: nothing from the game, a third to this player at once, two thirds to Ann's sum. Then it is switched off before her next word
    add_fed(*current(), g_me, "Me", 300, 3); add_fed(*current(), "101", "Ann", 600, 6);
    CHECK(sell(900, true) == 0); step(); CHECK(near_(money(), cash + 300)); ini_["share profile"] = "false";
    add_fed(*current(), g_me, "Me", 100, 1); add_fed(*current(), "101", "Ann", 200, 2); CHECK(sell(300, true) == 0);
    { Act a; a.kind = 's'; a.from = g_me; a.name = "Me"; a.minutes = 10; host_act(a, 0); CHECK(contest().id); }
    out_.clear(); turn(0); step();
    CHECK(near_(money(), cash + 400) && sent_to(101).size() == 1 && sent_to(102).empty() && !contest().id);
    { const auto v = sent_to(101); const Store& s = v[0].s; CHECK(s.rests && !s.pay.on && !s.lock && !s.upgrades && s.respawn.mode == kTeleAllowed && !s.contest.id && near_(s.pay.sums.at("101"), 800));
      const Store f = on_disk(); const Board* b = nullptr; for (auto& x : f.boards) if (x.save == "h.save") b = &x; CHECK(b && near_(b->pay.sums.at("101"), 800)); }      // and in the file
    pay_ann(); CHECK(near_(ann_got, 800));
    const double score = here(); out_.clear();
    // off: everyone is paid as the game pays, nothing is sent, and what comes in is thrown away
    CHECK(near_(sell(1200), 700) && near_(other_sells(1, 1200), 700) && near_(sell(1200, true), 700)); dropped_ = 0; for (int i = 0; i < 40; i++) guest_says(1, false); run(1200); CHECK(in_.empty() && dropped_ == 40 && out_.empty() && here() == score);
    // on again: the rules count for all, nobody is paid twice. Ann is told at once
    turn(1); run(700); CHECK(here() == score && !sent_to(101).empty() && sent_to(101).back().s.pay.on && !sent_to(101).back().s.rests && sent_to(101).back().s.lock); pay_ann(); CHECK(near_(ann_got, 800));
    CHECK(sell(1200) == 1200); step(); CHECK(near_(here(), score + 1200));
    guest_says(1, true); run(50); const double c2 = money(); add_fed(*current(), "101", "Ann", 600, 6); CHECK(sell(600, true) == 0); step(); guest_says(1, true); out_.clear(); run(800); pay_ann(); CHECK(near_(ann_got, 1400) && near_(money(), c2));
    // what lay in the hopper when it was switched off, and trucks were sold since: nobody is named for the rest. Without a sale it stays
    add_fed(*current(), "101", "Ann", 5000, 50); turn(0); step(3); turn(1); step(); CHECK(current()->hopper.count("101")); turn(0); step(); sell(5000, true); step(); turn(1); step(); CHECK(current()->hopper.empty());
    // the game is left while it is off
    turn(0); step(); menu(); CHECK(g_uid.empty()); turn(1); menu(); ini_.erase("buy modded vehicles"); ini_.erase("upgrades"); ini_.erase("teleporting"); ini_.erase("share profile");
}

static void guest() {
    session(1, 3); load("", -1); at<int>(site, off::kTick) = 5000; out_.clear();
    Store m; m.version = kSpeaks; m.pay.game = "hg"; m.pay.on = true; m.pay.run = 5; m.pay.from["100"] = 0; m.pay.joined["100"] = 0; m.pay.sums["100"] = 0;
    Board b; b.uid = "hostboard"; b.map = "Valley"; b.created = now() - 100; b.last = now(); b.rows = {{"100", "Me", 0, 0}, {"200", "Host", 50, 1}};
    auto host_says = [&] { b.last = now(); hear(200, write_message(&b, {}, &m)); };
    const double before = mine(); const size_t boards = g_store.boards.size();
    run(300); host_says(); run(700); CHECK(g_guest && current() && current()->kind == Kind::Host && sell(1000) == 1000 && other_sells(2, 1000) == 0); b.rows[0].money = 1000; b.rows[0].tonnes = 10; host_says(); run(100); CHECK(near_(mine(), before + 1000));
    m.pay.sums["100"] = 250; host_says(); const double cash = money(); run(100); CHECK(near_(money(), cash + 250)); step();
    CHECK(disk().find("\t1\t5\n") != std::string::npos);      // not in the game's account yet
    // off: first the host hears that the share was held back up to here, a second later that it is not any more
    run(600); out_.clear(); turn(0); step(3); { const auto v = sent_to(200); CHECK(v.size() == 1 && v[0].s.pay.on && !v[0].s.rests); } run(1200); { const auto v = sent_to(200); CHECK(v.size() == 2 && !v[1].s.pay.on && v[1].s.pay.game == "guest"); }
    CHECK(near_(sell(1200), 700) && near_(other_sells(2, 1200), 700)); b.rows[0].money += 1200;
    m.pay.sums["100"] = 400; const double c2 = money(); host_says(); run(1100); CHECK(money() == c2 && in_.empty());
    account(); CHECK(!on_disk().taken.sums.empty() && on_disk().taken.unsaved.empty());        // the account is written while it is off: the 250 are in there
    // on again: until the host's word the game's own way, then what is missing, once
    turn(1); step(2); CHECK(near_(sell(600), 350)); b.rows[0].money += 600; host_says(); run(100); CHECK(near_(money(), c2 + 600 + 150)); host_says(); run(100); CHECK(near_(money(), c2 + 750) && near_(mine(), before + 2800));
    // paid, switched off, and the game closes before it writes the account. The next one is played switched off and saved: it never had that money, so it comes when the mod is on again
    m.pay.sums["100"] = 500; host_says(); run(100); CHECK(near_(money(), c2 + 850)); turn(0); step(); restart(false); run(100); account(); account(true); CHECK(disk().find("\t1\t5\n") != std::string::npos);
    { const double c3 = money(); turn(1); run(100); host_says(); run(200); CHECK(near_(money(), c3 + 250)); }        // the sum went from 250, which the account has, to 500
    // the host switches its own off: at once this player is paid as in the game, and what is sold until it is back stands on a board of its own, also afterwards
    const double had = mine(); m.pay.on = false; m.rests = true; host_says(); run(100); CHECK(current()->kind == Kind::Seen && near_(sell(1000), 1750.0 / 3) && near_(other_sells(2, 100), 175.0 / 3)); run(100); CHECK(near_(mine(), had + 1000));
    m.pay.on = true; m.rests = false; host_says(); run(200); CHECK(current()->kind == Kind::Host && near_(mine(), had + 1000) && sell(100) == 100); b.rows[0].money += 100; host_says(); run(200); CHECK(near_(mine(), had + 1100));
    CHECK(near_(overall_of(on_disk(), "100").money, had + 1000) || near_(overall_of(on_disk(), "100").money, had + 1100)); (void)boards;
    menu();
}

// On foot there is no logbook: the time is the game's steps, and a step is as long as the game says, twice as long with half-rate physics
static void on_foot() {
    static uintptr_t walker[0x200]; static uintptr_t machines[1] = {(uintptr_t)walker}; static double at_x; at_x = 0;
    walker[0] = (uintptr_t)img + act_at::kWalkerKind; *(uintptr_t*)(img + act_at::kWalkerKind + off::kPosSlot) = (uintptr_t)(void*)+[](double* o, uintptr_t) { o[0] = at_x; o[1] = o[2] = 0; return (void*)o; };
    at<List>(site, off::kMachines) = {(uintptr_t)machines, 1}; at<int>(site, act_at::kDriven) = 0; at<int>(site, act_at::kSeat) = 2; const auto had = api_.Controlled; api_.Controlled = [](uintptr_t) -> uintptr_t { return (uintptr_t)machines[0]; };
    ULONGLONG ms = GetTickCount64() + 100000;
    for (const auto& [length, steps] : {std::pair{1 / 60.f, 12}, {1 / 30.f, 6}, {0.f, 12}, {99.f, 12}}) {      // the last two: a number that cannot be right counts as the usual
        activity_drop(); *(float*)(img + rva::kStepLength) = length; Work all, here;
        for (int i = 0; i <= 50; i++) { at<int>(site, off::kTick) += steps; at_x += 0.3; ms += 210; activity_tick(site, 0, ms, all, &here); }      // ten seconds of walking at 1.5 m/s
        const Done &w = all.all[(int)Job::Foot], &h = here.all[(int)Job::Foot]; if (std::fabs(w.s - 10) > 0.01 || std::fabs(h.s - 10) > 0.01) printf("   ten seconds on foot with steps of %.4f s count as %.2f\n", length, w.s); CHECK(std::fabs(w.s - 10) < 0.01 && std::fabs(h.s - 10) < 0.01 && w.m > 12);
    }
    activity_drop(); api_.Controlled = had; at<List>(site, off::kMachines) = {}; at<int>(site, act_at::kSeat) = 0; *(float*)(img + rva::kStepLength) = 1 / 60.f;
}
// Players with different languages in one game: what goes over the wire and into the file is the same in each, and every game says it in its own
static void tongues() {
    std::vector<Act> acts;
    auto one = [&](char kind, const char* ore, int n, int minutes) { Act a; a.kind = kind; a.from = "102"; a.to = "103"; a.name = "A player with quite a long name, really"; a.to_name = "Another one whose name does not end"; a.ore = ore; a.n = n; a.minutes = minutes; acts.push_back(a); };
    for (int i = 0; i < (int)std::size(kPhrases); i++) one('c', "", i, 0);
    for (int i = 0; i < 3; i++) one('s', "", i, 30);
    g_ores = {"Ironstone", "Quartz gravel"}; one('s', "Ironstone", 3, 20); one('s', "Quartz gravel", 3, 10); one('e', "", 0, 0);
    one('r', "", 10000, 0); { Act a = acts.back(); a.to = "100"; acts.push_back(a); a.from = "100"; a.to = "103"; acts.push_back(a); }      // as seen by others, by who was stuck and by who is paid
    for (const AwardKind& k : award_kinds()) for (int s = 1; s <= k.steps(); s++) { one('a', k.id, s, 0); one('a', k.id, s, 12); }
    ini_["achievement messages"] = "true";
    std::map<std::string, std::vector<std::string>> said; std::map<std::string, std::string> wire, file;
    for (const char* code : {"en", "fr", "ru", "en"}) {
        t7lang::Use(code); CHECK((t7lang::g_shelf[0].now != nullptr) == (*code != 'e'));
        auto& v = said[code]; v.clear();
        std::string sent;
        for (const Act& a : acts) { toasts_.clear(); show_act(a); v.push_back(toasts_); if (toasts_.empty() || (*code != 'e' && toasts_.size() > 95)) { fails++; printf("FAIL in %s: %zu bytes: %s\n", code, toasts_.size(), toasts_.c_str()); } Store m; m.acts.push_back(a); sent += write_message(nullptr, {}, &m); }
        Store m; m.version = kSpeaks; m.contest.id = 7; m.contest.goal = Goal::Ore; m.contest.ore = ore_name("blue_ore"); m.contest.left = 60; m.contest.minutes = 10;
        Board b; b.uid = "u"; b.map = map_label("rakaia_gorge", "x/a.3.save"); Row r; r.id = "101"; r.name = "Ann"; r.money = 1234.5; r.ores["blue_ore"] = {1234.5, 6.25}; b.rows = {r};
        Profile p; p.id = "101"; p.name = "Ann"; p.money = 1234.5; p.driving = "D11"; p.awards["loads"] = {2, {1, 2}};
        sent += write_message(&b, {&p}, &m);
        if (wire.count("en")) CHECK(sent == wire["en"]);
        wire[code] = sent;
        Store s; s.boards = {b}; s.profiles["101"] = p; const std::string f = write_store(s); if (file.count("en")) CHECK(f == file["en"]); file[code] = f;
        CHECK(money_text(1234567) == "$1,234,567" && up_effect(Up::Engine, 2, true) == "+10% engine power");
    }
    CHECK(said["en"][0].find("Nice load!") != std::string::npos && said["en"][7].find("most Ironstone") != std::string::npos);
    for (size_t i = 0; i < acts.size(); i++) CHECK(said["fr"][i] != said["en"][i] && said["ru"][i] != said["en"][i] && said["ru"][i] != said["fr"][i]);
    // the same message, read by a guest who has another language
    Store got; CHECK(read_message(wire["ru"].substr(0, wire["ru"].find("MoneyMatters", 5)), got));
    for (const char* code : {"fr", "ru"}) {                 // every other note of the mod, with the longest it can hold
        t7lang::Use(code);
        std::vector<std::string> v;
        for (int k = 0; k < kUps; k++) {
            const char* const n = TrOf(up_kind((Up)k).name);
            for (int l : {1, 10}) { v.push_back(form(Tr("%s level %d was not saved before the game closed: your money is back"), n, l)); v.push_back(form(Tr("%s level %d bought: %s"), n, l, up_effect((Up)k, l).c_str())); }
            UpAsk a; a.host = 10; a.known = a.real = true; a.account = 1e9; CHECK(up_refusal((Up)k, a).empty());
            for (int i = 0; i < 7; i++) { UpAsk b = a; if (i == 0) b.host = 0; if (i == 1) b.known = false; if (i == 2) b.level = 10; if (i == 3) b.level = b.host = 9; if (i == 4) b.real = false; if (i == 5) b.busy = true; if (i == 6) b.account = 0; v.push_back(std::string(n) + ": " + up_refusal((Up)k, b)); }
        }
        v.push_back(refusal("Caterpillar 797F Ultra Class Mining Truck with Water Tank", 500000)); v.push_back(form(Tr("Load-out truck sold. Your part: %s"), "$88,888,888"));
        v.push_back(form(Tr("Respawning costs money in this game: first bring it within %.0f m of the forward station"), 100.0)); v.push_back(Tr("Teleporting is off in this game: the forward station has to be moved by road"));
        v.push_back(form(Tr("Teleporting is off in this game: first bring it within %.0f m of the forward station"), 100.0)); v.push_back(Tr("Respawning is off in this game: walk, or get a lift")); v.push_back(Tr("Respawning is off in this game: drive it, tow it or haul it"));
        v.push_back(Tr("Contest over: nobody delivered")); v.push_back(form(Tr("Contest over: you win with %s"), "$88,888,888")); v.push_back(Tr("Money Matters: your settings could not be saved")); v.push_back(Tr("Not bought: the record cannot be written. You keep your money.")); v.push_back(Tr("You take first place!"));
        v.push_back(form(Tr("%s takes first place"), std::string(40, 'W').c_str()));
        for (const auto& t : v) if (t.size() > 95) { fails++; printf("FAIL in %s: %zu bytes: %s\n", code, t.size(), t.c_str()); }
    }
    t7lang::Use("en"); toasts_.clear();
}
#include "rescue_sim.inc"
int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    img = (uint8_t*)VirtualAlloc(nullptr, 0x2400000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    auto stub = [&](uint32_t rva, void* f) { uint8_t* p = img + rva; p[0] = 0x48; p[1] = 0xB8; memcpy(p + 2, &f, 8); p[10] = 0xFF; p[11] = 0xE0; };
    stub(rva::kSavePath, (void*)&path_); stub(rva::kFree, (void*)+[](void*) {}); stub(rva::kLoadOf, (void*)+[](uintptr_t, uint32_t) { return -1; });
    vt_[6] = (uintptr_t)img + rva::kSteamLink; make_boxes(site);
    at<Text>(site, off::kTitle) = {"Valley", 6}; at<uint8_t>(box(site, off::kStartBox), off::kReal) = 1; slot("");
    api_.version = 5; api_.game = img; api_.game_id = T7_BUILD; api_.HookCall = hook;
    api_.Log = [](const char*, const char* f, ...) { static int n; if (n++ > 400) return; va_list a; va_start(a, f); printf("   "); vprintf(f, a); puts(""); va_end(a); };
    api_.Setting = [](const char*, const char* s, char* o, int n) { const char* v = ""; for (const auto& k : kSettings) if (!strcmp(k.name, s)) v = k.def; if (const auto i = ini_.find(s); i != ini_.end()) v = i->second.c_str(); strncpy_s(o, n, v, _TRUNCATE); return 1; };
    api_.SetSetting = [](const char*, const char* s, const char* v) { ini_[s] = v; return 1; };
    api_.Subscribe = [](const char*, int, void*) { return 1; }; api_.Toast = [](const char* t) { toasts_ += t; }; api_.FreeMouse = [](const char*, int) {};
    api_.ImGui = [](MLImGui*) { return 0; }; api_.KeyPressed = api_.KeyHeld = [](const char*, const char*) { return 0; }; api_.KeyName = [](const char*, const char*, char* o, int) { *o = 0; return 0; };
    api_.Session = [](int* p) { if (p) *p = player_; return (int)online_; }; api_.Controlled = [](uintptr_t) -> uintptr_t { return 0; }; api_.Simulator = [](uintptr_t, uintptr_t) { return 0; }; api_.MachineName = [](uintptr_t, char*, int) { return 0; };
    CreateDirectoryW(mod_configs().c_str(), nullptr); DeleteFileW(scores_file().c_str());
    SetUnhandledExceptionFilter([](EXCEPTION_POINTERS* e) -> LONG { printf("CRASH %lx at +%llx, line %d\n", e->ExceptionRecord->ExceptionCode, (unsigned long long)((uintptr_t)e->ExceptionRecord->ExceptionAddress - (uintptr_t)GetModuleHandleW(nullptr)), line_); return EXCEPTION_EXECUTE_HANDLER; });
    DllMain(GetModuleHandleW(nullptr), DLL_PROCESS_ATTACH, nullptr); CHECK(!g_off && t7keys::On() && g_saves_seen && g_account_seen);
    puts("alone"); alone(); puts("as host"); host(); puts("as guest"); guest(); puts("rescues"); rescues(); puts("on foot"); on_foot(); CHECK(!g_off); puts("in other languages"); tongues();
    printf(fails ? "%d FAILED\n" : "switch passed\n", fails);
    fflush(stdout); TerminateProcess(GetCurrentProcess(), fails != 0);
}
