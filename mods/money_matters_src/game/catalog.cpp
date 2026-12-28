// What the game calls a machine, and what class it is. The name is the one on the station's cards: from the game's own list,
// in the player's language. The class comes from the name and, for a machine from a mod, from what its file is built of.
#include "mm.h"
#include "watch.h"
#include "lock.h"
#include "machine_types.h"
#include "types.h"
#include "../core/lock_rules.h"
#include <fstream>
#include <sstream>

namespace mm {
namespace {
struct Known { std::string shown; int kind = 0; int cls = -1; bool stock = false; std::string mod; std::wstring folder; };
std::map<std::string, Known> g_known;
uint64_t g_rows, g_age;
bool g_broken;

std::wstring wide(const std::string& s) {
    std::wstring w(s.size(), 0);
    w.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), (int)w.size()));
    return w;
}
bool slurp(const std::wstring& path, std::string& out) {
    std::ifstream f(path.c_str(), std::ios::binary);
    if (!f) return false;
    std::stringstream s;
    s << f.rdbuf();
    out = s.str();
    return out.size() < 4 << 20;
}
void learn() {
    using namespace lock_at;
    const uintptr_t base = (uintptr_t)ml->game;
    struct { uintptr_t p; uint64_t n; } cat = {};
    ((void* (*)(void*))(base + kCatalog))(&cat);
    const uint64_t age = at<uint64_t>(base + kModsAge);
    if (!cat.p || cat.n > 20000 || (cat.n == g_rows && age == g_age)) return;
    g_rows = cat.n; g_age = age;
    g_known.clear();
    for (uint64_t i = 0; i < cat.n; i++) {
        const uintptr_t r = cat.p + i * kCatalogRow;
        const char *id = at<const char*>(r), *name = at<const char*>(r, kShown);
        if (!id || !*id) continue;
        Known& k = g_known[std::string(id, strnlen(id, 100))];
        k.kind = at<uint8_t>(r, kKind); k.stock = i < kStock;
        const char* say = name && *name ? ((const char* (*)(const char*))(base + act_at::kTranslate))(name) : nullptr;
        if (!say || !*say) say = name;
        if (say) k.shown = clip(std::string(say, strnlen(say, 100)), 48);
    }
    const uintptr_t mods = at<uintptr_t>(base + kMods);
    if (!mods) return;
    const List list = at<List>(mods), items = at<List>(mods, kItems);
    std::map<std::string, std::wstring> folders;
    for (uint64_t i = 0; i < list.n && i < 5000; i++) folders[str(list.p + i * kMod)] = wide(str(list.p + i * kMod + kModPath));
    for (uint64_t i = 0; i < items.n && i < 20000; i++) {
        const auto k = g_known.find(str(items.p + i * kItem));
        if (k == g_known.end() || k->second.stock) continue;
        k->second.mod = str(items.p + i * kItem + kItemMod);
        if (const auto f = folders.find(k->second.mod); f != folders.end()) k->second.folder = f->second;
    }
}
void learn_safe() {
    if (g_broken) return;
    __try { learn(); } __except (EXCEPTION_EXECUTE_HANDLER) { g_broken = true; ml->Log(MOD, "fault 0x%08lX in the list of machines: machines go by their keys until the next start", GetExceptionCode()); }
}
int work_out(const std::string& id, const Known& k) {
    std::string text;
    if (k.stock || k.folder.empty() || !slurp(k.folder + L"\\mod.toml", text)) return class_of(id, k.shown, k.kind, nullptr, k.mod);
    for (auto& i : items_of(text))
        if (i.id == id && slurp(k.folder + L"\\" + wide(i.file), text)) { const vs::Parts parts = vs::read_parts(text); return class_of(id, k.shown, k.kind, &parts, k.mod); }
    return class_of(id, k.shown, k.kind, nullptr, k.mod);
}
}  // namespace

std::string shown_name(const std::string& id) {
    learn_safe();
    const auto k = g_known.find(id);
    return k == g_known.end() ? "" : k->second.shown;
}
int machine_kind(const std::string& id) {
    learn_safe();
    const auto k = g_known.find(id);
    return k == g_known.end() ? -1 : k->second.kind;
}
int machine_class(const std::string& id, bool read) {
    learn_safe();
    const auto k = g_known.find(id);
    if (k == g_known.end()) return -1;
    if (k->second.cls < 0 && (read || k->second.stock)) k->second.cls = work_out(id, k->second);
    return k->second.cls;
}
}  // namespace mm
