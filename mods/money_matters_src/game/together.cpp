// Money Matters: what players do to each other. Contests over a few minutes and set phrases to cheer with. The host's
// game keeps the contest and passes everything on; a guest asks the host. Only fixed phrases, so nobody can write to a screen.
#include "mm.h"
#include "plain.h"
#include <algorithm>
#include <map>
#include <random>

namespace mm {
namespace {
Contest g_contest;
ULONGLONG g_ends;
long long g_done;                                        // the last contest that was called
std::map<std::string, ULONGLONG> g_last_act;
int g_from;                                              // the last sale before it began

std::string score_text(const Contest& c, double v) {
    char t[32];
    if (c.goal == Goal::Money || c.goal == Goal::Load) return money_text(v);
    print(t, sizeof t, "%.1f t", v);
    return t;
}
void finish() {
    if (g_done == g_contest.id) return;
    g_done = g_contest.id;
    const auto v = standings(g_contest);
    if (v.empty() || v[0].money <= 0) { ml->Toast("Contest over: nobody delivered"); return; }
    for (const Row& r : v) if (r.id == g_me && r.money > 0) { g_store.profiles[g_me].deeds.races++; changed(); }
    const bool mine = v[0].id == g_me;
    ml->Toast(("Contest over: " + (mine ? "you win" : v[0].name + " wins") + " with " + score_text(g_contest, v[0].money)).c_str());
    if (mine && v.size() > 1) { g_store.profiles[g_me].wins++; changed(); }
}
void start(const Act& a) {
    if (g_contest.id && g_contest.left > 0) return;
    std::random_device r;
    g_contest = {};
    g_contest.id = 1 + (long long)(r() >> 1);
    g_contest.goal = (Goal)a.n; g_contest.ore = a.ore; g_contest.by = a.from; g_contest.minutes = a.minutes; g_contest.left = a.minutes * 60;
    g_ends = GetTickCount64() + a.minutes * 60000ull;
    const Board* b = current();
    g_from = b && !b->sales.empty() ? b->sales.back().tick : -1;
    for (const Who& w : present()) g_contest.rows.push_back({w.id, w.name});
    changed();
    show_act(a);
    net_act(a, 0);
}
}  // namespace

const Contest& contest() { return g_contest; }
void contest_drop() { g_contest = {}; }

void contest_sales(const std::vector<Sale>& sales, bool named_later) {
    for (const Sale& s : sales) if (!named_later || s.tick > g_from) score(g_contest, s, named_later);
    if (const Board* b = current())
        for (Row& r : g_contest.rows) for (const Row& o : b->rows) if (o.id == r.id) r.name = o.name;
}
void contest_rename(const std::string& from, const std::string& to) {
    auto& v = g_contest.rows;
    auto a = std::find_if(v.begin(), v.end(), [&](const Row& r) { return r.id == from; });
    if (a == v.end()) return;
    auto b = std::find_if(v.begin(), v.end(), [&](const Row& r) { return r.id == to; });
    if (b == v.end()) { a->id = to; return; }
    b->money = g_contest.goal == Goal::Load ? std::max(a->money, b->money) : a->money + b->money;
    v.erase(a);
}
void contest_tick() {
    if (!g_contest.id || g_contest.left <= 0) return;
    const ULONGLONG ms = GetTickCount64();
    g_contest.left = ms >= g_ends ? 0 : (g_ends - ms) / 1000.0;
    if (is_guest()) { g_contest.left = std::max(0.01, g_contest.left); return; }       // the host calls the end
    if (g_contest.left <= 0) { changed(); finish(); }
}
void contest_from_host(const Contest& c) {
    const bool ran = g_contest.id == c.id && g_contest.left > 0;
    g_contest = c;
    g_ends = GetTickCount64() + (ULONGLONG)(c.left * 1000);
    if (ran && c.id && c.left <= 0) finish();
}

void show_act(const Act& a) {
    const std::string name = clip(a.name, 40);
    if (a.kind == 'c' && a.n < (int)std::size(kPhrases)) {
        const bool me = a.to == g_me;
        ml->Toast((name + (me ? "" : " to " + clip(a.to_name, 40)) + ": " + kPhrases[a.n]).c_str());
        if (me && a.from != g_me) { g_store.profiles[g_me].cheers++; changed(); }
    } else if (a.kind == 's') {
        const char* what[] = {"most money", "most tonnes", "biggest load"};
        ml->Toast((name + " starts a contest: " + (a.n == 3 ? "most " + (known_ore(a.ore) ? a.ore : std::string("of one ore")) : std::string(what[std::clamp(a.n, 0, 2)])) + " in " + std::to_string(a.minutes) + " minutes").c_str());
    } else if (a.kind == 'e') ml->Toast((name + " called off the contest").c_str());
    else if (const int i = a.kind == 'a' && yes("achievement messages") ? award_index(a.ore) : -1; i >= 0) {
        const AwardKind& k = award_kinds()[i];
        const std::string step = step_name(k, a.n), more = a.minutes > 0 ? " and " + std::to_string(std::min(a.minutes, 99)) + " more" : "";
        ml->Toast((name + " earned a badge: " + k.name + (step.empty() ? "" : " in " + step) + more).c_str());
    }
}
void host_act(Act a, uint64_t from) {
    const ULONGLONG ms = GetTickCount64();
    if (a.kind == 'p' || a.kind == 'q') return;          // versions before 2.0 tell of spills
    if (a.kind == 'a') {                                 // at most one in five seconds, so that nobody can fill a screen with them
        static std::map<std::string, ULONGLONG> said;
        ULONGLONG& last = said[a.from];
        if (award_index(a.ore) < 0 || a.n < 1 || a.n > 3 || (from && last && ms - last < 5000)) return;
        last = ms;
        if (from) show_act(a);
        net_act(a, from);
        return;
    }
    ULONGLONG& last = g_last_act[a.from];
    if (last && ms - last < 1000) return;    // less than the sender's own 1.5 s: messages can bunch up
    last = ms;
    if (a.kind == 'c') {
        if (a.n < 0 || a.n >= (int)std::size(kPhrases) || a.to == a.from) return;
        a.to_name.clear();
        for (const Who& w : present()) if (w.id == a.to) a.to_name = w.name;
        if (a.to_name.empty()) return;
        if (from) show_act(a);
        net_act(a, from);
    } else if (a.kind == 's') {
        if (a.n < 0 || a.n > 3 || a.minutes < 5 || a.minutes > 60 || (a.n == 3 && !known_ore(a.ore))) return;
        start(a);
    } else if (a.kind == 'e' && g_contest.id && g_contest.left > 0 && (a.from == g_contest.by || a.from == g_me)) {
        g_contest = {};
        changed(); show_act(a); net_act(a, 0);
    }
}
void tell_badge(const char* id, int step, int more) {
    if (!ml->Session(nullptr)) return;
    Act a;
    a.kind = 'a'; a.from = g_me; a.name = g_name; a.ore = id; a.n = step; a.minutes = more;
    if (is_guest()) net_act(a, 0); else host_act(a, 0);
}
void act(Act a) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    static ULONGLONG last;
    const ULONGLONG ms = GetTickCount64();
    if (ms - last < 1500) return;
    last = ms;
    a.from = g_me; a.name = g_name;
    if (a.kind == 'c') { g_store.profiles[g_me].deeds.cheering++; changed(); }
    if (a.kind == 'c') ml->Toast(("You to " + clip(a.to_name, 40) + ": " + kPhrases[a.n]).c_str());
    if (is_guest()) net_act(a, 0); else host_act(a, 0);
}
}  // namespace mm
