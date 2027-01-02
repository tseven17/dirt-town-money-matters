// Every list of the mod is put in order here: by one number each, the largest first, equal ones as they stood.
// std::stable_sort brings its own copy of a whole merge sort for each kind of list: twelve of them were more than 50 KB of the DLL. Here only numbers
// are sorted, once for all, and then each thing is moved to its place.
#pragma once
#include <algorithm>
#include <utility>
#include <vector>

namespace mm {
using Ranks = std::vector<std::pair<double, size_t>>;    // the number, and where its thing stands
inline void rank_all(Ranks& r) {
    for (auto& e : r) if (e.first != e.first) e.first = 0;      // not a number, from a broken file
    std::sort(r.begin(), r.end(), [](const auto& a, const auto& b) { return a.first > b.first || (a.first == b.first && a.second < b.second); });
}
template <class T, class F> void largest_first(std::vector<T>& v, F number) {
    Ranks r;
    for (size_t i = 0; i < v.size(); i++) r.push_back({(double)number(v[i]), i});
    rank_all(r);
    for (size_t i = 0; i < v.size(); i++) {
        if (r[i].second == i) continue;
        T first = std::move(v[i]);                       // everything that changes places with it, one after the other
        size_t to = i;
        for (size_t from; (from = std::exchange(r[to].second, to)) != i; to = from) v[to] = std::move(v[from]);
        v[to] = std::move(first);
    }
}
}  // namespace mm
