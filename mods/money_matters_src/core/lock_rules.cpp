#include "lock_rules.h"
#include "lines.h"
#include "scores.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace mm {
namespace {
// Just enough TOML: calls each(section, key, value) for every line, key "" at a [section] or [[section]]. Values are
// raw text; an array, inline table or long string over several lines is one value.
template <class F> void toml(const std::string& t, F each) {
    std::string section;
    size_t i = t.starts_with("\xEF\xBB\xBF") ? 3 : 0;
    auto eol = [&](size_t p) { return std::min(t.find('\n', p), t.size()); };
    auto trim = [](std::string s) {
        while (!s.empty() && (unsigned char)s.back() <= ' ') s.pop_back();
        size_t a = 0;
        while (a < s.size() && (unsigned char)s[a] <= ' ') a++;
        return s.substr(a);
    };
    while (i < t.size()) {
        if ((unsigned char)t[i] <= ' ') { i++; continue; }
        if (t[i] == '#') { i = eol(i); continue; }
        if (t[i] == '[') {
            section.clear();
            for (; i < t.size() && t[i] != '\n' && t[i] != '#'; i++)
                if (!strchr("[]\"' \t\r", t[i])) section += t[i];
            i = eol(i);
            each(section, std::string(), std::string());
            continue;
        }
        const size_t eq = t.find('=', i);
        if (eq >= eol(i)) { i = eol(i); continue; }
        std::string key = trim(t.substr(i, eq - i)), value;
        std::erase_if(key, [](char c) { return c == '"' || c == '\''; });
        int depth = 0;
        for (i = eq + 1; i < t.size(); ) {
            const char c = t[i];
            if (c == '#') { i = eol(i); continue; }
            if (c == '\n' && depth <= 0) break;
            if (c == '"' || c == '\'') {
                const bool longer = t.compare(i, 3, std::string(3, c)) == 0;
                size_t e = i + (longer ? 3 : 1);
                if (longer) e = std::min(t.find(std::string(3, c), e), t.size() - 3) + 3;
                else {
                    while (e < t.size() && t[e] != c && t[e] != '\n') e += c == '"' && t[e] == '\\' ? 2 : 1;
                    e = std::min(e + 1, t.size());
                }
                value += t.substr(i, e - i);
                i = e;
                continue;
            }
            depth += (c == '[' || c == '{') - (c == ']' || c == '}');
            value += c;
            i++;
        }
        each(section, key, trim(value));
    }
}
double number(const std::string& raw) {                  // 0 for anything else
    std::string s = raw;
    std::erase(s, '_');
    char* end = nullptr;
    const double v = to_double(s.c_str(), &end);
    return !s.empty() && !*end && std::isfinite(v) ? v : 0;
}
std::string text(const std::string& raw) {               // a one-line string without escapes, else ""
    if (raw.size() < 2 || (raw[0] != '"' && raw[0] != '\'') || raw.back() != raw[0]) return "";
    std::string s = raw.substr(1, raw.size() - 2);
    return s.find_first_of(raw[0] == '"' ? "\"\\\n" : "'\n") == s.npos ? s : "";
}
}  // namespace

std::vector<ItemFile> items_of(const std::string& mod_toml) {
    std::vector<ItemFile> v;
    bool in = false;
    toml(mod_toml, [&](const std::string& section, const std::string& key, const std::string& value) {
        if (key.empty()) { if ((in = section == "item")) v.emplace_back(); }
        else if (in && key == "id") v.back().id = text(value);
        else if (in && key == "file") v.back().file = text(value);
    });
    std::erase_if(v, [](const ItemFile& i) {
        return i.id.empty() || i.file.empty() || i.file[0] == '/' || i.file[0] == '\\' || i.file.find(':') != i.file.npos || i.file.find("..") != i.file.npos;
    });
    return v;
}

bool item_stats(const std::string& item_toml, Stats& s) {
    s = {};
    double kg = 0, watts = 0, torque = 0, engine_rpm = 0, road_rpm = 0;
    bool road = false;
    toml(item_toml, [&](const std::string& in, const std::string& key, const std::string& value) {
        const double v = number(value);
        if (in == "body") {
            if (key == "mass") kg += std::max(0.0, v);
            if (key == "cut" && (value == "true" || value.starts_with("{"))) s.cut = true;
        } else if (in == "body.cut") s.cut = true;
        else if (in == "engine") {
            s.engine = true;
            if (key == "power") watts = std::max(watts, v);
            if (key == "rated_rpm" && engine_rpm <= 0) engine_rpm = v;
        } else if (in == "road_drive") {
            s.engine = road = true;
            if (key == "engine_torque" && torque <= 0) torque = v;
            if (key == "rated_rpm" && v > 0) road_rpm = v;
        } else if (in == "grade_hold") s.grade = true;
        else if (in == "container") s.bed = true;
        else if (in == "track_pair") s.tracked = true;
    });
    if (!(kg > 0) || !std::isfinite(kg)) return false;
    s.tonnes = kg / 1000;
    const double rpm = road_rpm > 0 ? road_rpm : engine_rpm > 0 ? engine_rpm : 2200;
    if (watts > 0) s.kw = watts / 1000;
    else if (road) s.kw = 0.8 * (torque > 0 ? torque : 800) * rpm * 2 * 3.14159265358979 / 60 / 1000;
    else if (s.engine) s.kw = 15 * s.tonnes;
    return true;
}

double lock_price(const Stats& s) {
    double p = 9000 * std::pow(s.tonnes, 0.55) * std::pow(std::max(s.kw, 10.0) / 100, 0.35) * (1 + 0.25 * s.cut + 0.15 * s.grade + 0.10 * s.bed);
    if (!(p > 8000)) return 8000;
    p = std::min(p, 1e8);
    const double unit = std::pow(10, std::floor(std::log10(p)) - 1);
    return std::round(p / unit) * unit;
}

std::string lock_tagline(const Stats& s) {
    char t[64];
    print(t, sizeof t, s.tonnes < 10 && s.tonnes != std::floor(s.tonnes) ? "%.1f t" : "%.0f t", s.tonnes);
    std::string o = t;
    print(t, sizeof t, ", %.0f kW", s.kw);
    o += s.engine && s.kw > 0 ? t : ", no engine";
    if (s.tracked) o += ", tracked";
    if (s.cut) o += ", digs";
    if (s.grade) o += ", grade hold";
    if (s.bed) o += ", bed";
    return o;
}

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
    if (t.empty()) t = "# Money Matters: the modded vehicles you have bought, one a line. The game keeps a list of its own\n"
                       "# too (player\\owned.toml).\n";
    if (t.back() != '\n') t += '\n';
    for (auto& id : ids) if (!had.count(id)) t += id + (unsaved ? std::string(kUnsaved) + "1\n" : "\n");
    return t;
}

bool may_order(const Order& o) { return !(o.on && o.bring && !o.here && o.priced && o.known && !o.owned); }
std::string refusal(const std::string& name, double price) { return "Buy " + clip(name, 70) + " in the shop first: " + money_text(price); }
}  // namespace mm
