// The purchase lock and Vehicle Search together, on the game's own code for the station's board (0x136D410 in the public exe, 0x1236110 on staging5), in both load
// orders: which cards the tabs and the shop get. Vehicle Search's test real_board.cpp is what runs that code; here it gets rows.
// Whatever the board asks outside itself is answered here or there; pictures and clicks are not in it.
#define main real_board_alone
#define t7keys t7keys_vs                                 // in the game each DLL has its own switch
#include "../../vehicle_search_src/tests/real_board.cpp"
#undef main
#undef t7keys
#include <atomic>
namespace t7keys { inline std::atomic<bool> g_on{true}; }      // Money Matters' switch, as t7_keys.h has it
#include "mm.h"
#include "lock.h"
#include "respawn.h"
#include "watch.h"
#include "read_file.h"
#include <set>
namespace mm {
const MLApi* ml; bool g_off; std::recursive_mutex g_lock; std::string g_me = "pair";
std::string str(uintptr_t t) { const Text& s = at<Text>(t); return s.p && s.n < 512 ? std::string(s.p, (size_t)s.n) : std::string(); }
bool account_watched() { return true; } bool is_guest() { return false; } bool respawn_refuses(uintptr_t, uintptr_t) { return false; }
}
using Names = std::multiset<std::string>;
static std::vector<vs::Row> rows; static std::vector<std::string> names; static Names cards, offers; static std::set<std::string> owned{"stock0", "stock20"}; static std::string said; static std::map<uint32_t, void*> top; static int on_map = -1;
struct ShopRow_ { const char* id; uint64_t n; char a[16]; const char* line; uint64_t m; char b[16]; float price; }; static std::vector<ShopRow_> sale; static struct { void* p; uint64_t n, room; } sale_list;
static int kind_of(const std::string& id) { for (auto& r : rows) if (id == r.id) return r.kind; return 3; }
constexpr uint32_t kText = On(0x1340AC0, 0x1212590);     // std::string* (out, chars)
static void a_text(CONTEXT& c) { const char* s = (const char*)c.Rdx; const size_t n = strlen(s); char* p = n > 15 ? (char*)malloc(n + 1) : (char*)c.Rcx + 16; memcpy(p, s, n + 1); *(char**)c.Rcx = p; *(uint64_t*)(c.Rcx + 8) = n; c.Rax = c.Rcx; }
static uint32_t last_asked, last_from;                   // to find a wrong answer
static LONG CALLBACK more_answers(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && (e->ContextRecord->Rip < (uint64_t)g_img || e->ContextRecord->Rip >= (uint64_t)g_img + g_size + 0x10000)) printf("last asked: %x from %x\n", last_asked, last_from);
    CONTEXT& c = *e->ContextRecord; const uint32_t to = (uint32_t)(c.Rip - (uint64_t)g_img);
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || c.Rip < (uint64_t)g_img || c.Rip >= (uint64_t)g_img + g_size || e->ExceptionRecord->ExceptionInformation[0] != 8) return EXCEPTION_CONTINUE_SEARCH;
    last_asked = to; last_from = (uint32_t)(*(uint64_t*)c.Rsp - (uint64_t)g_img);
    using namespace mm::lock_at;
    auto text = [](uint64_t p) { return mm::str((uintptr_t)p); };
    switch (to) {
    case kCatalog: *(vs::Rows*)c.Rcx = {rows.data(), rows.size()}; c.Rax = c.Rcx; break;
    case On(0x19CFD20, 0x18A4920): c.Rax = strlen((const char*)c.Rcx); break;
    case On(0x19CFFB8, 0x18A4BC8): c.Rax = (uint64_t)(int64_t)memcmp((void*)c.Rcx, (void*)c.Rdx, c.R8); break;
    case On(0x19CFFC0, 0x18A4BD0): case On(0x19CFFC8, 0x18A4BD8): c.Rax = (uint64_t)memmove((void*)c.Rcx, (void*)c.Rdx, c.R8); break;
    case On(0x1CFA9F0, 0x1B24CE0): c.Rax = (uint64_t)calloc(1, (size_t)c.Rcx + 64); break;                                  // operator new; nothing is freed
    case On(0x1CFA970, 0x1B24C60): case On(0x1CFA990, 0x1B24C80): case On(0x1CB3910, 0x1AF13B0): break;
    case kText: a_text(c); break;
    case kShop: c.Rax = (uint64_t)&sale_list; break;
    case kListed: { const uint64_t* const r = (const uint64_t*)c.Rdx; const std::string id = On(0, 1) ? std::string((const char*)r[1], r[0]) : text(c.Rdx);      // turned around on staging5
        c.Rax = owned.count(id) || id.starts_with("mod") ? 1 : 0; break; }
    case kFind: c.Rax = owned.count(std::string((const char*)c.Rdx, c.R8)) ? 1 : c.Rcx + 8; break;
    case kMine: c.Rax = text(c.R8) == "mod_truck3" ? (uint64_t)(int64_t)on_map : ~0ull; break;
    case On(0x13B8C50, 0x1282A10): c.Rax = 1; break;
    case kTranslate: c.Rax = c.Rcx; break;
    default: return EXCEPTION_CONTINUE_SEARCH;
    }
    c.Rip = *(uint64_t*)c.Rsp; c.Rsp += 8;
    return EXCEPTION_CONTINUE_EXECUTION;
}
#ifdef T7_STAGING5
static void card(ImVec2*) {}                             // which row it is, the call for its picture says
static void offered(ImVec2*) { offers.insert(((const vs::Text*)(g_frame + vs::off::kOfferId))->p); }
static void (*picture_hook[2])(void*, ImDrawList*, const char*, uint64_t, uint64_t, float, int);
template <int I> static void pictured(void* r, ImDrawList* d, const char* id, uint64_t a, uint64_t b, float c, int e) { cards.insert(id); picture_hook[I](r, d, id, a, b, c, e); }
#else
static void card(ImVec2*) { cards.insert(rows[*(int*)(g_frame + vs::off::kRow)].id); }
static void offered(ImVec2*) { const auto& t = *(vs::Text*)(g_frame + vs::off::kOfferId); offers.insert(std::string(t.p, (size_t)t.n)); }
#endif
static const char* (*asked[2])(const char*);
template <int I> static const char* say(const char* e) { const char* s = asked[I](e); said = s; return s; }      // what the board gets while it draws, last
static int chain(const char* who, uint32_t at, uint32_t to, void* mine, void** theirs) {      // as the loader does: the later one stands before the earlier
#ifdef T7_STAGING5
    for (int i = 0; i < 2; i++) if (at == vs::rva::kPictureCalls[i]) { picture_hook[i] = (decltype(picture_hook[0]))mine; mine = i ? (void*)&pictured<1> : (void*)&pictured<0>; }
#endif
    if (const auto was = top.find(at); was != top.end()) { *theirs = was->second; memcpy(g_thunk, "\xFF\x25\0\0\0\0", 6); memcpy(g_thunk + 6, &mine, 8); *(int32_t*)(g_img + at + 1) = (int32_t)(g_thunk - (g_img + at + 5)); g_thunk += 16; }
    else if (!hook(who, at, to, mine, theirs)) return 0;
    else if (at == vs::rva::kCardCalls[0] || at == vs::rva::kCardCalls[1]) *theirs = (void*)&card;
    else if (std::find(std::begin(vs::rva::kOfferCalls), std::end(vs::rva::kOfferCalls), at) != std::end(vs::rva::kOfferCalls)) *theirs = (void*)&offered;
    else if (at == vs::rva::kAfterCall) *theirs = (void*)+[](ImVec2*) {};               // its measure is for a list without rows
    top[at] = mine;
    return 1;
}
static const int kMachines = 1, kTools = 0;                // the shop's pages; that these are the game's own numbers is checked first
static LONG CALLBACK neighbour(EXCEPTION_POINTERS* e) {     // what else is asked in the same 4 KB: a pointer to nothing, as real_board.cpp answers it
    CONTEXT& c = *e->ContextRecord;
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_PRIV_INSTRUCTION || (c.Rip - (uint64_t)g_img) >> 12 != vs::rva::kPage >> 12) return EXCEPTION_CONTINUE_SEARCH;
    if ((uint32_t)(c.Rip - (uint64_t)g_img) == kText) a_text(c); else c.Rax = (uint64_t)g_zero;        // on staging5 this one is in there too
    c.Rip = *(uint64_t*)c.Rsp; c.Rsp += 8;
    return EXCEPTION_CONTINUE_EXECUTION;
}
static void game_page_code() {                            // the game's own code says which page an item is on
    const uint32_t at = vs::rva::kPage, page = at & ~0xFFFu;
    std::vector<uint8_t> code(g_img + at, g_img + at + 0xB0);
    DWORD was; if ((at + 0xB0) >> 12 != at >> 12 || !VirtualProtect(g_img + page, 0x1000, PAGE_EXECUTE_READWRITE, &was)) { puts("no pages"); ExitProcess(4); }
    for (uint32_t i = page; i < page + 0x1000; i++) if (i < at || i >= at + 0xB0) g_img[i] = 0xF4;       // hlt, for neighbour()
    AddVectoredExceptionHandler(1, &neighbour);
}
static int page_of(const char* id) { return ((int (*)(const char*, uint64_t))(g_img + vs::rva::kPage))(id, strlen(id)) & 255; }
static void show(int tab, int shop, const char* search = "") {
    vs::g_text[shop >= 0 ? vs::list_on_page(shop) : tab][0] = 0;
    frame(true); *(int*)g_st = -1; g_st[off::kTab] = (uint8_t)tab; g_st[off::kShop] = shop >= 0; g_st[off::kShopTab] = (uint8_t)std::max(0, shop);
    strcpy_s(vs::g_text[shop >= 0 ? vs::list_on_page(shop) : tab], search);
    cards.clear(); offers.clear(); frame(false);
}
int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3 || !g_zero || !load(argv[1])) { puts("no exe"); return 1; }
    const bool ours_first = argv[2][0] == 'm';
    for (int i = 0; i < 34; i++) names.push_back("stock" + std::to_string(i));
    for (const char* n : {"mod_truck1", "mod_truck2_with_a_long_name", "mod_truck3", "mod_bucket1", "mod_bucket2", "mod_trailer1"}) names.push_back(n);
    for (size_t i = 0; i < names.size(); i++) rows.push_back({names[i].c_str(), names[i].c_str(), names[i].c_str(), (uint8_t)(i < 34 ? (i < 15 ? 0 : i < 30 ? 1 : 2) : i < 37 ? 0 : i < 39 ? 1 : 2)});
    for (const char* n : {"stock1", "stock16"}) sale.push_back({n, strlen(n), {}, "a line", 6, {}, 900});
    sale_list = {sale.data(), sale.size(), sale.size()};
    static void* context = g_zero; *(void**)(g_img + On(0x1F16690, 0x1CF3AF0)) = &context; *(void**)(g_zero + 0x1620) = g_zero + 0x4000;
    for (uint32_t at : {0x90u, 0x300u}) *(void**)(g_st + at) = g_st + at + 16;
    AddVectoredExceptionHandler(1, &answer); AddVectoredExceptionHandler(1, &more_answers); game_page_code();
    ImGui::CreateContext(); ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_RendererHasTextures; ImGui::GetIO().IniFilename = nullptr; ImGui::GetIO().Fonts->AddFontDefaultVector();
    static MLApi api = {}; ::ml = mm::ml = &api; api.game = (decltype(api.game))g_img; api.version = 5; api.HookCall = chain; api.Subscribe = [](const char*, int, void*) { return 1; };
    api.Log = [](const char*, const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); }; api.Toast = [](const char*) {};
    api.Setting = [](const char*, const char*, char* o, int n) { return snprintf(o, n, "true"); };
    api.ImGui = [](MLImGui* o) { *o = {}; o->context = ImGui::GetCurrentContext(); ImGuiMemAllocFunc a; ImGuiMemFreeFunc f; ImGui::GetAllocatorFunctions(&a, &f, &o->user); o->alloc = a; o->free = f; o->scale = g_screen.y / 1080; o->font_regular = o->font_bold = ImGui::GetFont(); return 1; };
    if (ours_first) { mm::lock_start(); vs::start(); } else { vs::start(); mm::lock_start(); }
    CHECK(!vs::g_off && vs::g_pins && vs::g_shop && mm::lock_available());
    for (int i = 0; i < 2; i++) { void* const mine = i ? (void*)&say<1> : (void*)&say<0>; const uint32_t at = vs::rva::kNoneCalls[i]; asked[i] = (decltype(asked[0]))top[at]; memcpy(g_thunk, "\xFF\x25\0\0\0\0", 6); memcpy(g_thunk + 6, &mine, 8); *(int32_t*)(g_img + at + 1) = (int32_t)(g_thunk - (g_img + at + 5)); g_thunk += 16; }
    const uintptr_t site = (uintptr_t)g_site_data; 
#ifdef T7_STAGING5
    static uint8_t started[0x200]; *(void**)(g_site_data + mm::off::kStartBox) = started;       // the account is one of its own already, from real_board.cpp
#endif
    mm::at<uint8_t>(mm::box(site, mm::off::kStartBox), mm::off::kReal) = 1;
    CreateDirectoryW((mm::own_file(L"x", "").substr(0, mm::own_file(L"x", "").rfind(L'\\'))).c_str(), nullptr);
    DeleteFileW(mm::own_file(L"money_matters_unlocks_", "pair").c_str());
    g_px = 18; g_screen = {1920, 1080}; g_left_on = true;
    mm::lock_tick(site);
    const Names v{"stock0", "mod_truck1", "mod_truck2_with_a_long_name", "mod_truck3"}, a{"stock20", "mod_bucket1", "mod_bucket2"};
    CHECK(page_of("stock0") == kMachines && page_of("mod_truck1") == kMachines && page_of("mod_trailer1") == kMachines && page_of("stock16") == kTools && page_of("mod_bucket1") == kTools);
    // off: as the game has it
    show(0, -1); CHECK(cards == v); show(1, -1); CHECK(cards == a); show(2, -1); CHECK(cards == Names{"mod_trailer1"}); show(0, kMachines); CHECK(offers == Names{"stock1"}); show(0, kTools); CHECK(offers == Names{"stock16"});
    // on: only what is bought in the tabs, the rest in the shop, and the search goes through both
    mm::lock_set(true, {});
    show(0, -1); CHECK(cards == Names{"stock0"}); show(1, -1); CHECK(cards == Names{"stock20"});
    show(2, -1); CHECK(cards.empty());
    show(0, kMachines); CHECK(offers == (Names{"stock1", "mod_truck1", "mod_truck2_with_a_long_name", "mod_truck3", "mod_trailer1"})); show(0, kTools); CHECK(offers == (Names{"stock16", "mod_bucket1", "mod_bucket2"}));
    show(0, kMachines, "truck2"); CHECK(offers == Names{"mod_truck2_with_a_long_name"}); show(0, -1, "truck2"); CHECK(cards.empty() && vs::g_count.hits == 0);
    on_map = 5; show(0, -1); CHECK(cards == (Names{"stock0", "mod_truck3"})); on_map = -1;                       // one that stands on the map stays
    owned.insert("mod_truck2_with_a_long_name"); owned.insert("mod_bucket1");                                          // bought
    show(0, -1); CHECK(cards == (Names{"stock0", "mod_truck2_with_a_long_name"}) && vs::g_count.all == 2); show(0, kMachines); CHECK(!offers.count("mod_truck2_with_a_long_name") && offers.size() == 4); show(1, -1); CHECK(cards == (Names{"stock20", "mod_bucket1"}));
    show(0, -1, "truck2"); CHECK(cards == Names{"mod_truck2_with_a_long_name"});
    // the line of an empty tab: ours, but the search's own when a search is why it is empty
    owned.clear(); said.clear(); show(2, -1); CHECK(said.starts_with("Nothing bought or found yet.")); said.clear(); show(1, -1); CHECK(said.starts_with("Nothing bought or found yet."));
    owned = {"mod_trailer1"}; said.clear(); show(2, -1, "zzz"); CHECK(said == "No trailer matches your search.");
    // one of the two switched off: the other goes on alone, and nothing of the one that is off is left
    owned = {"stock0", "stock20", "mod_bucket1"}; const Names kept{"stock1", "mod_truck1", "mod_truck2_with_a_long_name", "mod_truck3", "mod_trailer1"};
    auto search = [](bool on) { t7keys_vs::g_on = on; vs::switched(on); };
    for (int i = 0; i < 3; i++) {
        search(false); show(0, -1, "truck2"); CHECK(cards == Names{"stock0"}); show(0, kMachines, "truck2"); CHECK(offers == kept); said.clear(); show(2, -1, "zzz"); CHECK(said.starts_with("Nothing bought or found yet."));
        t7keys::g_on = false; show(0, -1, "truck2"); CHECK(cards == v); show(1, -1); CHECK(cards == a); show(0, kMachines); CHECK(offers == Names{"stock1"}); show(0, kTools); CHECK(offers == Names{"stock16"});
        search(true); show(0, -1, "truck2"); CHECK(cards == Names{"mod_truck2_with_a_long_name"}); show(0, kMachines); CHECK(offers == Names{"stock1"}); said.clear(); show(2, -1, "zzz"); CHECK(said == "No trailer matches your search.");
        t7keys::g_on = true; show(0, -1); CHECK(cards == Names{"stock0"}); show(0, kMachines, "truck2"); CHECK(offers == Names{"mod_truck2_with_a_long_name"});
    }
    mm::lock_set(false, {}); owned = {"stock0", "stock20"}; show(0, -1); CHECK(cards == v); show(0, kMachines); CHECK(offers == Names{"stock1"});
    CHECK(!vs::g_off && mm::lock_available());
    DeleteFileW(mm::own_file(L"money_matters_unlocks_", "pair").c_str());
    printf(fails ? "pair FAILED\n" : "pair passed (%s first)\n", ours_first ? "Money Matters" : "Vehicle Search");
    return fails != 0;
}
