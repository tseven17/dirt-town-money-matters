// Only who delivers is paid. The game gives every player a crew share of every sale: each player's own game works it out, in
// two calls of one function, and adds it to that player's account. With the host's rule on, the seller's game takes the whole
// sale there and every other game takes nothing. The host books the load-out's trucks and is the only one who knows who
// filled them: it takes nothing there either, splits the money, and tells each guest their sum.
#include "mm.h"
#include "plain.h"
#include "pay.h"
#include <ctime>
#include <random>
#include <utility>

namespace mm {
namespace {
using namespace pay_at;
using ShareFn = double (*)(double, int, const void*);
ShareFn g_share[2];
bool g_ready, g_rule;
const char* g_why = TrMark("not started");
Share g_next = Share::Game;
PayList g_list;                                          // on the host
PayTaken g_taken;                                        // as a guest; kept, so that a rejoin takes what came in between
// On the host. A guest whose own game pays a crew share (no mod, or it is off) must not have the money of a truck in the sum
// as well. So it goes there once their mod has said, after the sale, that it holds its share back.
struct Maybe { std::string id; double money; ULONGLONG at; bool held; };    // held: it had said so shortly before too
std::vector<Maybe> g_maybe;
ULONGLONG g_ms;
bool g_grown;                                            // the sums, since the last look: into the file before they are told
double g_due;
double g_reward; ULONGLONG g_reward_until;                // of what comes in, this is for a rescue: its message has been shown
bool g_unsure;                                           // as a guest: the host's first word has not come yet
double g_if_on, g_if_off, g_late;                        // with the rule on: what is still missing; what was too much. Now sure, can be below 0

template <int K> double on_share(double total, int crew, const void* table) {
    if (!t7keys::On()) return g_share[K](total, crew, table);
    if (g_next == Share::None) return 0;
    if (g_next == Share::Hold) {
        const double game = g_share[K](total, crew, table);
        if (K == 0) { g_if_on += std::max(0.0, total - game); return game; }
        g_if_off += game;                                // paid all the same: who leaves again at once has nothing missing
        return game;
    }
    return g_share[K](total, g_next == Share::All ? 1 : crew, table);
}
}  // namespace

void pay_start() {
    if (!ml->HookCall(MOD, kOwnCall, kShare, (void*)&on_share<0>, (void**)&g_share[0]) ||
        !ml->HookCall(MOD, kPeerCall, kShare, (void*)&on_share<1>, (void**)&g_share[1])) g_why = TrMark("the game's crew share could not be hooked");
    else g_ready = true;
    if (!g_ready) ml->Log(MOD, "pay: %s: everyone is paid for every delivery", g_why);
}
void pay_set(bool on) {
    if (on == g_rule) return;
    g_rule = on;
    changed();                                           // the host waits to hear it
    ml->Log(MOD, "pay: %s", on ? "only who delivers is paid" : "the whole crew is paid, as the game has it");
}
bool pay_on() { return g_ready && g_rule; }
bool pay_available(const char** why) { if (why) *why = g_ready ? "" : g_why; return g_ready; }
Share pay_share(uintptr_t site, bool own, bool truck, int crew, bool others) {
    if (own) crew = (int)std::min<uint64_t>(at<uint64_t>(site, kCrewCount), 64);
    if (g_unsure && g_ready && !g_off && crew > 1) return own && truck ? Share::Game : Share::Hold;
    return share_of(pay_on() && !g_off, own, truck, crew, others);
}
void pay_next(Share s) { g_next = s; }

void pay_unsure(bool unsure, bool on) {
    if (g_unsure && !unsure) { g_late += on ? g_if_on - g_if_off : 0; g_if_on = g_if_off = 0; }
    g_unsure = unsure;
}
void pay_end() { g_unsure = false; g_if_on = g_if_off = g_late = 0; g_maybe.clear(); g_list.joined.clear(); g_reward = 0; }
PayTaken& pay_taken() { return g_taken; }
void pay_give(uintptr_t site, double m) { const uintptr_t a = box(site, off::kAccountBox); at<double>(a, kMoney) += m; at<double>(a, kEarned) += m; }

void pay_new_game(const PayList& had) {
    g_maybe.clear();
    g_list = had;
    if (had.game.empty()) {
        std::random_device r;
        char t[24];
        print(t, sizeof t, "%08x%08x", r(), r());
        g_list.game = t;
    }
    g_list.begin((long long)time(nullptr));
}
bool pay_grown() { return std::exchange(g_grown, false); }
void pay_truck(const std::vector<Sale>& parts, const std::string& me) {
    const std::vector<Who> all = present();
    for (const Sale& s : parts) {
        if (!(s.money > 0)) continue;
        auto give = [&](const std::string& id, double m) { if (id == me) g_due += m; else if (std::any_of(all.begin(), all.end(), [&](const Who& w) { return w.id == id; })) {
                const ULONGLONG said = net_held(id);
                g_maybe.push_back({id, m, g_ms, said && g_ms < said + 12000});           // a guest says it every 5 s
            } else { g_list.sums[id] += m; g_grown = true; }                         // has left
        };
        if (!s.id.empty()) { give(s.id, s.money); continue; }
        // nobody can be named for this part: everyone who is here, alike
        if (all.empty()) give(me, s.money);
        for (const Who& w : all) give(w.id, s.money / (double)all.size());
    }
    changed();
}
void pay_present(const std::vector<Who>& here, ULONGLONG ms) {
    g_ms = ms;
    auto is_here = [&](const std::string& id) { return std::any_of(here.begin(), here.end(), [&](const Who& w) { return w.id == id; }); };
    std::erase_if(g_list.joined, [&](auto& j) { return !is_here(j.first); });
    for (const Who& w : here) g_list.meet(w.id);
    std::erase_if(g_maybe, [&](const Maybe& m) {
        const bool sure = net_held(m.id) > m.at, left = !is_here(m.id);
        if (sure || (left && m.held)) { g_list.sums[m.id] += m.money; g_grown = true; changed(); return true; }
        if (!left && ms < m.at + 200000) return false;   // a guest keeps to the rule through 3 minutes without word
        ml->Log(MOD, "pay: %.2f of a truck not passed on: that player's own game pays a crew share", m.money);
        return true;
    });
}
void pay_reward(const std::string& id, double money, const std::string& me) {
    if (id == me) g_due += money; else { g_list.sums[id] += money; g_grown = true; }
    changed();
}
void pay_reward_told(double money) { g_reward += money; g_reward_until = GetTickCount64() + 60000; }
bool pay_settle() {
    bool any = false;
    for (const Maybe& m : g_maybe) if (m.held || net_held(m.id) > m.at) { g_list.sums[m.id] += m.money; any = true; }
    g_maybe.clear();
    return any;
}
void pay_rename(const std::string& from, const std::string& to) {
    if (from == to) return;
    for (Maybe& m : g_maybe) if (m.id == from) m.id = to;
    g_list.rename(from, to);
}
PayList pay_list(bool on) { PayList l = g_list; l.on = on; return l; }
void pay_account(bool saved) {
    if (saved ? g_taken.saved() : g_taken.lost()) changed();
}
bool pay_heard(const PayList& l, const std::string& me) {
    const double d = g_taken.due(l, me, g_ready && account_watched());
    if (g_ready) g_due += d;                             // else the game has paid its share
    return d > 0;
}
bool pay_tick(uintptr_t site) {
    if (g_late != 0) {
        ml->Log(MOD, "pay: %+.2f for sales from before the host's rule was known", g_late);
        pay_give(site, std::max(g_late, std::min(0.0, -at<double>(box(site, off::kAccountBox), kMoney))));
        g_late = 0;
    }
    if (g_due <= 0) return false;
    const double m = g_due;
    g_due = 0;
    pay_give(site, m);
    if (g_reward > 0 && GetTickCount64() > g_reward_until) g_reward = 0;
    const double reward = std::min(m, g_reward), truck = m - reward, now = at<double>(box(site, off::kAccountBox), kMoney);
    g_reward -= reward;
    if (reward > 0) ml->Log(MOD, "pay: %.2f for a rescue, %.2f in the account", reward, now);
    if (truck < 0.01) return true;
    ml->Log(MOD, "pay: %.2f for this player's part of a load-out truck, %.2f in the account", truck, now);
    t7lang::Toast(ml, form(Tr("Load-out truck sold. Your part: %s"), money_text(truck).c_str()).c_str());
    return true;
}
}  // namespace mm
