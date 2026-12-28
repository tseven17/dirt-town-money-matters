// The host's switch "modded vehicles have to be bought". While it is on, every modded vehicle and trailer is for sale in
// the game's own shop, at a price from its weight and power, and the station's board does not bring one that this
// player has not bought. Each player's own game does this for its own orders. Off: the shop's list is the game's own
// again and orders go straight through. In any doubt an order goes through.
#include "mm.h"
#include "lock.h"
#include "respawn.h"
#include "upgrades.h"
#include "../core/lock_rules.h"
#include <cstring>
#include <fstream>
#include <sstream>

namespace mm {
namespace {
using namespace lock_at;
uintptr_t at_game(uint32_t rva) { return (uintptr_t)ml->game + rva; }

bool g_board;                                            // the board's hook is in: respawn.cpp uses it too
bool g_on, g_ready;                                      // the switch; both hooks are in
const char* g_why = "not started";
using OrderFn = uint64_t (*)(uintptr_t site, uintptr_t request);
using BuyFn = uint64_t (*)(uintptr_t site, uintptr_t row);
OrderFn g_order;
BuyFn g_buy;

void put_back();
void lock_fault(const char* where, unsigned long code) { // only the lock goes off, not the scoreboard
    if (!g_ready) return;
    g_ready = false;
    put_back();                                          // else the shop goes on selling what is free now
    g_why = "it switched itself off after a fault";
    ml->Log(MOD, "lock: fault 0x%08lX in %s: modded vehicles are free until the next start", code, where);
}

// ---- what this player has bought: the game's own list, and a file next to it
std::set<std::string> g_bought;
std::map<std::string, uint64_t> g_unsaved;               // not in our file yet; with the date of the account's file when it was bought
bool g_waiting;                                          // our file has purchases the game has not written down yet
bool g_known;                                            // the file was read for this game, or there is none
uintptr_t g_lock_site;
int g_lock_loaded;
ULONGLONG g_file_at;
std::wstring record_file() {
    wchar_t p[MAX_PATH + 1];
    DWORD n = GetModuleFileNameW(nullptr, p, MAX_PATH);
    while (n && p[n - 1] != L'\\') n--;
    return std::wstring(p, n) + L"mod_configs\\money_matters_unlocks_" + std::to_wstring(strtoull(g_me.c_str(), nullptr, 10) & 0xFFFFFFFF) + L".txt";
}
bool read_all(const std::wstring& path, std::string& out) {
    std::ifstream f(path.c_str(), std::ios::binary);
    if (!f) return false;
    std::stringstream s;
    s << f.rdbuf();
    out = s.str();
    return !f.bad();
}
void record() {                                          // reads it once, writes what was bought since
    if (g_me.empty() || (g_known && g_unsaved.empty() && !g_waiting) || GetTickCount64() < g_file_at) return;
    g_file_at = GetTickCount64() + 5000;
    const std::wstring path = record_file(), tmp = path + L".tmp";
    std::string text;
    if (!read_all(path, text)) {
        if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return;       // there, but held by someone: again later
        const DWORD e = GetLastError();
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return;
    }
    uint64_t when = 0;
    const bool dated = account_date(when);
    if (!dated && text.find(" # unsaved ") != std::string::npos) return;        // later: until then nothing is refused
    std::vector<std::string> gone;
    std::string now = settle_unlocks(text, when, !g_known, gone);
    for (auto& id : gone) ml->Log(MOD, "lock: %s has to be bought again, the game closed before it saved that it was paid", id.c_str());
    if (!g_unsaved.empty()) now = add_unlocks(now, g_unsaved);
    g_bought.merge(read_unlocks(now));
    g_known = true;
    g_waiting = now.find(" # unsaved ") != std::string::npos;
    if (now == text) return;
    text = now;
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD put = 0;
    bool ok = h != INVALID_HANDLE_VALUE && WriteFile(h, text.data(), (DWORD)text.size(), &put, nullptr) && put == text.size() && FlushFileBuffers(h);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    if (ok && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) g_unsaved.clear();
}

// ---- the shop's list with the modded vehicles behind the game's own rows
struct Rows { uintptr_t p; uint64_t n, room; };          // the game's vector on this build
struct Ware { std::string name, tagline; double price; };
std::map<std::string, Ware> g_wares;                     // by row: what is for sale because of us
Rows g_theirs, g_ours;                                   // the list as it was, and with ours; ours.p 0: not made yet
uint64_t g_age;                                          // of the mods g_ours was made from
struct Todo { std::string id, name; std::wstring folder; };
std::vector<Todo> g_todo;                                // still to be priced, a few a tick
bool g_making;
int g_made;

Rows& shop() { return *((Rows* (*)())at_game(kShop))(); }
uint64_t mods_age() { return at<uint64_t>(at_game(kModsAge)); }

std::wstring wide(const std::string& s) {
    std::wstring w(s.size(), 0);
    w.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), (int)w.size()));
    return w;
}
std::wstring g_folder;                                   // the mod whose items were read last
std::vector<ItemFile> g_items;
// every vehicle and trailer that came with a mod and is not in the shop already
void look_for_wares() {
    g_folder.clear(); g_items.clear();                   // the mods may have been changed
    g_todo.clear();
    g_wares.clear();
    struct { uintptr_t p; uint64_t n; } cat = {};
    ((void* (*)(void*))at_game(kCatalog))(&cat);
    const uintptr_t mods = at<uintptr_t>(at_game(kMods));
    if (!mods || !cat.p || cat.n < kStock || cat.n > 20000) return;
    std::set<std::string> taken;
    const Rows& s = shop();
    for (uint64_t i = 0; i < s.n; i++) taken.insert(str(s.p + i * kShopRow));
    std::map<std::string, std::string> shown;
    for (uint64_t i = 0; i < cat.n; i++) {
        const uintptr_t r = cat.p + i * kCatalogRow;
        const char *id = at<const char*>(r), *name = at<const char*>(r, kShown);
        const uint8_t kind = at<uint8_t>(r, kKind);
        if (!id) continue;
        if (i < kStock || (kind != 0 && kind != 2)) taken.insert(id);
        else shown[id] = name && *name ? name : id;
    }
    std::map<std::string, std::wstring> folders;
    const List list = at<List>(mods), items = at<List>(mods, kItems);
    for (uint64_t i = 0; i < list.n; i++) folders[str(list.p + i * kMod)] = wide(str(list.p + i * kMod + kModPath));
    for (uint64_t i = 0; i < items.n; i++) {
        const std::string id = str(items.p + i * kItem), mod = str(items.p + i * kItem + kItemMod);
        if (id.empty() || taken.count(id) || !shown.count(id) || !folders.count(mod) || folders[mod].empty()) continue;
        taken.insert(id);
        g_todo.push_back({id, shown[id], folders[mod]});
    }
}
void price(const Todo& t) {                              // no readable weight: it stays free
    std::string text;
    if (g_folder != t.folder) { g_folder = t.folder; g_items.clear(); if (read_all(g_folder + L"\\mod.toml", text)) g_items = items_of(text); }
    Stats s;
    for (auto& i : g_items)
        if (i.id == t.id && read_all(g_folder + L"\\" + wide(i.file), text) && item_stats(text, s)) { g_wares[t.id] = {t.name, lock_tagline(s), lock_price(s)}; return; }
}
void* game_new(size_t n) { return ((void* (*)(size_t))at_game(kNew))(n); }       // the game frees the list when it closes
void put_text(uintptr_t to, const std::string& s) {      // a std::string as the game has them
    char* p = (char*)to + 16;
    if (s.size() > 15) { p = (char*)game_new(s.size() + 1); at<uint64_t>(to, 16) = s.size(); }
    memcpy(p, s.c_str(), s.size() + 1);
    at<char*>(to) = p;
    at<uint64_t>(to, 8) = s.size();
}
void make_list() {
    const Rows old = shop();
    const uint64_t n = old.n + g_wares.size();
    const uintptr_t p = (uintptr_t)game_new(n * kShopRow);
    memset((void*)p, 0, n * kShopRow);
    memcpy((void*)p, (void*)old.p, old.n * kShopRow);
    for (uint64_t i = 0; i < old.n; i++)
        for (uint32_t o : {0u, kTagline}) {              // a short text lies inside its row, so it moved with it
            const uintptr_t to = p + i * kShopRow + o;
            if (at<uintptr_t>(to) == old.p + i * kShopRow + o + 16) at<uintptr_t>(to) = to + 16;
        }
    uintptr_t row = p + old.n * kShopRow;
    for (auto& [id, w] : g_wares) {
        put_text(row, id);
        put_text(row + kTagline, w.tagline);
        at<float>(row, kPrice) = (float)w.price;
        row += kShopRow;
    }
    g_theirs = old;
    g_ours = {p, n, n};
    ml->Log(MOD, "lock: %zu modded vehicles are for sale", g_wares.size());
}
void show(const Rows& from, const Rows& to) {            // with the prices as they are now, should another mod change its own
    for (uint64_t i = 0; i < g_theirs.n; i++) at<float>(to.p + i * kShopRow, kPrice) = at<float>(from.p + i * kShopRow, kPrice);
    shop() = to;
}
void put_back() {
    __try { if (g_ours.p && shop().p == g_ours.p) show(g_ours, g_theirs); }
    __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void list() {
    if (!g_on && !g_ours.p) { g_making = false; return; }                // never switched on: the game's list was not even looked at
    const bool in = g_ours.p && shop().p == g_ours.p;
    if (!g_on) { if (in) show(g_ours, g_theirs); g_making = false; return; }
    if (in && g_age == mods_age()) return;
    if (in) show(g_ours, g_theirs);                      // the mods were loaded again
    if (g_ours.p && (g_age != mods_age() || shop().p != g_theirs.p || shop().n != g_theirs.n)) g_ours = {};     // the old one is left alone: it is small
    if (g_ours.p) { show(g_theirs, g_ours); return; }
    if (!g_making) {
        if (g_made >= 20) {                              // something keeps changing the shop: leave it
            g_ready = false; g_why = "the shop's list kept changing";
            ml->Log(MOD, "lock: %s: modded vehicles are free until the next start", g_why);
            return;
        }
        g_made++;
        g_age = mods_age();
        look_for_wares();
        g_making = true;
    }
    if (g_age != mods_age()) { g_making = false; return; }
    for (int i = 0; i < 4 && !g_todo.empty(); i++) { price(g_todo.back()); g_todo.pop_back(); }
    if (!g_todo.empty()) return;
    g_making = false;
    make_list();
    show(g_theirs, g_ours);
}

// ---- the hooks
bool refused(uintptr_t site, uintptr_t request) {
    Order o;
    o.on = g_on;
    o.bring = at<uint8_t>(request, kBring) != 0;
    const std::string id = str(request);
    const auto w = g_wares.find(id);
    o.priced = w != g_wares.end() && g_ours.p && shop().p == g_ours.p;
    if (!o.on || !o.bring || !o.priced) return false;
    o.here = at<int>(request, kMachine) >= 0 ||
             (!at<uint8_t>(request, kFresh) && ((int (*)(uintptr_t, int, uintptr_t))at_game(kMine))(site, at<int>(site, kPlayer), request) >= 0);
    o.known = g_known;
    const uintptr_t set = site + kOwned;
    o.owned = g_bought.count(id) || ((uintptr_t (*)(uintptr_t, const char*, uint64_t))at_game(kFind))(set, id.data(), id.size()) != set + 8;
    if (may_order(o)) return false;
    ml->Log(MOD, "lock: %s not ordered, it is not bought yet (%.0f)", id.c_str(), w->second.price);
    ml->Toast(refusal(w->second.name, w->second.price).c_str());
    return true;
}
bool refused_safe(uintptr_t site, uintptr_t request) {
    __try { return refused(site, request); }
    __except (EXCEPTION_EXECUTE_HANDLER) { lock_fault("an order", GetExceptionCode()); return false; }
}
uint64_t on_order(uintptr_t site, uintptr_t request) {
    if (!g_off && respawn_refuses(site, request)) return 0;
    if (g_on && g_ready && !g_off && refused_safe(site, request)) return 0;
    if (!g_off) respawn_ordered(site, request);
    return g_order(site, request);
}
void bought(uintptr_t row) {
    const std::string id = str(row);
    if (!g_wares.count(id)) return;
    g_bought.insert(id);
    uint64_t when = 0;
    account_date(when);
    g_unsaved[id] = when;
    g_file_at = 0;
    ml->Log(MOD, "lock: %s bought", id.c_str());
}
void bought_safe(uintptr_t row) {
    __try { bought(row); }
    __except (EXCEPTION_EXECUTE_HANDLER) { lock_fault("a purchase", GetExceptionCode()); }
}
uint64_t on_buy(uintptr_t site, uintptr_t row) {
    const uint64_t done = g_buy(site, row);              // the game takes the money and lists the vehicle as owned
    if ((uint8_t)done && g_ready) bought_safe(row);
    return done;
}
void tick() { record(); list(); }
}  // namespace

void lock_start() {
    g_board = ml->HookCall(MOD, kOrderCall, kOrder, (void*)&on_order, (void**)&g_order) != 0;
    if (!ml->HookCall(MOD, kBuyCall, kBuy, (void*)&on_buy, (void**)&g_buy)) g_why = "the shop's button could not be hooked";
    else if (!g_board) g_why = "the station board's button could not be hooked";
    else g_ready = true;
    if (!g_ready) ml->Log(MOD, "lock: %s: modded vehicles stay free", g_why);
}
void lock_tick(uintptr_t site) {
    if (!site || !g_ready) return;
    if (const int loaded = at<int>(site, off::kLoadedTick); site != g_lock_site || (!is_guest() && loaded != g_lock_loaded)) {
        g_lock_site = site; g_lock_loaded = loaded;      // a game begins with the account as it is in the file
        g_known = false; g_file_at = 0; g_bought.clear();
    }
    __try { tick(); }
    __except (EXCEPTION_EXECUTE_HANDLER) { lock_fault("the shop's list", GetExceptionCode()); }
}
void lock_stop() { put_back(); }
bool lock_board_hooked() { return g_board; }
void lock_set(bool on) {
    if (on == g_on) return;
    g_on = on;
    ml->Log(MOD, "lock: modded vehicles %s", on ? "have to be bought" : "are free");
}
bool lock_available(const char** why) {
    if (why) *why = g_ready ? "" : g_why;
    return g_ready;
}
}  // namespace mm
