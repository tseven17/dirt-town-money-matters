#include "lock_rules.h"
#include "lines.h"
#include "scores.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace mm {
std::set<std::string> read_unlocks(const std::string& t) {
    std::set<std::string> ids;
    for (size_t at = 0; at < t.size();) {
        const size_t end = std::min(t.find('\n', at), t.size());
        std::string l = t.substr(at, end - at);
        at = end + 1;
        l.resize(std::min(l.find('#'), l.size()));
        std::erase_if(l, [](char c) { return (unsigned char)c <= ' '; });
        if (!l.empty()) ids.insert(l);
    }
    return ids;
}
static const char kUnsaved[] = " # unsaved ";
std::string Unlocks::next(const std::string& text, bool watched, std::vector<std::string>& gone) {
    const std::string now = add_unlocks(settle_unlocks(text, saved && !lost, lost, gone), unsaved, watched && !saved);
    bought.merge(read_unlocks(now));
    known = true;
    return now;
}
void Unlocks::written(const std::string& text) {
    waiting = text.find(kUnsaved) != std::string::npos;
    unsaved.clear(); saved = lost = false;
}
std::string settle_unlocks(const std::string& t, bool saved, bool fresh, std::vector<std::string>& gone) {
    std::string o;
    for (size_t at = 0; at < t.size();) {
        const size_t end = std::min(t.find('\n', at), t.size() - 1) + 1;
        const std::string l = t.substr(at, end - at);
        at = end;
        const size_t mark = l.find(kUnsaved);
        if (mark == std::string::npos) { o += l; continue; }
        const std::string id = l.substr(0, mark);
        if (saved || !still_unsaved(l.c_str() + mark + sizeof kUnsaved - 1)) o += id + "\n";
        else if (fresh) gone.push_back(id);
        else o += l;
    }
    return o;
}
std::string add_unlocks(std::string t, const std::set<std::string>& ids, bool unsaved) {
    const std::set<std::string> had = read_unlocks(t);
    if (t.empty()) t = "# Money Matters: the modded items you have bought, one a line. The game keeps a list of its own\n"
                       "# too (player\\owned.toml).\n";
    if (t.back() != '\n') t += '\n';
    for (auto& id : ids) if (!had.count(id)) t += id + (unsaved ? std::string(kUnsaved) + "1\n" : "\n");
    return t;
}

bool may_order(const Order& o) { return !(o.on && o.bring && !o.here && o.modded && o.known && !o.owned); }
std::string refusal(const std::string& name, double price) {
    std::string s;                                       // a long name gets shorter before the end of the sentence is cut
    for (const int most : {48, 36, 24, 14}) if (s = form(Tr("Buy %s first: %s, in the station's SHOP tab"), clip(name, most).c_str(), money_text(price).c_str()); s.size() <= t7lang::kToast) break;
    return s;
}
}  // namespace mm
