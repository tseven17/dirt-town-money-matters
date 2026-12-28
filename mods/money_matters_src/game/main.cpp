// Money Matters: who made how much from delivering. Hooks the game's sales, keeps the boards and their file.
#include "mm.h"
#include "lock.h"
#include "respawn.h"
#include "pay.h"
#include "upgrades.h"
#include "upgrade_rules.h"
#include "watch.h"
#include "work.h"
#include "awards.h"
#include "machine_types.h"
#include "one_game.h"
#include "plain.h"
#include "read_file.h"
#include "save_watch.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <random>
#include <set>

namespace mm {
const MLApi* ml;
bool g_off;
std::recursive_mutex g_lock;
Store g_store;
std::string g_me, g_name;

void fault(const char* where, unsigned long code) {
    if (g_off) return;
    g_off = true;
    ml->Log(MOD, "fault 0x%08lX in %s: off until the next start (the game's own pay is not affected)", code, where);
}
bool yes(const char* setting, bool otherwise) {
    char t[24] = "", w[24] = "";
    ml->Setting(MOD, setting, t, sizeof t);
    size_t n = 0;
    for (char c : t) if (c && c != '"' && c != '\'' && c != ' ') w[n++] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
    for (const char* k : {"true", "t", "yes", "y", "on", "1", "enabled", "enable"}) if (!strcmp(w, k)) return true;
    for (const char* k : {"false", "f", "no", "n", "off", "0", "disabled", "disable"}) if (!strcmp(w, k)) return false;
    return otherwise;                                    // not a word it knows
}
std::string str(uintptr_t t) {
    const Text& s = at<Text>(t);
    return s.p && s.n < 512 ? std::string(s.p, (size_t)s.n) : std::string();
}

namespace {
uintptr_t base() { return (uintptr_t)ml->game; }
long long now() { return (long long)time(nullptr); }

// ---- sales: the hooks only note them, the tick books them
struct Sold { bool truck; int player, load; double money, tonnes; int tick, n; SalePart parts[12]; bool split; double part; };            // split: a truck's money the game paid nobody. part: how much of it the game paid this player, 1 all
Sold g_sold[64];
int g_nsold;
std::mutex g_sold_lock;
bool sold(uintptr_t site, bool truck, int player, int load, double money, double tonnes, List parts = {}, bool split = false, double part = 1) {
    std::lock_guard<std::mutex> l(g_sold_lock);
    if (g_nsold >= 64) return false;
    Sold& s = g_sold[g_nsold];
    s = {truck, player, load, money, tonnes, at<int>(site, off::kTick)};
    s.split = split; s.part = part;
    if (parts.p && parts.n < 1000) for (uint64_t i = 0; i < parts.n && s.n < 12; i++) s.parts[s.n++] = at<SalePart>(parts.p + i * sizeof(SalePart));
    g_nsold++;
    return true;
}
bool is_truck(uintptr_t site, int load) {
    List t = at<List>(site, off::kTrucks);
    for (uint64_t i = 0; i < t.n && i < 64; i++) if (at<int>(t.p + i * off::kTruckSize, off::kTruckLoad) == load) return true;
    return false;
}
using BookFn = void (*)(uintptr_t, uintptr_t, const char*, int, void*);
BookFn g_book[2];
double g_unpaid;                                         // truck money the game paid nobody and that is not split yet, and what of a sale is held back until the desk has seen it
bool others_filled() {                                   // the hopper holds what someone other than this player tipped in
    std::lock_guard<std::recursive_mutex> l(g_lock);
    const Board* b = current();
    const std::string me = g_me.empty() ? "n:" + g_name : g_me;
    return b && std::any_of(b->hopper.begin(), b->hopper.end(), [&](auto& f) { return f.first != me && f.second.value > 0; });
}
double part_now() { std::lock_guard<std::recursive_mutex> l(g_lock); return desk().keep((long long)time(nullptr)); }
Share note_own(uintptr_t site, uintptr_t sale, bool truck, int load, double* part) {      // gives what the game is to pay this player for it
    __try {
        const Share s = truck && is_guest() ? Share::Game : pay_share(site, true, truck, 0, truck && others_filled());
        // held back only where all of it is this player's; a crew share is the game's own business
        if (pay_available() && !(truck && is_guest()) && (s == Share::All || (s == Share::Game && at<uint64_t>(site, pay_at::kCrewCount) <= 1))) *part = part_now();
        if (at<uint8_t>(site, off::kResim)) return s;
        const bool noted = sold(site, truck, -1, load, at<double>(sale, 0x20), at<double>(sale, 0x18), at<List>(sale), s == Share::None, *part);
        if (!noted) *part = 1;                           // nobody would pay the rest
        return noted || s != Share::None ? s : Share::Game;
    } __except (EXCEPTION_EXECUTE_HANDLER) { fault("a sale", GetExceptionCode()); *part = 1; return Share::Game; }
}
template <int K> void on_book(uintptr_t site, uintptr_t sale, const char* name, int load, void* rocks) {
    if (!g_off) { double part = 1; const Share s = note_own(site, sale, K == 1, load, &part); pay_next(s, part); }
    g_book[K](site, sale, name, load, rocks);
    pay_next(Share::Game);
}
using PeerFn = void (*)(uintptr_t, int, double, double, int, uint32_t, void*);
PeerFn g_peer;
void note_peer(uintptr_t site, int player, double tonnes, double money, uint32_t id) {
    __try {
        if (at<uint8_t>(site, off::kResim)) return;
        const int load = ((int (*)(uintptr_t, uint32_t))(base() + rva::kLoadOf))(site, id);
        sold(site, load >= 0 && is_truck(site, load), player, load, money, tonnes);
    } __except (EXCEPTION_EXECUTE_HANDLER) { fault("a peer's sale", GetExceptionCode()); }
}
void on_peer(uintptr_t site, int player, double tonnes, double money, int crew, uint32_t id, void* rocks) {
    if (!g_off) { note_peer(site, player, tonnes, money, id); pay_next(pay_share(site, false, false, crew)); }
    g_peer(site, player, tonnes, money, crew, id, rocks);
    pay_next(Share::Game);
}

// ---- who is who
int g_player;                                            // this game's player number
}  // namespace
bool place(uintptr_t machine, double* xyz) {
    alignas(32) double c[4] = {};
    (*(void* (***)(double*, uintptr_t))machine)[off::kPosSlot / 8](c, machine);
    xyz[0] = c[0]; xyz[1] = c[1]; xyz[2] = c[2];
    return std::isfinite(c[0]) && std::isfinite(c[1]) && std::isfinite(c[2]);
}
namespace {
std::string name_of(uintptr_t site, int player) {
    List c = at<List>(site, off::kCrew);
    for (uint64_t i = 0; i < c.n && i < 32; i++)
        if (at<int>(c.p + i * off::kCrewSize) == player) return str(c.p + i * off::kCrewSize + 8);
    return "";
}
}  // namespace
Who who(uintptr_t site, int player) {
    if (player < 0 || player == g_player) return {g_me.empty() ? "n:" + g_name : g_me, g_name};
    std::string n = name_of(site, player);
    if (n.empty()) n = "Player " + std::to_string(player + 1);
    const uint64_t id = net_player(player);
    if (!id) if (const Board* b = current()) for (const Row& r : b->rows) if (r.name == n && !r.id.starts_with("n:")) return {r.id, n};
    return {id ? std::to_string(id) : "n:" + n, n};
}
namespace {

// ---- the current game
std::string g_uid, g_save, g_title;                       // g_save: the slot the board belongs to
SaveWatch g_saving;
bool g_saves_seen, g_account_seen;                       // the hooks on the game's saving are in
std::set<std::string> g_cards;                           // as a guest: who the host sent a card of
int g_host_boards;                                       // as a guest: how many boards this host has sent
bool g_read;                                             // the scores file was read, or there is none
bool g_soft;                                             // news that can wait a minute for the file
ULONGLONG g_soft_at;
uintptr_t g_site;
int g_loaded, g_last_tick;
bool g_guest, g_dirty;
int upgrade_limit() {                                    // the host's own choice: 0 off, else the highest level
    if (!yes("upgrades", false)) return 0;
    char t[24] = "";
    ml->Setting(MOD, "highest upgrade level", t, sizeof t);
    const char* p = t;
    while (*p == '"' || *p == '\'' || *p == ' ') p++;
    return *p >= '0' && *p <= '9' ? std::min(atoi(p), kUpLevels) : kUpLevels;
}
int g_ups_mine, g_ups_host;                              // the highest upgrade level: this player's choice; the host's
RespawnRule respawn_choice() {                           // the host's own
    auto text = [](const char* s) { char t[48] = ""; ml->Setting(MOD, s, t, sizeof t); return std::string(t); };
    const RespawnRule d;
    return sane({tele_mode(text("teleporting")), whole_number(text("respawn cost"), d.cost), whole_number(text("respawn cost climb"), d.climb), whole_number(text("respawn cost cools"), d.cool)});
}
RespawnRule g_respawn_mine, g_respawn_host;
bool g_pay_mine, g_pay_host, g_pay_told;                 // only who delivers is paid: this player's choice; the host's; it has said so
ULONGLONG g_pay_at;                                      // when the host was last there
bool g_lock_mine, g_lock_host;                           // modded vehicles have to be bought: this player's choice; the host's
unsigned g_version = 1;                                  // goes up with every change the others should hear of
std::vector<Sale> g_own;                                 // as a guest: this game's own sales, for the host to learn the ores
int g_host_tick;                                         // as a guest: this game's tick when the host's board last came
std::set<std::tuple<std::string, int, double>> g_named;  // as the host: guests' sales that gave their ores already; they are told again and again
std::vector<std::string> g_ores;
std::vector<Who> g_present;                              // looked up on the game's tick
int g_ping;                                              // as a guest: what the host measured
ULONGLONG g_save_at, g_feed_at, g_spill_at, g_ids_at, g_profile_at;

std::string new_uid() {
    std::random_device r;
    char t[24];
    print(t, sizeof t, "%08x%08x", r(), r());
    return t;
}

std::wstring scores_file() { return mod_configs() + L"money_matters_scores.txt"; }
void save_scores(bool all = false) {
    if (g_read) work_save();                             // first: how far the trucks were paid is in the scores, the rest is there
    if (!g_read || !(g_dirty || (g_soft && (all || GetTickCount64() >= g_soft_at)))) return;
    trim_store(g_store, g_me, g_uid);
    if (Board* b = current(); b && b->kind == Kind::Mine && !g_guest) b->pay = pay_list(false);
    g_store.taken = pay_taken();
    g_soft_at = GetTickCount64() + 60000;
    const bool ok = write_file(scores_file(), write_store(g_store));
    static bool told;
    if (!ok && !told) { told = true; ml->Log(MOD, "cannot write the scores (error %lu); trying again", GetLastError()); }
    if (ok) g_dirty = g_soft = false;
}
void load_scores() {
    static HANDLE alone;
    if (!hold_alone(scores_file() + L".lock", alone)) {
        static bool told;
        if (!told) { told = true; ml->Log(MOD, "another running Dirt Town has the scores file: waiting until it is closed. Sales made here until then are not counted"); }
        return;
    }
    std::string text;
    if ((g_read = is_missing(scores_file()))) { work_load(mod_configs()); return; }
    if (!read_file(scores_file(), text)) {               // held by a virus scanner or a backup: it must not be written over
        static bool told;
        if (!told) { told = true; ml->Log(MOD, "the scores file cannot be opened yet: trying again"); }
        return;
    }
    if (read_store(text, g_store)) { g_read = true; pay_taken() = g_store.taken; work_load(mod_configs()); ml->Log(MOD, "%zu game(s) and %zu profile(s) read", g_store.boards.size(), g_store.profiles.size()); return; }
    g_store = {};
    if (!CopyFileW(scores_file().c_str(), (scores_file() + L".broken").c_str(), FALSE)) {        // only written over once it is kept
        static bool told;
        if (!told) { told = true; ml->Log(MOD, "the scores file is damaged and cannot be copied (error %lu): trying again", GetLastError()); }
        return;
    }
    g_read = true;
    work_load(mod_configs());
    ml->Log(MOD, "the scores file cannot be read: kept as money_matters_scores.txt.broken, starting a new one");
}

std::string save_path(uintptr_t site) {
    std::string s = str(site + 0x5DC0);                  // the slot, when one was picked
    if (!s.empty()) return s;
    alignas(16) uintptr_t out[4] = {};                   // else the map's first slot, as the game works it out
    ((void* (*)(void*, uintptr_t))(base() + rva::kSavePath))(out, site);
    s = str((uintptr_t)out);
    if (out[0] && out[0] != (uintptr_t)&out[2]) ((void (*)(void*))(base() + rva::kFree))((void*)out[0]);
    return s;
}

void save_to(const std::string& path) {                  // this one is written there, whole: the board goes with it
    Board* b = current();
    if (g_guest || path.empty() || path == g_save || !b) return;
    take_slot(g_store, *b, path);
    g_save = path; b->map = map_label(g_title, path);
    g_dirty = true;
}

void end_game() {
    if (g_uid.empty()) return;
    if (!g_guest && pay_settle()) g_dirty = true;
    work_end();
    save_scores(true);
    g_saving.forget();
    g_uid.clear(); g_save.clear(); g_cards.clear(); g_host_boards = 0; g_site = 0;
    g_own.clear(); g_named.clear(); g_host_tick = 0; g_ores.clear(); g_present.clear(); g_ping = 0;
    contest_drop(); spill_drop(); activity_drop();
    g_lock_host = false; g_respawn_host = {}; g_pay_host = g_pay_told = false; pay_end();
    g_ups_host = 0;
}

void own_view(const std::string& map, const std::string& host_id) {   // as a guest: a board of what this game sees by itself
    Board b;
    b.uid = g_uid = new_uid(); b.kind = Kind::Seen; b.map = map; b.host_id = host_id; b.created = b.last = now(); b.clean = {0, 0, 0};
    drop_empty(g_store);
    g_store.boards.push_back(b);
    spill_drop();                                        // what the beds held when this game last looked is old
}
void begin(uintptr_t site, bool guest) {
    const std::string title = g_title = str(site + off::kTitle);
    g_site = site; g_guest = guest; g_loaded = at<int>(site, off::kLoadedTick);
    { std::lock_guard<std::mutex> l(g_sold_lock); g_nsold = 0; }
    pay_account(false);
    if (guest) {
        own_view(map_label(title, ""), "");
        work_begin(true, "", "", 0);
        ml->Log(MOD, "in someone's game on %s: waiting for the host's scoreboard", title.c_str());
    } else {
        // a new game has no save until the game writes one: until then the slot's last board stays that save's
        const std::string slot = save_path(site);
        g_save = g_loaded < 0 ? "" : slot;
        const std::string map = map_label(title, slot);
        Board& b = start_game(g_store, g_save, map, g_loaded, now(), new_uid());
        pay_new_game(b.pay);
        g_uid = b.uid;
        if (!g_saves_seen) save_to(slot);                // nobody will say when
        work_begin(false, b.uid, new_uid(), g_loaded);
        ml->Log(MOD, "%s: %s, %s, %zu player(s) on the board", map.c_str(), g_loaded < 0 ? "a new game" : "a loaded game",
                b.rows.empty() ? "nothing sold yet" : "going on", b.rows.size());
    }
    changed();
}

// ---- the load-out's hopper: its trucks sell for everyone who filled it, by the worth of what went in
}  // namespace
Amount worth(uintptr_t site, uint64_t material, double tonnes) {
    return {tonnes * at<float>(at<List>(site, off::kMaterials).p + material * off::kMaterialSize, off::kPrice), tonnes};
}
std::string material_name(uintptr_t site, uint64_t material) {
    const List mats = at<List>(site, off::kMaterials);
    const char* n = material < mats.n && mats.n <= 64 ? at<const char*>(mats.p + material * off::kMaterialSize) : nullptr;
    return n ? std::string(n, strnlen(n, 60)) : std::string();
}
namespace {
// the ores a contest can be about: what pays, by the name players know
void find_ores(uintptr_t site) {
    const List mats = at<List>(site, off::kMaterials);
    std::vector<std::pair<float, std::string>> v;
    for (uint64_t m = 0; m < mats.n && mats.n <= 64; m++) {
        const float price = at<float>(mats.p + m * off::kMaterialSize, off::kPrice);
        if (const std::string n = material_name(site, m); price >= 100 && !n.empty()) v.push_back({price, ore_name(n)});
    }
    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; });
    for (auto& [p, name] : v) {
        const std::string n = name.substr(0, name.find(' '));                // quartz and quartz gravel are one contest
        if (std::find(g_ores.begin(), g_ores.end(), n) == g_ores.end() && g_ores.size() < 3) g_ores.push_back(n);
    }
}

struct Volumes { double* m3; uint64_t n, cap; };
double g_level[64];
bool g_level_known;
struct Load { double m3 = 0; ULONGLONG fell = 0; };
std::vector<Load> g_loads;

double flat(const double* a, const double* b) { return std::hypot(a[0] - b[0], a[2] - b[2]); }
double soil(uintptr_t load) {                            // the soil in a bed or bucket, m3: a sum over its columns
    List c = at<List>(load, 0x128);
    if (!c.p || c.n > 100000) return 0;
    double s = 0;
    for (uint64_t i = 0; i < c.n; i++) for (int k = 0; k < 4; k++) { float h = at<float>(c.p + i * 32, 0x10 + k * 4); if (h > 0) s += h; }
    return s * at<float>(load, 0x118) * at<float>(load, 0x11C);
}

int tipper(uintptr_t site, const double* hopper, ULONGLONG ms) {
    const List machines = at<List>(site, off::kMachines), sims = at<List>(site, off::kSimulators), loads = at<List>(site, off::kLoads);
    const bool online = sims.n >= machines.n && ml->Session(nullptr);
    const uintptr_t mine = ml->Controlled(site);
    const long long first = at<long long>(site, off::kWalkers);
    double me[3] = {};
    const bool seated = mine && place(mine, me);
    int best = -1;
    double best_d = 1e9;
    for (uint64_t i = 0; i < machines.n && i < 4096; i++) {
        const uintptr_t m = at<uintptr_t>(machines.p + i * 8);
        if (!m || i == at<uint64_t>(site, off::kFeeder)) continue;
        const int p = online ? at<int>(sims.p + i * 4) : 0;
        if (p < 0 || p > 31 || (long long)i == first + p) continue;                    // a figure on foot fills nothing
        double at_[3];
        if (!place(m, at_)) continue;
        double d = flat(at_, hopper);
        if (d > 30) continue;
        // the host also stands for machines nobody drives: only what is at this player's own seat counts for them
        if (p == g_player && m != mine && !(seated && flat(at_, me) < 15)) continue;
        for (uint64_t k = 0; k < loads.n && k < g_loads.size(); k++)                   // one that just emptied goes first
            if (g_loads[k].fell && ms - g_loads[k].fell < 5000 && flat(&at<double>(loads.p + k * off::kLoadSize, off::kLoadPos), at_) < 10) { d -= 100; break; }
        if (d < best_d) { best_d = d; best = p; }
    }
    return best;
}

void watch_hopper(uintptr_t site, Board& b, ULONGLONG ms) {
    const List loads = at<List>(site, off::kLoads), machines = at<List>(site, off::kMachines), mats = at<List>(site, off::kMaterials);
    const uint64_t feeder = at<uint64_t>(site, off::kFeeder);
    if (!at<uint8_t>(site, off::kFeederOn) || feeder >= machines.n || loads.n > 4096 || mats.n > 64) { g_level_known = false; return; }
    const uintptr_t fm = at<uintptr_t>(machines.p + feeder * 8);
    if (!fm) { g_level_known = false; return; }
    if (g_loads.size() != loads.n) { g_loads.assign((size_t)loads.n, {}); g_level_known = false; }
    auto machine_of = (uintptr_t (*)(uintptr_t, int))(base() + rva::kLoadMachine);
    double level[64] = {}, hopper[3] = {};
    bool found = false;
    for (int k = 0; k < (int)loads.n; k++) {
        const uintptr_t l = loads.p + k * off::kLoadSize;
        if (machine_of(site, k) == fm) {
            Volumes v = {};
            ((void* (*)(void*, uintptr_t, int))(base() + rva::kLoadVolumes))(&v, site, k);
            for (uint64_t m = 0; m < v.n && m < mats.n; m++) level[m] += v.m3[m];
            if (v.m3) ((void (*)(void*))(base() + rva::kFree))(v.m3);
            if (!found) memcpy(hopper, &at<double>(l, off::kLoadPos), sizeof hopper);
            found = true;
        } else {
            const double m3 = soil(l);
            if (m3 < g_loads[k].m3 - 0.02 && !is_truck(site, k)) g_loads[k].fell = ms;
            g_loads[k].m3 = m3;
        }
    }
    if (!found) { g_level_known = false; return; }
    double value = 0, tonnes = 0, m3 = 0;
    Ores ores;
    for (uint64_t m = 0; m < mats.n; m++) {
        const double up = level[m] - g_level[m];
        if (!g_level_known || up <= 0) { g_level[m] = level[m]; continue; }
        const double t = up * at<float>(mats.p + m * off::kMaterialSize, off::kDensity) / 1000;
        m3 += up; tonnes += t; value += t * at<float>(mats.p + m * off::kMaterialSize, off::kPrice);
        if (const std::string n = material_name(site, m); !n.empty()) ores[n] = worth(site, m, t);
    }
    const bool rose = g_level_known && m3 > 0.02;        // less than that adds up until it is
    g_level_known = true;
    if (!rose) return;
    memcpy(g_level, level, sizeof g_level);
    if (const int p = tipper(site, hopper, ms); p >= 0) {
        const Who w = who(site, p);
        static std::string last;
        if (last != w.id) { last = w.id; ml->Log(MOD, "%s fills the load-out", w.name.c_str()); }
        const bool fresh = !b.hopper.count(w.id);
        add_fed(b, w.id, w.name, value, tonnes, ores);
        desk().fed(w.id, ores, at<int>(site, off::kTick));
        b.fed = at<int>(site, off::kTick);
        g_soft = true;
        if (fresh) g_version++;
    }
}

// ---- this player: name, Steam id, hours
std::string seat(uintptr_t site) {                       // the name on the station's card; else "delivered_bulldozer_d11_2" -> "Bulldozer D11"; "" on foot
    char t[96] = "";
    const uintptr_t m = ml->Controlled(site);
    if (!m || !ml->MachineName(m, t, sizeof t)) return "";
    std::string n = t;
    if (n.starts_with("walker")) return "";
    const List machines = at<List>(site, off::kMachines), keys = at<List>(site, act_at::kKeys);
    if (const int i = at<int>(site, act_at::kDriven); i >= 0 && (uint64_t)i < machines.n && (uint64_t)i < keys.n && at<uintptr_t>(machines.p + i * 8) == m)
        if (const std::string s = shown_name(str(at<uintptr_t>(keys.p + i * 8))); !s.empty()) return s;
    if (n.starts_with("delivered_")) n.erase(0, 10);
    const size_t u = n.rfind('_');
    if (u != std::string::npos && n.size() - u <= 3 && n.find_first_not_of("0123456789", u + 1) == std::string::npos && u + 1 < n.size()) n.resize(u);
    return pretty(n);
}
// the logbook as it stands in the game: it holds the hours from before the mod too, so its file is not read. Names and classes stay when a machine's mod is gone
bool read_hours(uintptr_t site, Profile& p) {
    std::vector<Machine> had = p.machines, now_;
    if (!read_live_logbook(site, now_)) return false;    // what was known stays
    p.machines = std::move(now_);
    p.hours = p.moved = 0;
    for (auto& m : p.machines) { p.hours += m.hours; p.moved += m.tonnes; }
    sort_machines(p.machines);
    keep_names(had, p.machines);
    int files = 0;
    p.types.clear();
    for (Machine& m : p.machines) {
        if (const std::string s = shown_name(m.name); !s.empty()) m.shown = s;
        if (const int c = machine_class(m.name, m.type < 0 && files < 2); c >= 0) { files += m.type < 0; m.type = c; }      // a mod's file or two at a time
        p.types[m.type >= 0 ? m.type : class_of(m.name, machine_name(m))] += m.hours;
    }
    return true;
}
void work_awards(Profile& p, bool ready) {
    Deeds& d = p.deeds;
    if (ready && !p.machines.empty()) { int n = 0; for (auto& m : p.machines) n += m.recoveries; watch_upright(d, p.hours, n); }
    if (Board* b = current()) watch_clean(d, *b, g_me);
    count_company(g_store, g_me, d);
    if (upgrades_levels(p.ups)) p.ups_known = true;
    if (!ready) return;                                  // else the first summary would miss the hours
    const bool first = !d.told;
    const auto made = give_awards(p, now());
    if (first) { g_dirty = true; ml->Log(MOD, "%zu badge(s) for what was done before", made.size()); }
    if (made.empty()) return;
    changed();
    const auto& kinds = award_kinds();
    if (!first) for (auto& e : made) ml->Log(MOD, "badge: %s %s", kinds[e.kind].id, step_name(kinds[e.kind], e.step));
    if (!yes("achievement messages")) return;
    badge_pop(made, first);
    if (first || !yes("share profile", false)) return;
    const Earned* best = &made[0];                       // the others hear of one, however many there were
    for (auto& e : made) if (e.step > best->step) best = &e;
    tell_badge(kinds[best->kind].id, best->step, (int)made.size() - 1);
}
void refresh_profile(uintptr_t site) {
    if (g_me.empty()) steam_self();
    if (g_me.empty()) return;
    Profile& p = g_store.profiles[g_me];
    const Profile was = p;
    p.id = g_me; p.name = g_name; p.money = p.tonnes = 0; p.ores.clear(); p.seen = now();
    p.driving = seat(site);
    if (const int l = steam_level(g_me)) p.level = l;
    const Row all = overall_of(g_store, g_me);
    p.money = all.money; p.tonnes = all.tonnes; p.loads = all.loads; p.ores = all.ores;
    std::map<std::string, int> maps;
    p.games = 0;
    p.best_game = p.best_sale = 0;
    for (const Board& b : g_store.boards)
        for (const Row& r : b.rows) {
            if (r.id != g_me || r.money <= 0) continue;
            p.games += !stands_twice(g_store, b);        // else one game counts as two
            maps[b.map.substr(0, b.map.find(" (save "))] = 1;
            p.best_game = std::max(p.best_game, r.money);
            p.best_sale = std::max(p.best_sale, r.best);
        }
    p.maps = (int)maps.size();
    if (at<uint8_t>(site, up_at::kReal) && !at<uint8_t>(site, up_at::kEditor)) {      // out of the running game, not its files
        if (const double m = at<double>(site, pay_at::kMoney); std::isfinite(m)) p.account = m;
        p.deeds.owned = std::max(p.deeds.owned, owned_count(site));
    }
    static bool tidied;                                  // balances of others that versions before 1.5 wrote down
    if (!std::exchange(tidied, true)) for (auto& [id, o] : g_store.profiles) if (id != g_me && o.account != 0) { o.account = 0; g_dirty = true; }
    static int tries;                                    // a player without a logbook or a record yet is ready too, a little later
    int level = 1, firm = 0;
    const Person s = desk().total(&level, &firm);
    p.jobs = {s.done, s.rush, s.clean, s.together, level > 1 ? level : 0, firm > 1 ? firm : 0, s.bonus};
    const bool hours = read_hours(site, p), ready = (hours && upgrades_levels(p.ups)) || ++tries > 3;
    work_awards(p, ready);
    if (p.work.seated() != was.work.seated()) g_soft = true;
    if (was.money != p.money || was.hours != p.hours || was.account != p.account || was.name != p.name || was.driving != p.driving || was.level != p.level) changed();
}

void book(uintptr_t site, Board& b) {
    Sold s[64];
    int n;
    { std::lock_guard<std::mutex> l(g_sold_lock); n = g_nsold; memcpy(s, g_sold, sizeof s); g_nsold = 0; }
    for (int i = 0; i < n; i++) g_unpaid += s[i].split ? s[i].money : s[i].money * (1 - s[i].part);
    for (int i = 0; i < n; i++) {
        spill_sold(s[i].load);
        Ores ores;
        for (int k = 0; k < s[i].n; k++)
            if (const std::string m = material_name(site, s[i].parts[k].material); !m.empty() && s[i].parts[k].tonnes > 0) {
                const Amount a = worth(site, s[i].parts[k].material, s[i].parts[k].tonnes);
                ores[m].value += a.value; ores[m].tonnes += a.tonnes;
            }
        if (g_guest && !s[i].truck && s[i].player < 0) {
            g_own.push_back({s[i].tick, g_me, s[i].money, s[i].tonnes, ores});
            if (g_own.size() > 20) g_own.erase(g_own.begin());
        }
        auto own = [&](const std::string& id, bool truck) {   // this player's: the rest of the money, as far as it is due
            const double paid = s[i].money * s[i].part;
            const double more = desk().own_sale(work_sale({s[i].tick, id, s[i].money, s[i].tonnes, ores}, truck), paid, s[i].part < 1, now());
            g_unpaid = std::max(0.0, g_unpaid - (s[i].money - paid));
            if (more > 0) pay_give(site, more);
        };
        auto for_jobs = [&](std::vector<Sale> made) {        // a truck's parts, each player's own
            const std::string me = who(site, -1).id;
            const double paid = s[i].money * s[i].part;
            double all = 0;
            for (Sale& e : made) { const double due = e.id.empty() ? desk().nobodys(e.money, me) : desk().part_of_truck(work_sale(e, true), now()); all += due; if (!e.id.empty()) e.money = due; }
            g_unpaid = std::max(0.0, g_unpaid - (s[i].split ? s[i].money : s[i].money - paid));
            if (!s[i].split && s[i].part < 1 && all > paid) pay_give(site, all - paid);       // alone, with what someone left in the hopper
            return made;
        };
        if (s[i].player < 0 && !s[i].truck) own(who(site, -1).id, false);
        else if (!g_guest && !s[i].truck) work_peer_sale(site, {s[i].tick, who(site, s[i].player).id, s[i].money, s[i].tonnes});
        if (b.kind == Kind::Host) continue;              // the host counts it and sends the board
        // alone, a truck is yours whoever filled it
        const bool alone = g_present.size() <= 1 && std::all_of(b.hopper.begin(), b.hopper.end(), [](auto& f) { return f.first == g_me; });
        if (s[i].truck && alone) {
            b.hopper.clear();
            const Who w = who(site, -1);
            const auto made = add_sale(b, w.id, w.name, s[i].money, s[i].tonnes, s[i].tick, now(), ores);
            contest_sales(made, false);
            if (s[i].split) pay_truck(for_jobs(made), w.id); else own(w.id, true);
        } else if (s[i].truck) {
            const auto made = add_truck(b, s[i].money, s[i].tonnes, s[i].tick, now(), ores);
            contest_sales(made, false);
            const auto parts = for_jobs(made);
            if (s[i].split) pay_truck(parts, who(site, -1).id);
        }
        else {
            const Who w = who(site, s[i].player);
            contest_sales(add_sale(b, w.id, w.name, s[i].money, s[i].tonnes, s[i].tick, now(), ores), false);
            ml->Log(MOD, "%s delivered %.2f t for %.2f", w.name.c_str(), s[i].tonnes, s[i].money);
        }
    }
    if (n) { g_profile_at = 0; changed(); save_scores(); }      // the card, and a badge that this may be
}

void tick(uintptr_t site) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    int player = 0;
    panel_rest();
    if (!g_read) {
        static ULONGLONG at_;
        if (GetTickCount64() < at_) return;
        at_ = GetTickCount64() + 1000;
        load_scores();
        if (!g_read) return;
    }
    const bool online = site && ml->Session(&player);
    const bool guest = (online && player != 0) || (g_guest && site && site == g_site);      // a host's site never turns into a game of your own
    g_player = online ? player : 0;
    if (g_me.empty() || g_name.empty()) steam_self();
    std::string title = site ? str(site + off::kTitle) : "";
    for (char& c : title) if (c >= 'A' && c <= 'Z') c += 32;
    const bool menu = title.empty() || title == "start" || title == "picture";      // the menu's backdrop
    if (menu) {
        end_game(); net_tick(0, false, false); upgrades_tick(0, false); respawn_tick(0, 0, 0);
        if (GetTickCount64() >= g_save_at) { g_save_at = GetTickCount64() + 5000; save_scores(); }      // should it have failed on leaving
        return;
    }
    const ULONGLONG ms = GetTickCount64();
    const int t = at<int>(site, off::kTick), loaded = at<int>(site, off::kLoadedTick);
    if (g_uid.empty() || site != g_site || guest != g_guest || (!guest && (loaded != g_loaded || t < g_last_tick - 120))) {
        end_game();
        g_level_known = false;
        begin(site, guest);
    }
    g_last_tick = t;
    if (ms >= g_profile_at) { g_profile_at = ms + 10000; refresh_profile(site); }
    if (!g_me.empty()) { Board* own = current(); activity_tick(site, g_player, ms, g_store.profiles[g_me].work, own ? &own->work : nullptr); }
    if (g_ores.empty()) find_ores(site);
    Board* b = current();
    if (!b) return;
    if (guest && b->host_id.empty()) if (const uint64_t id = net_player(0)) b->host_id = std::to_string(id);
    book(site, *b);
    if (!(b = current())) return;                        // saving can have trimmed the list: b pointed into it
    if (!guest && ms >= g_feed_at) { g_feed_at = ms + 250; watch_hopper(site, *b, ms); }
    if (ms >= g_spill_at) { g_spill_at = ms + 250; spill_tick(site, *b, ms, g_player, online); }     // else the host counts them
    if (online && b->kind != Kind::Host && ms >= g_ids_at) {
        g_ids_at = ms + 1000;
        for (int p = 0; p < 16; p++) {
            const std::string n = p == g_player ? "" : name_of(site, p);
            if (const uint64_t id = n.empty() ? 0 : net_player(p)) { rename_id(*b, "n:" + n, std::to_string(id)); contest_rename("n:" + n, std::to_string(id)); pay_rename("n:" + n, std::to_string(id)); desk().rename("n:" + n, std::to_string(id)); }
        }
    }
    g_present = look_who(site);
    if (!guest) pay_present(g_present, ms);
    contest_tick();
    if (const bool on = yes("buy modded vehicles", false); on != g_lock_mine) { g_lock_mine = on; changed(); }
    lock_set(guest ? g_lock_host && net_host_has_mod() : g_lock_mine);
    lock_tick(site);
    if (const RespawnRule r = respawn_choice(); !(r == g_respawn_mine)) { g_respawn_mine = r; changed(); }
    if (const bool p = yes("only who delivers is paid"); p != g_pay_mine) { g_pay_mine = p; changed(); }
    // the host's word holds through a gap in the connection, else a sale is paid here and by the host
    if (g_pay_told && net_host_has_mod()) g_pay_at = ms;
    const bool pays = !guest ? g_pay_mine : g_pay_told && g_pay_host && ms - g_pay_at < 180000;
    pay_unsure(guest && !g_pay_told && net_may_hear(), pays);
    pay_set(pays);
    work_tick(site, ms, pays, pay_available());
    respawn_set(!guest ? g_respawn_mine : net_host_has_mod() ? g_respawn_host : RespawnRule{});
    respawn_tick(site, g_player, ms);
    if (guest) if (const Board* h = current(); h && h->kind == Kind::Host) respawn_game(h->uid);
    if (const int n = upgrade_limit(); n != g_ups_mine) { g_ups_mine = n; changed(); }
    upgrades_set(!guest ? g_ups_mine : net_host_has_mod() ? g_ups_host : 0);
    upgrades_tick(site, guest);
    net_tick(site, online, guest);
    work_pay(site);
    work_news();
    if (pay_tick(site)) save_scores();                   // after it: what the host has just said would else be lost with the last tick
    if (guest && net_host_silent())
        if (b = current(); b && b->kind == Kind::Host) { // count on here; should the host's board come back, it stands for both
            ml->Log(MOD, "the host's scoreboard stopped: counting here");
            contest_drop();
            const std::string host = b->uid;
            own_view(std::string(b->map), std::string(b->host_id));
            b = current();
            b->save = host;                              // whose place it takes, however late that one comes back
            for (const Sale& s : g_own) if (s.tick > g_host_tick) { const Who w = who(site, -1); add_sale(*b, w.id, w.name, s.money, s.tonnes, s.tick, now(), s.ores); }     // sold since it was last heard
            changed();
        }
    if (ms >= g_save_at) { g_save_at = ms + 5000; save_scores(); }
}
void keep_what_is_there() { __try { save_scores(true); } __except (EXCEPTION_EXECUTE_HANDLER) {} }
void pay_what_is_left(uintptr_t site) {                  // trucks the game paid nobody for because we would: to the host
    __try {
        for (int i = 0; i < g_nsold; i++) g_unpaid += g_sold[i].split ? g_sold[i].money : g_sold[i].money * (1 - g_sold[i].part);
        g_nsold = 0;
        if (site && g_unpaid > 0) pay_give(site, g_unpaid);
        g_unpaid = 0;
        if (site) pay_tick(site);
        if (site) work_fault(site);
        if (!g_guest && pay_settle()) g_dirty = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
// ---- the game writes to disk: the save, and this player's account. Nobody has to look at those files for that
using SaveFn = uint64_t (*)(uintptr_t, uintptr_t, uint64_t);
SaveFn g_game_save[2];
using SaveEndFn = uint64_t (*)(uintptr_t, uint8_t*, uint64_t);
SaveEndFn g_save_end;
void saved_game(const std::string& path) {
    save_to(path);
    save_scores();                                       // on leaving, no tick may come any more
}
template <int K> void save_written(uintptr_t site, uintptr_t path) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    if (g_uid.empty() || site != g_site) return;
    if (K) { g_saving.forget(); saved_game(str(path)); } else g_saving.begun(str(path));     // the first has only begun: a thread goes on with it
}
void save_ended(bool whole) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    if (const std::string path = g_saving.ended(whole); !path.empty() && !g_uid.empty()) saved_game(path);
}
uint64_t on_save_end(uintptr_t site, uint8_t* whole, uint64_t more) {
    const uint64_t done = g_save_end(site, whole, more);
    if ((uint8_t)done && !g_off) { __try { save_ended(*whole != 0); } __except (EXCEPTION_EXECUTE_HANDLER) { fault("the end of a save", GetExceptionCode()); } }
    return done;
}
template <int K> uint64_t on_save(uintptr_t site, uintptr_t path, uint64_t more) {
    const uint64_t ok = g_game_save[K](site, path, more);
    if ((uint8_t)ok && !g_off) { __try { save_written<K>(site, path); } __except (EXCEPTION_EXECUTE_HANDLER) { fault("a save", GetExceptionCode()); } }
    return ok;
}
using AccountFn = void (*)(uintptr_t, double);
AccountFn g_game_account[2];
void saved_account() {                                   // what was bought or paid until now is in there. Also when the mod is off: else it would be paid again
    std::lock_guard<std::recursive_mutex> l(g_lock);
    const Patient patient;
    pay_account(true);
    upgrades_saved();
    lock_saved();
    save_scores(true);
}
template <int K> void on_account(uintptr_t owned, double money) {
    g_game_account[K](owned, money);
    __try { saved_account(); } __except (EXCEPTION_EXECUTE_HANDLER) { fault("the account", GetExceptionCode()); }
}
void saves_start() {
    g_saves_seen = ml->HookCall(MOD, rva::kSaveCalls[0], rva::kSaves[0], (void*)&on_save<0>, (void**)&g_game_save[0]) &&
                   ml->HookCall(MOD, rva::kSaveCalls[1], rva::kSaves[1], (void*)&on_save<1>, (void**)&g_game_save[1]) &&
                   ml->HookCall(MOD, rva::kSaveEndCall, rva::kSaveEnd, (void*)&on_save_end, (void**)&g_save_end);
    g_account_seen = ml->HookCall(MOD, rva::kAccountCalls[0], rva::kAccountWrite, (void*)&on_account<0>, (void**)&g_game_account[0]) &&
                     ml->HookCall(MOD, rva::kAccountCalls[1], rva::kAccountWrite, (void*)&on_account<1>, (void**)&g_game_account[1]);
    if (!g_saves_seen || !g_account_seen) ml->Log(MOD, "the game's saving could not be hooked: after a crash, a purchase or a payment may stand although the account does not have it");
}
void on_tick(uintptr_t site) {
    static bool kept;
    if (g_off) { if (!kept) { kept = true; pay_what_is_left(site); keep_what_is_there(); lock_stop(); respawn_stop(); upgrades_stop(); } upgrades_tick(site, false); return; }
    __try { tick(site); } __except (EXCEPTION_EXECUTE_HANDLER) { fault("the tick", GetExceptionCode()); }
}
void on_frame(uintptr_t site) {
    static bool freed;
    if (g_off) { if (!freed) { freed = true; ml->FreeMouse(MOD, 0); } return; }
    __try { panel_frame(site); } __except (EXCEPTION_EXECUTE_HANDLER) { fault("the panel", GetExceptionCode()); }
}

void start() {
    load_scores();
    int in = ml->HookCall(MOD, rva::kSellPoint, rva::kBookSale, (void*)&on_book<0>, (void**)&g_book[0]);
    in += ml->HookCall(MOD, rva::kSellTruck, rva::kBookSale, (void*)&on_book<1>, (void**)&g_book[1]);
    in += ml->HookCall(MOD, rva::kPeerSaleCall, rva::kPeerSale, (void*)&on_peer, (void**)&g_peer);
    if (in != 3) { g_off = true; ml->Log(MOD, "%d of 3 sale hooks in: off", in); return; }
    saves_start();
    net_start();
    lock_start();
    pay_start();
    respawn_start();                                     // after the lock: it shares the board's hook
    upgrades_start();
    spill_start();
    if (!ml->Subscribe(MOD, ML_TICK, (void*)&on_tick) || !ml->Subscribe(MOD, ML_FRAME, (void*)&on_frame)) { g_off = true; ml->Log(MOD, "no tick or frame event: off"); return; }
    ml->Log(MOD, "scoreboard on");
}
}  // namespace

void changed() { g_dirty = true; g_version++; }
bool is_guest() { return g_guest; }
bool account_watched() { return g_account_seen; }
bool known_ore(const std::string& o) { return std::find(g_ores.begin(), g_ores.end(), o) != g_ores.end(); }
void forget_board(const std::string& uid) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    if (uid == g_uid) return;
    if (std::erase_if(g_store.boards, [&](const Board& b) { return b.uid == uid; })) { g_profile_at = 0; desk().forget(uid); changed(); }
}
std::vector<Who> present() { return g_present; }
std::vector<Who> look_who(uintptr_t site) {
    std::vector<Who> v;
    if (!site) return v;
    v.push_back(who(site, -1));
    if (!ml->Session(nullptr)) return v;
    for (int p = 0; p < 16; p++) if (p != g_player && !name_of(site, p).empty()) v.push_back(who(site, p));
    return v;
}

Board* current() { return g_uid.empty() ? nullptr : find_board(g_store, g_uid); }

// a version before 1.5 sends the bank balance without having asked its player: it is not kept or passed on
static bool before_jobs(const std::string& text) { return text.find("\nj") == std::string::npos; }
void got_host(Store& msg, uint64_t host, const std::string& host_name, const std::string& text) {
    if (!g_guest || g_uid.empty()) return;
    for (const Act& a : msg.acts) if (a.from != g_me) show_act(a);
    std::set<std::string> here;                          // cards only of who is on the board or in the game
    for (const Who& w : present()) here.insert(w.id);
    for (const Board& b : msg.boards) for (const Row& r : b.rows) here.insert(r.id);
    for (auto& [id, p] : msg.profiles) {
        if (id == g_me) g_ping = p.ping;
        else if (here.count(id)) { if (before_jobs(text)) p.account = 0; p.seen = now(); g_store.profiles[id] = p; g_cards.insert(id); }
    }
    if (msg.boards.empty()) return;
    desk().hear_host(text, now());
    contest_from_host(msg.contest);
    g_lock_host = msg.lock; g_respawn_host = msg.respawn;
    g_pay_host = msg.pay.on; g_pay_told = true; g_pay_at = GetTickCount64();
    if (pay_heard(msg.pay, g_me)) g_dirty = true;
    g_ups_host = msg.upgrades;
    const std::string uid = msg.boards[0].uid;
    msg.boards[0].last = std::min(msg.boards[0].last, now());
    if (uid != g_uid && !find_board(g_store, uid) && ++g_host_boards > 5) return;       // no host has that many games in one session
    if (const Board* had = uid == g_uid ? current() : nullptr; had && yes("spill messages"))
        for (const Row& r : msg.boards[0].rows) for (const Row& o : had->rows)
            if (o.id == r.id && r.id != g_me && r.tips + r.dumps + r.ways > o.tips + o.dumps + o.ways && r.lost > o.lost) {
                char t[128];
                const double d = r.lost - o.lost;
                print(t, sizeof t, "%s %s %.*f t of ore%s", clip(r.name, 40).c_str(), r.tips > o.tips ? "tipped over and lost" : r.ways > o.ways ? "lost" : "dumped", d < 10, d, r.tips <= o.tips && r.ways > o.ways ? " on the way" : "");
                ml->Toast(t);
            }
    if (!take_host_board(g_store, msg.boards[0], host_name, std::to_string(host))) return;
    if (uid != g_uid) {                                  // the host saw everything this game saw: its board stands for both
        if (const Board* seen = current(); seen && seen->kind == Kind::Seen) if (Board* b = find_board(g_store, uid)) { b->work.add(seen->work); if (!seen->rows.empty()) b->clean = {}; }
        std::erase_if(g_store.boards, [](const Board& b) { return b.uid == g_uid && b.kind == Kind::Seen; });
        g_uid = uid;
        ml->Log(MOD, "the host's scoreboard came in");
        g_dirty = true;
    }
    g_host_tick = g_last_tick;
    g_soft = true;
}
void got_guest(Store& msg, uint64_t from, const std::string& text) {
    const std::string sender = std::to_string(from);
    std::string name;                                    // the game's, not the message's
    for (const Who& w : present()) if (w.id == sender) name = w.name;
    if (name.empty()) return;                            // still joining: it says it again
    if (Board* b = current(); b && b->kind == Kind::Mine)
        for (Sale& s : msg.own) {
            s.id = sender;
            const std::tuple<std::string, int, double> key(sender, s.tick, s.money);
            if (g_named.count(key)) continue;
            if (name_ores(*b, s)) { if (g_named.size() > 5000) g_named.clear(); g_named.insert(key); contest_sales({s}, true); changed(); }
        }
    if (g_site) work_hear_guest(g_site, text, sender, name);
    for (Act& a : msg.acts) {
        a.from = sender;
        a.name = name;
        host_act(a, from);
    }
    if (msg.profiles.size() != 1) return;
    Profile p = msg.profiles.begin()->second;
    p.id = std::to_string(from);                         // whoever it says it is, it is who Steam says sent it
    p.name = name; p.seen = now();
    if (before_jobs(text)) p.account = 0;
    std::erase_if(p.driving, [](char c) { return !((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (unsigned char)c >= 128 || strchr(" -.,/()+&'", c)); });       // machines have names like "MJ WP25 (road)"
    p.driving = clip(p.driving, 48);
    Profile& had = g_store.profiles[p.id];
    const bool news = had.money != p.money || had.hours != p.hours || had.account != p.account || had.name != p.name || had.driving != p.driving;
    had = p;
    if (news) changed();
}
std::string net_text(bool guest, unsigned* version) {
    *version = g_version + desk().version;
    std::set<std::string> here;
    for (const Who& w : present()) here.insert(w.id);
    if (!guest && pay_grown()) save_scores();
    const std::string jobs = work_say(here);              // an older version reads over these lines
    std::vector<const Profile*> ps;
    static Profile me;
    if (auto it = g_store.profiles.find(g_me); it != g_store.profiles.end()) {
        me = it->second;
        if (!yes("share bank balance", false)) me.account = 0;
        if (!yes("share profile", false)) { me.machines.clear(); me.hours = me.moved = me.account = me.best_sale = me.best_game = 0; me.games = me.maps = me.loads = me.level = 0; me.driving.clear(); me.ores.clear(); me.awards.clear(); me.ups_known = false; me.work = {}; me.types.clear(); }
        else if (const Board* b = current()) for (int j = 0; j < kJobs; j++) me.here[j] = b->work.all[j].s;
        ps.push_back(&me);
    }
    if (!guest)
        for (int p = 1; p < 16; p++)
            if (const uint64_t id = net_heard(p) ? net_player(p) : 0)    // not the card of someone who came without the mod
                if (auto it = g_store.profiles.find(std::to_string(id)); it != g_store.profiles.end()) { it->second.ping = net_ping(p); ps.push_back(&it->second); }
    Store more;
    more.version = spill_counts() ? kSpeaks : 1;           // else the host must not wait for word of its spills
    if (guest) { more.own = g_own; if (pay_available()) { more.pay.game = "guest"; more.pay.on = pay_on(); } } else { more.pay = pay_list(g_pay_mine && pay_available()); more.contest = contest(); more.lock = g_lock_mine; more.respawn = g_respawn_mine; more.upgrades = g_ups_mine; }
    return fit_message(guest ? nullptr : current(), ps, &more, kMostMessage - 1024 - jobs.size()) + jobs;
}
static Board light(const Board& b) {                     // to look at: without the list of sales
    Board o;
    o.uid = b.uid; o.map = b.map; o.host = b.host; o.kind = b.kind; o.created = b.created; o.last = b.last;
    o.rows = b.rows; o.loose_money = b.loose_money; o.loose_tonnes = b.loose_tonnes; o.loose_ores = b.loose_ores;
    return o;
}
void fill_view(View& v) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    Board* b = current();
    v = {};
    if (!b) return;
    v.ready = true; v.guest = g_guest; v.me = g_me.empty() ? "n:" + g_name : g_me;
    v.no_host_mod = g_guest && !net_host_has_mod();
    v.lock = g_guest ? g_lock_host && !v.no_host_mod : yes("buy modded vehicles", false);
    v.respawn = !g_guest ? respawn_choice() : v.no_host_mod ? RespawnRule{} : g_respawn_host;
    v.pay = !g_guest ? yes("only who delivers is paid") : !v.no_host_mod && g_pay_host;
    v.now = light(*b);
    v.overall = overall(g_store);
    v.profiles = g_store.profiles;
    v.contest = contest(); v.ores = g_ores;
    for (const Who& w : present()) {
        v.online.insert(w.id);
        if (w.id == v.me || (g_guest && g_cards.count(w.id))) v.modded.insert(w.id);
        Profile& p = v.profiles[w.id];
        p.id = w.id; p.name = w.name;
        if (!p.level && w.id != v.me) p.level = steam_level(w.id);
    }
    if (!g_guest) {
        for (const Who& w : present()) for (int p = 1; p < 16; p++) if (net_heard(p) && !net_counts(p) && std::to_string(net_player(p)) == w.id) v.old.push_back(w.name);
        for (size_t i = 1; i < present().size(); i++) {      // this player is the first
            const Who w = present()[i];
            bool pays = false;
            for (int p = 1; p < 16; p++) pays = pays || (net_pays(p) && std::to_string(net_player(p)) == w.id);
            if (!pays) v.shared.push_back(w.name);
        }
        for (int p = 1; p < 16; p++)
            if (const uint64_t id = net_player(p)) { v.profiles[std::to_string(id)].ping = net_ping(p); if (net_heard(p)) v.modded.insert(std::to_string(id)); }
    }
    else v.profiles[v.me].ping = g_ping;
    for (int j = 0; j < kJobs; j++) v.profiles[v.me].here[j] = b->work.all[j].s;
    work_view(v);
    v.doing = activity_now(); v.ups_highest = upgrades_highest();
    for (const Board& o : g_store.boards) {
        // what a guest saw by itself is in the host's board too, once that came
        if (!stands_twice(g_store, o)) v.crew += o.loose_money;
        if (o.uid != b->uid) for (const Row& r : o.rows) if (r.id == v.me) v.best_before = std::max(v.best_before, r.money);
    }
    for (const Board& o : g_store.boards) if (o.uid != b->uid && (!o.rows.empty() || o.loose_money > 0)) v.past.push_back(light(o));
    std::sort(v.past.begin(), v.past.end(), [](const Board& a, const Board& c) { return a.last > c.last; });
}
}  // namespace mm

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    using namespace mm;
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    if (!(ml = MLBind())) return TRUE;
    if (ml->version < 5 || strcmp(ml->game_id, kBuild)) { ml->Log(MOD, "made for game build %s and loader API 5: off", kBuild); return TRUE; }
    start();
    return TRUE;
}
