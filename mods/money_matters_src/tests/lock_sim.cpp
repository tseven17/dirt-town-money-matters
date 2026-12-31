// lock.cpp against a made-up game: the tabs, the shop, a purchase, its record, a crash, orders, and what comes back for old upgrades
#include "mm.h"
#include "lock.h"
#include "respawn.h"
#include "watch.h"
#include "boxes.h"
#include "read_file.h"
#include "../core/lock_rules.h"
#include <cstdarg>
#include <map>
#include <utility>
namespace mm {
const MLApi* ml; bool g_off; std::recursive_mutex g_lock; std::string g_me; static bool guest_;
std::string str(uintptr_t t) { const Text& s = at<Text>(t); return s.p && s.n < 512 ? std::string(s.p, (size_t)s.n) : std::string(); }
bool account_watched() { return true; }
bool is_guest() { return guest_; }
bool respawn_refuses(uintptr_t, uintptr_t) { return false; }
std::string shown_name(const std::string& id) { return "The " + id; }
static std::vector<Item> items_{{"dozer", 0, false}, {"bucket", 1, false}, {"mod_a", 0, true}, {"mod_b", 0, true}, {"mod_shop", 0, true}, {"mod_bucket_with_a_long_name", 1, true}, {"mod_trailer", 2, true}};
const std::vector<Item>& known_items() { return items_; }
int machine_kind(const std::string& id) { for (auto& i : items_) if (i.id == id) return i.kind; return id == "mod_pipe" ? 3 : -1; }
bool modded_item(const std::string& id) { for (auto& i : items_) if (i.id == id) return i.modded; return false; }
}
using namespace mm;
static int fails; static std::string toast; static int went;
#define CHECK(x) do { if (!(x)) { fails++; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)
static uint8_t site_[0x30000]; static uintptr_t site = (uintptr_t)site_; static const bool boxes_ = make_boxes(site);
static std::set<std::string> game_has{"dozer"}; static int on_map = -1; static std::string map_row = "mod_a";
static std::map<uint32_t, void*> mine_;                    // our hooks by the place of the call
static uint64_t order_(uintptr_t, uintptr_t) { went++; return 1; }
struct Rows { uint8_t* p; uint64_t n, room; };
static uint8_t stock_[2][0x48]; static Rows rows_{stock_[0], 2, 2};
static Rows* shop() { return &rows_; }
static uintptr_t find(uintptr_t set, const char* p, uint64_t n) { return game_has.count(std::string(p, n)) ? 1 : set + 8; }
static Text for_board(const char* id) { const uint64_t n = strlen(id); return On(0, 1) ? Text{(const char*)n, (uint64_t)id} : Text{id, n}; }      // how the board hands a row to kListed: turned around on staging5
static uint64_t listed_(uintptr_t, uintptr_t row) { const Text r = at<Text>(row); const std::string id = On(0, 1) ? std::string((const char*)r.n, (uint64_t)r.p) : str(row); return game_has.count(id) || modded_item(id) ? 0xAB01 : 0xAB00; }      // only al counts
static std::map<std::string, float> on_shelf() { std::map<std::string, float> v; Rows* r = ((Rows* (*)())mine_[lock_at::kShopCalls[0]])(); for (uint64_t i = 0; i < r->n; i++) { CHECK(at<Text>((uintptr_t)r->p + i * 0x48, 0x20).p); v[str((uintptr_t)r->p + i * 0x48)] = at<float>((uintptr_t)r->p + i * 0x48, 0x40); } CHECK(v.size() == r->n); return v; }
static uint64_t buy_(uintptr_t s, uintptr_t row) {           // as 0xD556A0: the row by the finder, owned, money, a delivery to be paid
    Rows* r = ((Rows* (*)())mine_[lock_at::kShopCalls[1]])();
    for (uint64_t i = 0; i < r->n; i++) if (str((uintptr_t)r->p + i * 0x48) == str(row)) {
        const float price = at<float>((uintptr_t)r->p + i * 0x48, 0x40);
        if (game_has.count(str(row)) || at<double>(box(s, off::kAccountBox), off::kAccount) < price || at<float>(box(s, off::kShopBox), off::kAwaited) > 0) return 0xCD00;
        at<double>(box(s, off::kAccountBox), off::kAccount) -= price; game_has.insert(str(row)); return 1;
    }
    return 0;
}
static const char* say_(const char* e) { return e; }
static const char* other_line; static const char* say_other(const char* e) { return other_line ? other_line : e; }                 // another mod's hook under ours
static int mine(uintptr_t, int, uintptr_t row) { return str(row) == map_row ? on_map : -1; }
static std::string tool_of, worn_; static int worn(uintptr_t, int m) { return worn_.empty() || m != 3 ? -1 : 9; } static void* row_of(uintptr_t, uint64_t i) { static Text t; t = {worn_.c_str(), worn_.size()}; CHECK(i == 9); return On(0, 1) ? (void*)worn_.c_str() : &t; }
static int freed_; static void free_(void* p) { freed_++; free(p); } static void* registry() { return &freed_; }
static void* comes_with(uint8_t* out, void* row, void* reg) { CHECK(reg == &freed_); struct R { uint64_t n; const char* p; }; const std::string id(((R*)row)->p, ((R*)row)->n); const std::string t = id == "mod_b" ? tool_of : ""; char* p = t.size() > 15 ? (char*)malloc(t.size() + 1) : (char*)out + 16; memcpy(p, t.c_str(), t.size() + 1); *(char**)out = p; *(uint64_t*)(out + 8) = t.size(); return out; }
static int refuse_hook_; static int hook(const char*, uint32_t at_, uint32_t to, void* f, void** o) { using namespace lock_at; if (at_ == (uint32_t)refuse_hook_) return 0; mine_[at_] = f; *o = to == kOrder ? (void*)&order_ : to == kBuy ? (void*)&buy_ : to == kShop ? (void*)&shop : to == kListed ? (void*)&listed_ : (void*)&say_other; return 1; }
static void lg(const char*, const char* f, ...) { va_list a; va_start(a, f); printf("   "); vprintf(f, a); puts(""); va_end(a); }
struct Req { Text row; uint8_t pad[0x10]; Text tool; uint8_t pad2[0x10]; uint8_t bring, a, b, c; int d, machine; uint8_t fresh; }; static_assert(offsetof(Req, tool) == lock_at::kWearing && offsetof(Req, machine) == lock_at::kMachine && offsetof(Req, fresh) == lock_at::kFresh);
static bool order(const char* id, bool bring = true, int m = -1, const char* tool = "", bool fresh = false) { Req r = {}; r.row = {id, strlen(id)}; r.tool = {tool, strlen(tool)}; r.bring = bring; r.machine = m; r.fresh = fresh; const int was = went; ((uint64_t (*)(uintptr_t, uintptr_t))mine_[lock_at::kOrderCall])(site, (uintptr_t)&r); return went > was; }
static bool listed(const char* id, int way = 0) { const Text t = for_board(id); return (uint8_t)((uint64_t (*)(uintptr_t, uintptr_t))mine_[lock_at::kListedCalls[way % std::size(lock_at::kListedCalls)]])(site, (uintptr_t)&t) != 0; }
static bool buy(const char* id) { on_shelf(); const Text t{id, strlen(id)}; return (uint8_t)((uint64_t (*)(uintptr_t, uintptr_t))mine_[lock_at::kBuyCall])(site, (uintptr_t)&t) != 0; }
static std::string none(int tool) { return ((const char* (*)(const char*))mine_[lock_at::kNoneCalls[tool]])("Nothing found yet."); }
static size_t found() { return (size_t)((Rows* (*)())mine_[lock_at::kShopCalls[1]])()->n; }
static std::string in_file() { std::string t; read_file(own_file(L"money_matters_unlocks_", "7"), t); return t; }
static double& money = at<double>(box(site, off::kAccountBox), off::kAccount);
static void again() { static int n = 5; at<int>(box(site, off::kStartBox), off::kLoadedTick) = ++n; lock_tick(site); }        // a save is loaded
int main() {
    uint8_t* img = (uint8_t*)VirtualAlloc(nullptr, 0x2000000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    auto stub = [&](uint32_t rva, void* f) { uint8_t* p = img + rva; p[0] = 0x48; p[1] = 0xB8; memcpy(p + 2, &f, 8); p[10] = 0xFF; p[11] = 0xE0; };
    { using namespace lock_at; stub(kShop, (void*)&shop); stub(kFind, (void*)&find); stub(kMine, (void*)&mine); stub(kTranslate, (void*)&say_); stub(kDefaultTool, (void*)&comes_with); stub(kRegistry, (void*)&registry); stub(kWorn, (void*)&worn); stub(kRowOf, (void*)&row_of); stub(rva::kFree, (void*)&free_); }
    at<Text>((uintptr_t)stock_[0]) = {"mod_shop", 8}; at<float>((uintptr_t)stock_[0], 0x40) = 1234; at<Text>((uintptr_t)stock_[1]) = {"dozer", 5}; at<float>((uintptr_t)stock_[1], 0x40) = 5000; for (auto& r : stock_) at<Text>((uintptr_t)r, 0x20) = {"a line", 6};
    static MLApi api = {}; api.version = 5; api.game = img; api.Log = lg; api.HookCall = hook; api.Toast = [](const char* t) { toast = t; CHECK(strlen(t) < 127); printf("   toast: %s\n", t); };
    api.KeyName = [](const char*, const char*, char* o, int n) { strcpy_s(o, n, "F7"); return 1; }; ml = &api;
    CreateDirectoryW(mod_configs().c_str(), nullptr);    // beside this exe
    lock_start(); CHECK(lock_available()); g_me = ""; money = 100000; at<uint8_t>(box(site, off::kStartBox), off::kReal) = 1;

    // off: everything is the game's. On: only what is known not to be bought stays away, and before the first tick, without a Steam id and in a test drive nothing is known
    const Prices p; const std::string bucket = "mod_bucket_with_a_long_name", shop_line = "Nothing bought or found yet. Modded ones are for sale in the SHOP tab.";
    auto as_ever = [&] { return order("mod_a") && listed("mod_a") && listed(bucket.c_str(), 1) && !listed("bucket") && on_shelf().size() == 2 && none(1) == "Nothing found yet." && !buy("mod_a"); };
    CHECK(as_ever()); lock_set(true, p); CHECK(as_ever());
    lock_tick(site); CHECK(as_ever());
    g_me = "7"; at<uint8_t>(box(site, off::kStartBox), off::kReal) = 0; again(); CHECK(as_ever() && money == 100000);
    at<uint8_t>(site, off::kResim) = 1; at<uint8_t>(box(site, off::kStartBox), off::kReal) = 1; lock_tick(site); CHECK(money == 100000);

    at<uint8_t>(site, off::kResim) = 0; again(); Sleep(5100); lock_tick(site); money = 198000; CHECK(owned_count(site) == 0);

    // the tabs, the shop and its prices; what another mod sells is there once, at its price
    CHECK(!listed("mod_a") && !listed("mod_a", 1) && !listed(bucket.c_str()) && !listed("mod_trailer") && !listed("mod_shop") && listed("dozer") && !listed("bucket"));
    CHECK(on_shelf() == (std::map<std::string, float>{{"mod_shop", 1234.f}, {"dozer", 5000.f}, {"mod_a", 75000.f}, {"mod_b", 75000.f}, {bucket, 10000.f}, {"mod_trailer", 30000.f}}));
    CHECK(rows_.n == 2 && found() == 2 && none(0) == shop_line && none(1) == shop_line);                   // the game's list is as it was, and whoever else asks for a row sees that
    other_line = "No vehicle matches your search."; CHECK(none(0) == other_line); other_line = nullptr;
    lock_set(true, {75000, 30000, 0}); CHECK(listed(bucket.c_str()) && !on_shelf().count(bucket) && none(1) == "Nothing found yet." && order(bucket.c_str())); lock_set(true, p);          // a kind at 0 need not be bought
    g_off = true; CHECK(as_ever()); g_off = false;
    for (int i = 0; i < 100; i++) { t7keys::g_on = false; CHECK(as_ever()); t7keys::g_on = true; CHECK(!listed("mod_a") && !order("mod_a") && on_shelf().size() == 6); }       // the mod's switch

    // an order that is refused, and those that are not
    CHECK(!order("mod_a") && toast == "Buy The mod_a first: $75,000, in the station's SHOP tab" && !order("mod_shop") && toast.find("$1,234") != std::string::npos && !order(bucket.c_str()) && toast.find("$10,000") != std::string::npos && !order("mod_trailer"));
    CHECK(order("dozer") && order("mod_a", false) && order("mod_a", true, 3) && order("mod_pipe")); on_map = 2; CHECK(order("mod_a") && !order("mod_a", true, -1, "", true)); on_map = -1; game_has.insert("mod_b"); CHECK(order("mod_b") && listed("mod_b") && !on_shelf().count("mod_b"));
    // a machine that is to come with an attachment: not with one that is not bought, but with what it always has, has on, or lies on the map
    CHECK(!order("dozer", true, -1, bucket.c_str()) && toast.starts_with("Buy The mod_bucket") && !order("dozer", true, 3, bucket.c_str()) && !order("mod_b", true, -1, bucket.c_str()) && order("dozer", true, -1, "bucket") && order("dozer", false, 3, bucket.c_str()));
    tool_of = bucket; CHECK(order("mod_b", true, -1, bucket.c_str(), true) && freed_ == 1); tool_of = "short"; CHECK(!order("mod_b", true, -1, bucket.c_str()) && freed_ == 1);
    worn_ = bucket; CHECK(order("dozer", true, 3, bucket.c_str()) && !order("dozer", true, 4, bucket.c_str())); worn_.clear();
    map_row = bucket; on_map = 6; CHECK(order("dozer", true, -1, bucket.c_str()) && order(bucket.c_str()) && !order("dozer", true, -1, bucket.c_str(), true)); on_map = -1; map_row = "mod_a";

    // bought with the game's button: in the tab and out of the shop at once, in the record with the next tick. Not twice, not without money, not while a delivery is to be paid
    at<float>(box(site, off::kShopBox), off::kAwaited) = 5; CHECK(!buy("mod_a") && money == 198000 && !listed("mod_a")); at<float>(box(site, off::kShopBox), off::kAwaited) = 0;
    CHECK(buy("mod_a") && money == 123000 && listed("mod_a") && order("mod_a") && !on_shelf().count("mod_a") && found() == 2 && !buy("mod_a") && money == 123000);
    lock_tick(site); CHECK(in_file().find("mod_a # unsaved") != std::string::npos && owned_count(site) == 0); CHECK(!buy("bucket") && buy(bucket.c_str()) && money == 113000 && listed(bucket.c_str()) && order("dozer", true, -1, bucket.c_str()));
    money = 198000; game_has = {"dozer"}; again(); CHECK(!order("mod_a") && !listed(bucket.c_str()) && in_file().find("mod_") == std::string::npos);        // the game closed before it wrote the account: all of it is back
    { HANDLE h = CreateFileW(own_file(L"money_matters_unlocks_", "7").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); CHECK(h != INVALID_HANDLE_VALUE);      // another program has it open: later
      CHECK(buy("mod_a") && money == 123000 && order("mod_a")); lock_tick(site); CHECK(in_file().find("mod_a") == std::string::npos); CloseHandle(h); }
    lock_saved(); again(); CHECK(order("mod_a") && in_file().find("mod_a\n") != std::string::npos && in_file().find("unsaved") == std::string::npos);
    game_has = {"dozer"}; CHECK(listed("mod_a") && order("mod_a") && !on_shelf().count("mod_a") && owned_count(site) == 1);          // the record alone is enough
    CHECK(buy("mod_shop") && money == 121766 && listed("mod_shop") && on_shelf().at("mod_shop") == 1234); lock_tick(site); CHECK(in_file().find("mod_shop") != std::string::npos);
    CHECK(buy("dozer") == false && game_has.erase("dozer") && buy("dozer") && money == 116766); lock_tick(site); CHECK(in_file().find("dozer") == std::string::npos);        // the game's own machines are not in our record
    // switched off right after a purchase: it is in the record, the game's account confirms it while the mod is off, and it is there when it is on again
    { const double had = money = 100000; CHECK(buy("mod_trailer") && money == had - 30000); t7keys::g_on = false; lock_rest(); CHECK(in_file().find("mod_trailer # unsaved") != std::string::npos && as_ever()); lock_saved(); CHECK(in_file().find("mod_trailer\n") != std::string::npos && in_file().find("unsaved") == std::string::npos);
      game_has.erase("mod_trailer"); lock_tick(0); t7keys::g_on = true; again(); CHECK(listed("mod_trailer") && order("mod_trailer") && !on_shelf().count("mod_trailer") && money == had - 30000); }
    money = 10; CHECK(!buy("mod_b") && money == 10);
    lock_set(false, p); CHECK(as_ever()); lock_set(true, p); lock_tick(0); CHECK(on_shelf().size() == 2);
    refuse_hook_ = lock_at::kShopCalls[1]; lock_start(); CHECK(!lock_available() && lock_board_hooked()); refuse_hook_ = 0; lock_start(); CHECK(lock_available());                       // all of it or nothing
    DeleteFileW(own_file(L"money_matters_unlocks_", "7").c_str()); RemoveDirectoryW(mod_configs().c_str());
    printf(fails ? "%d FAILED\n" : "lock sim passed\n", fails);
    return fails != 0;
}
