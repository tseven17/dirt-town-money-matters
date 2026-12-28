// The text of the mod's files and messages: a letter or a short word, then tab-separated fields. What is read is never trusted.
#pragma once
#include "pay_rules.h"
#include "plain.h"
#include <cmath>
#include <string>
#include <vector>

namespace mm {
inline constexpr size_t kText = 200, kPath = 1000;
inline bool sound(double v) { return std::isfinite(v) && v > 0 && v < 1e15; }
inline std::string esc(const std::string& s) {
    std::string o;
    for (unsigned char c : s.substr(0, kPath)) {
        if (c < 0x20 || c == '%' || c == 0x7f) { char t[4]; print(t, sizeof t, "%%%02X", c); o += t; } else o += (char)c;
    }
    return o;
}
inline std::string unesc(const std::string& s, size_t most) {
    std::string o;
    for (size_t i = 0; i < s.size() && o.size() < most; i++) {
        if (s[i] != '%') { o += s[i]; continue; }
        if (i + 2 >= s.size()) break;
        char c = (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16);
        i += 2;
        if ((unsigned char)c >= 0x20) o += c;            // no control characters on anyone's screen
    }
    return o;
}
inline std::string num(double v) { char t[40]; print(t, sizeof t, "%.4f", v); return t; }
inline double real(const std::string& s) { double v = to_double(s.c_str()); return sound(v) ? v : 0; }
inline double either(const std::string& s) { const double v = to_double(s.c_str()); return std::isfinite(v) && std::fabs(v) < 1e15 ? v : 0; }        // below 0 too
struct Line {
    std::string s;
    explicit Line(char c) : s(1, c) {}
    Line& operator<<(const std::string& v) { s += '\t'; s += esc(v); return *this; }
    Line& operator<<(double v) { s += '\t'; s += num(v); return *this; }
    Line& operator<<(long long v) { s += '\t'; s += std::to_string(v); return *this; }
};
// What the game has not written down yet is marked 1 in our files. Before 1.5 it was the date of the game's own file, which is not looked at any more: such a mark
// is from an earlier session, whose end the game wrote down, so it counts as paid
inline bool still_unsaved(const char* mark) { return strtoull(mark, nullptr, 10) == 1; }
// how far one sum was paid: the same fields in both files. A version before 1.5 reads the first four
template <class T> T taken_line(T l, const PayTaken& t, const std::string& game) {
    const auto s = t.sums.find(game); const auto u = t.unsaved.find(game); const auto r = t.runs.find(game);
    l << game << (s == t.sums.end() ? 0.0 : s->second);
    if (u != t.unsaved.end()) l << u->second << std::string("1"); else if (r != t.runs.end()) l << 0.0 << std::string("0");
    if (r != t.runs.end()) l << r->second;
    return l;
}
inline void read_taken(const std::vector<std::string>& f, PayTaken& t) {
    if (f.size() < 3 || f[1].empty() || t.sums.size() >= 1000) return;
    t.sums[f[1]] = either(f[2]);
    if (f.size() >= 5 && still_unsaved(f[4].c_str())) t.unsaved[f[1]] = either(f[3]);
    if (f.size() >= 6) t.runs[f[1]] = std::max(0ll, atoll(f[5].c_str()));
}
}  // namespace mm
