// The host's switch "modded vehicles have to be bought", which holds for modded trailers and attachments too. While it is on,
// the station's tabs list only the modded ones this player has bought, the game's own SHOP sells the others at the host's
// prices, and an order brings nothing else. The game's own button, checks and money do the buying. Each player's own game does
// this for its own player. The game's list of what is for sale is never changed: the board is handed a longer copy. In any
// doubt everything is as the game has it. What was bought stands in a file of our own as well.
#include "mm.h"
#include "lock.h"
#include "respawn.h"
#include "watch.h"
#include "read_file.h"
#include <cstring>
#include <utility>

namespace mm {
namespace {
using namespace lock_at;
template <class F> F fn(uint32_t rva) { return (F)((uintptr_t)ml->game + rva); }

bool g_on, g_board, g_ready, g_broken;                   // the switch; the order button is hooked, respawn.cpp uses that too; everything is; after a fault
Prices g_prices;
struct ShopRow { Text id; char a[16]; Text tagline; char b[16]; float price; uint32_t c; };              // a text's letters may lie elsewhere: nobody writes to a row
static_assert(sizeof(ShopRow) == 0x48);
struct Rows { ShopRow* p; uint64_t n, room; };           // the game's vector on this build
using RowFn = uint64_t (*)(uintptr_t site, uintptr_t row);
using ShopFn = Rows* (*)();
using SayFn = const char* (*)(const char* english);
RowFn g_order, g_buy, g_listed[2];
ShopFn g_shop[2];
SayFn g_none[2];

void lock_fault(const char* where, unsigned long code) { // only the lock goes off, not the scoreboard
    if (g_broken) return;
    g_broken = true;
    ml->Log(MOD, "lock: fault 0x%08lX in %s: modded vehicles are free until the next start", code, where);
}

// ---- the record of what this player bought
Unlocks g_mine;
uintptr_t g_lock_site;
int g_lock_loaded;
ULONGLONG g_file_at;
bool write_record() {                                    // reads it, writes what was bought since
    const std::wstring path = own_file(L"money_matters_unlocks_", g_me);
    std::string text;
    if (!read_file(path, text) && !is_missing(path)) return false;    // there, but held by someone: again later
    std::vector<std::string> gone;
    const std::string now = g_mine.next(text, account_watched(), gone);
    if (now != text && !write_file(path, now)) return false;
    g_mine.written(now);
    for (auto& id : gone) ml->Log(MOD, "lock: %s does not count, the game closed before it saved the account", id.c_str());
    return true;
}
void record() {
    if (g_me.empty() || g_mine.idle() || GetTickCount64() < g_file_at) return;
    g_file_at = GetTickCount64() + 5000;
    write_record();
}
bool real(uintptr_t site) { return at<uint8_t>(box(site, off::kStartBox), off::kReal) && !at<uint8_t>(site, off::kEditor); }
bool in_set(uintptr_t site, const std::string& id) {
    const uintptr_t set = box(site, off::kAccountBox) + kOwned;
    return fn<uintptr_t (*)(uintptr_t, const char*, uint64_t)>(kFind)(set, id.data(), id.size()) != set + 8;
}

// ---- what has to be bought: every modded item of a kind that has a price
bool working() { return g_on && g_ready && !g_broken && !g_off; }
bool holds(uintptr_t site) { return working() && site && g_mine.known && real(site); }                   // not in the editor's test drive
bool ware(const std::string& id) { return modded_item(id) && g_prices.of(machine_kind(id)) > 0; }
bool to_buy(uintptr_t site, const std::string& id) { return ware(id) && !g_mine.bought.count(id) && !in_set(site, id); }

// ---- the station's tabs: a modded item that is not bought is like one of the game's that is not found yet. One that this player has on the map stays
bool unbought(uintptr_t site, uintptr_t row) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    return holds(site) && to_buy(site, str(row));
}
bool unbought_safe(uintptr_t site, uintptr_t row) {
    __try { return unbought(site, row); } __except (EXCEPTION_EXECUTE_HANDLER) { lock_fault("a row", GetExceptionCode()); return false; }
}
template <int I> uint64_t on_listed(uintptr_t site, uintptr_t row) {
    if (!t7keys::On()) return g_listed[I](site, row);
    const uint64_t yes = g_listed[I](site, row);
#ifdef T7_STAGING5
    const Text turned{at<const char*>(row, 8), at<uint64_t>(row)};       // {length, chars} here
    row = (uintptr_t)&turned;
#endif
    return (uint8_t)yes && working() && unbought_safe(site, row) ? 0 : yes;
}
// a tab with nothing in it: say where the modded ones are, unless another mod has its own line there
const char* none_line(int tool, const char* english, const char* line) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    const char* plain = fn<SayFn>(kTranslate)(english);
    if (!line || !plain || strcmp(line, plain) || !holds(g_lock_site)) return line;
    for (const Item& i : known_items()) if ((i.kind == 1) == (tool == 1) && to_buy(g_lock_site, i.id)) return Tr("Nothing bought or found yet. Modded ones are for sale in the SHOP tab.");
    return line;
}
const char* none_safe(int tool, const char* english, const char* line) {
    __try { return none_line(tool, english, line); } __except (EXCEPTION_EXECUTE_HANDLER) { lock_fault("an empty tab", GetExceptionCode()); return line; }
}
template <int I> const char* on_none(const char* english) {
    if (!t7keys::On()) return g_none[I](english);
    const char* line = g_none[I](english);
    return working() ? none_safe(I, english, line) : line;
}

// ---- the shop: the game's rows and ours behind them, made anew for every frame that shows it
std::vector<ShopRow> g_rows;
std::vector<std::string> g_ids;
Rows g_shelf, g_shelf_of;                                // what the board was handed last, and the game's list it was made from
Rows* shelf(Rows* theirs) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    g_shelf = {};
    if (!holds(g_lock_site) || !theirs || !theirs->p || theirs->n > 5000) return theirs;
    g_rows.assign(theirs->p, theirs->p + theirs->n);     // their letters stay where they are
    std::set<std::string> sold;                          // the game or another mod sells it already: not twice
    for (const ShopRow& r : g_rows) sold.insert(str((uintptr_t)&r.id));
    g_ids.clear();
    std::vector<int> kinds;
    for (const Item& i : known_items()) if (i.modded && !sold.count(i.id) && to_buy(g_lock_site, i.id)) { g_ids.push_back(i.id); kinds.push_back(i.kind); }
    static const char* const says[] = {TrMark("Modded vehicle"), TrMark("Modded attachment"), TrMark("Modded trailer")};
    for (size_t i = 0; i < g_ids.size(); i++) {
        ShopRow r = {};
        r.id = {g_ids[i].c_str(), g_ids[i].size()};
        const char* const line = TrOf(says[kinds[i]]);
        r.tagline = {line, strlen(line)};
        r.price = (float)g_prices.of(kinds[i]);
        g_rows.push_back(r);
    }
    g_shelf = {g_rows.data(), g_rows.size(), g_rows.size()};
    g_shelf_of = *theirs;
    return &g_shelf;
}
Rows* shelf_safe(Rows* theirs) {
    __try { return shelf(theirs); } __except (EXCEPTION_EXECUTE_HANDLER) { lock_fault("the shop's list", GetExceptionCode()); return theirs; }
}
Rows* on_shop() {
    if (!t7keys::On()) return g_shop[0]();
    Rows* theirs = g_shop[0]();
    return working() ? shelf_safe(theirs) : theirs;
}
bool g_buying;                                           // the game looks a row up for more than the shop: only a purchase finds ours, all else is as it was
Rows* on_find() {
    if (!t7keys::On()) return g_shop[1]();
    Rows* theirs = g_shop[1]();
    return g_buying && g_shelf.p && theirs && theirs->p == g_shelf_of.p && theirs->n == g_shelf_of.n ? &g_shelf : theirs;
}
void bought(uintptr_t row) {                             // the next tick writes it down
    std::lock_guard<std::recursive_mutex> l(g_lock);
    const std::string id = str(row);
    g_mine.bought.insert(id); g_mine.unsaved.insert(id);
    g_file_at = 0;
    ml->Log(MOD, "lock: %s bought", id.c_str());
}
void bought_safe(uintptr_t row) {
    __try { bought(row); } __except (EXCEPTION_EXECUTE_HANDLER) { lock_fault("a purchase", GetExceptionCode()); }
}
uint64_t on_buy(uintptr_t site, uintptr_t row) {
    if (!t7keys::On()) return g_buy(site, row);
    g_buying = working() && unbought_safe(site, row);
    const uint64_t done = g_buy(site, row);              // the game takes the money, puts it among what is owned and says so
    if (std::exchange(g_buying, false) && (uint8_t)done) bought_safe(row);
    return done;
}

// ---- an order: the machine, and the attachment it is to come with
std::string default_tool(const std::string& id) {        // what a machine always comes with is part of it
    struct { uint64_t n; const char* p; } row{id.size(), id.data()};
    struct { char* p; uint64_t n; char in[16]; } said = {};
    fn<void* (*)(void*, void*, void*)>(kDefaultTool)(&said, &row, fn<void* (*)()>(kRegistry)());
    const std::string tool = str((uintptr_t)&said);
    if (said.p && said.p != said.in) fn<void (*)(void*)>(rva::kFree)(said.p);
    return tool;
}
int mine(uintptr_t site, uintptr_t row) { return fn<int (*)(uintptr_t, int, uintptr_t)>(kMine)(site, at<int>(site, kPlayer), row); }
std::string worn_by(uintptr_t site, int machine) {
    const int tool = fn<int (*)(uintptr_t, int)>(kWorn)(site, machine);
    return tool < 0 ? "" : row_text(fn<uintptr_t (*)(uintptr_t, uint64_t)>(kRowOf)(site, (uint64_t)tool));
}
double price_now(const std::string& id) {                // as the shop has it
    const Rows* r = fn<ShopFn>(kShop)();
    for (uint64_t i = 0; r && r->p && i < r->n && i < 5000; i++) if (str((uintptr_t)&r->p[i].id) == id) return r->p[i].price;
    return g_prices.of(machine_kind(id));
}
bool refused(uintptr_t site, uintptr_t request) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    const std::string id = str(request), tool = str(request + kWearing);
    const bool fresh = at<uint8_t>(request, kFresh) != 0;
    int machine = at<int>(request, kMachine);            // one of the player's own on the map, -1: a new one comes
    if (machine < 0 && !fresh) machine = mine(site, request);
    Order o;
    o.on = holds(site);
    o.bring = at<uint8_t>(request, kBring) != 0;
    o.known = g_mine.known;
    auto stays_away = [&](const std::string& item, auto here) {
        o.modded = !item.empty() && ware(item);
        if (!o.on || !o.bring || !o.modded) return false;
        o.owned = !to_buy(site, item);
        o.here = !o.owned && here();
        return !may_order(o);
    };
    const bool tool_away = stays_away(tool, [&] { return tool == default_tool(id) || (!fresh && mine(site, request + kWearing) >= 0) || (machine >= 0 && worn_by(site, machine) == tool); });
    const bool away = stays_away(id, [&] { return machine >= 0; });
    if (!away && !tool_away) return false;
    const std::string& item = away ? id : tool;
    ml->Log(MOD, "lock: %s not ordered, %s is not bought yet", id.c_str(), item.c_str());
    t7lang::Toast(ml, refusal(shown_name(item), price_now(item)).c_str());
    return true;
}
bool refused_safe(uintptr_t site, uintptr_t request) {
    __try { return refused(site, request); }
    __except (EXCEPTION_EXECUTE_HANDLER) { lock_fault("an order", GetExceptionCode()); return false; }
}
uint64_t on_order(uintptr_t site, uintptr_t request) {
    if (!t7keys::On()) return g_order(site, request);
    if (!g_off && respawn_refuses(site, request)) return 0;
    if (working() && refused_safe(site, request)) return 0;
    return g_order(site, request);
}
void begin(uintptr_t site) {                             // a game begins with the account as it is in the file
    const int loaded = at<int>(box(site, off::kStartBox), off::kLoadedTick);
    if (site == g_lock_site && (is_guest() || loaded == g_lock_loaded)) return;
    g_lock_site = site; g_lock_loaded = loaded;
    g_mine.begin(account_watched()); g_file_at = 0;
}
void tick(uintptr_t site) { begin(site); record(); }
int count(uintptr_t site) {                              // a std::set: how many are in it stands behind its head
    const uint64_t n = at<uint64_t>(box(site, off::kAccountBox), kOwned + 0x28);
    if (n >= 5000) return 0;
    int more = 0;                                        // bought, but not on the game's list
    for (const std::string& id : g_mine.bought) more += !in_set(site, id);
    return (int)n + more;
}
}  // namespace

void lock_start() {
    auto in = [](uint32_t call, uint32_t to, void* mine, auto& theirs) { return ml->HookCall(MOD, call, to, mine, (void**)&theirs) != 0; };
    g_board = ml->HookCall(MOD, kOrderCall, kOrder, (void*)&on_order, (void**)&g_order) != 0;
    g_ready = g_board && in(kBuyCall, kBuy, (void*)&on_buy, g_buy) && in(kShopCalls[0], kShop, (void*)&on_shop, g_shop[0]) && in(kShopCalls[1], kShop, (void*)&on_find, g_shop[1]) &&
              in(kListedCalls[0], kListed, (void*)&on_listed<0>, g_listed[0]) &&
#ifndef T7_STAGING5
              in(kListedCalls[1], kListed, (void*)&on_listed<1>, g_listed[1]) &&
#endif
              in(kNoneCalls[0], kTranslate, (void*)&on_none<0>, g_none[0]) && in(kNoneCalls[1], kTranslate, (void*)&on_none<1>, g_none[1]);
    if (!g_ready) ml->Log(MOD, "lock: the station could not be hooked: modded vehicles stay free");
}
void lock_tick(uintptr_t site) {
    if (!site) { g_lock_site = 0; return; }              // the menu: that game's memory is not looked at any more
    if (g_broken) return;
    __try { tick(site); }
    __except (EXCEPTION_EXECUTE_HANDLER) { lock_fault("the tick", GetExceptionCode()); }
}
int owned_count(uintptr_t site) {
    __try { return count(site); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
void lock_saved() {
    if (!g_mine.account()) return;
    g_file_at = 0;
    record();
}
void lock_rest() {                                       // what was bought before the mod was switched off and is not in the file yet
    if (g_broken || !g_mine.known || (g_mine.unsaved.empty() && !g_mine.saved)) return;
    __try { g_file_at = 0; record(); } __except (EXCEPTION_EXECUTE_HANDLER) { lock_fault("the record", GetExceptionCode()); }
}
bool lock_board_hooked() { return g_board; }
void lock_set(bool on, const Prices& p) {
    if (on == g_on && p == g_prices) return;
    g_on = on; g_prices = p;
    if (on) ml->Log(MOD, "lock: modded items have to be bought: vehicles %d, trailers %d, attachments %d", p.vehicle, p.trailer, p.attachment); else ml->Log(MOD, "lock: modded vehicles are free");
}
bool lock_available(const char** why) {
    if (why) *why = !g_ready ? TrMark("the station could not be hooked") : g_broken ? TrMark("the rule switched itself off after a fault") : "";
    return g_ready && !g_broken;
}
}  // namespace mm
