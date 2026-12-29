// What the game calls a machine, and what class it is. The name is the one on the station's cards: from the game's own list,
// in the player's language. The class comes from the name.
#include "mm.h"
#include "watch.h"
#include "lock.h"
#include "machine_types.h"

namespace mm {
namespace {
struct Known { std::string shown; int kind = 0; int cls = -1; bool stock = false; };
std::map<std::string, Known> g_known;
std::vector<Item> g_items;
uint64_t g_rows, g_age;
bool g_broken;

void learn() {
    using namespace lock_at;
    const uintptr_t base = (uintptr_t)ml->game;
    struct { uintptr_t p; uint64_t n; } cat = {};
    ((void* (*)(void*))(base + kCatalog))(&cat);
    const uint64_t age = at<uint64_t>(base + kModsAge);
    if (!cat.p || cat.n > 20000 || (cat.n == g_rows && age == g_age)) return;
    g_rows = cat.n; g_age = age;
    g_known.clear(); g_items.clear();
    for (uint64_t i = 0; i < cat.n; i++) {
        const uintptr_t r = cat.p + i * kCatalogRow;
        const char *id = at<const char*>(r), *name = at<const char*>(r, kShown);
        if (!id || !*id) continue;
        Known& k = g_known[std::string(id, strnlen(id, 100))];
        k.kind = at<uint8_t>(r, kKind); k.stock = i < kStock;
        const char* say = name && *name ? ((const char* (*)(const char*))(base + act_at::kTranslate))(name) : nullptr;
        if (!say || !*say) say = name;
        if (say) k.shown = clip(std::string(say, strnlen(say, 100)), 48);
        k.cls = class_of(id, k.shown, k.kind);
        if (k.kind <= 2) g_items.push_back({std::string(id, strnlen(id, 100)), k.kind, !k.stock});
    }
}
void learn_safe() {
    if (g_broken) return;
    __try { learn(); } __except (EXCEPTION_EXECUTE_HANDLER) { g_broken = true; ml->Log(MOD, "fault 0x%08lX in the list of machines: machines go by their keys until the next start", GetExceptionCode()); }
}
const Known* known(const std::string& id) {
    learn_safe();
    const auto k = g_known.find(id);
    return k == g_known.end() ? nullptr : &k->second;
}
}  // namespace

std::string shown_name(const std::string& id) { const Known* k = known(id); return k ? k->shown : ""; }
int machine_kind(const std::string& id) { const Known* k = known(id); return k ? k->kind : -1; }
int machine_class(const std::string& id) { const Known* k = known(id); return k ? k->cls : -1; }
bool modded_item(const std::string& id) { const Known* k = known(id); return k && !k->stock && k->kind <= 2; }
const std::vector<Item>& known_items() { learn_safe(); return g_items; }
}  // namespace mm
