// Pay for a rescue. The stuck player's game tells the host's (only it knows that the wheels dig in). The host's game sees the
// ropes, who works the machine on the other end and how far everything moves, decides, and pays once. It only reads.
#include "mm.h"
#include "pay.h"
#include "rescue.h"
#include "../core/rescue_rules.h"
#include "../../shared/t7_offers.h"

namespace mm {
namespace {
StuckWatch g_stuck;
Rescue g_open[4];
RescuePause g_pairs, g_machines;                         // the pairs rest through a new game too: loading a save again brings no new pay
uintptr_t g_mine;                                        // the machine the host drove last: it has the machines nobody drives as well, and those are not the host's work
struct Said { int machine; uint64_t from; } g_said[8]; int g_nsaid;      // who is stuck, as it came in since the last look

uintptr_t machine_at(uintptr_t site, int i) { const List m = at<List>(site, off::kMachines); return i >= 0 && (uint64_t)i < m.n ? at<uintptr_t>(m.p, i * 8) : 0; }
int worked_by(uintptr_t site, int i) { const List s = at<List>(site, off::kSimulators); return i >= 0 && (uint64_t)i < s.n ? at<int>(s.p, i * 4) : -1; }
int number_of(uintptr_t site, uintptr_t machine) {
    const List m = at<List>(site, off::kMachines);
    for (uint64_t i = 0; machine && i < m.n && i < 4096; i++) if (at<uintptr_t>(m.p, (uint32_t)i * 8) == machine) return (int)i;
    return -1;
}
struct Rope { int machine; float line; };                // the other end; line: how much of its winch's line is out, 0 a chain or the stuck machine's own winch
float line_out(uintptr_t site, int solved) {
    using namespace rope_at;
    uintptr_t s = at<uintptr_t>(at<uintptr_t>(site, kSolver), 0xA0);
    if (kSolverBox) s = at<uintptr_t>(s);
    const List parts = at<List>(at<uintptr_t>(s, kLines) + (uint64_t)(uint32_t)solved * kLine, kParts);
    double m = 0;
    for (uint64_t i = 0; i < parts.n && parts.n <= 4096; i++) m += at<double>(parts.p, (uint32_t)i * 8);
    return m > 0 && m < 1000 ? (float)m : 0;
}
int ropes_of(uintptr_t site, int machine, Rope* out, int most) {
    using namespace rope_at;
    int n = 0;
    __try {
        const uintptr_t b = kBox ? at<uintptr_t>(site, kBox) : site;
        const List l = b ? at<List>(b, kRopes) : List{};
        for (uint64_t i = 0; l.p && i < l.n && l.n <= 4096 && n < most; i++) {
            const uintptr_t row = l.p + i * kSize;
            for (int e = 0; e < 2; e++) {
                const uintptr_t mine = row + e * kOtherEnd, other = row + (1 - e) * kOtherEnd;
                if (at<uint8_t>(mine, kState) != 2 || at<uint8_t>(other, kState) != 2 || at<int>(mine, kMachine) != machine) continue;
                const uint8_t a = at<uint8_t>(mine, kKind), o = at<uint8_t>(other, kKind);
                if ((a != 1 && a != 4) || (o != 1 && o != 4) || at<int>(other, kMachine) == machine) continue;
                const int solved = at<int>(row, kSolved);
                out[n++] = {at<int>(other, kMachine), o == 4 && solved >= 0 ? line_out(site, solved) : 0};
                break;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { n = 0; }
    return n;
}
// the softest or firmest of the ground under a machine, -1 not known
float soft_at(const t7offers::MudOffer* mud, double x, double z) {
    float most = -1;
    __try {
        if (mud->level() <= 0) return -1;
        static const double d[5][2] = {{0, 0}, {2, 0}, {-2, 0}, {0, 2}, {0, -2}};
        for (auto& o : d) { t7offers::MudSpot s{sizeof s}; if (mud->spot(x + o[0], z + o[1], &s)) most = std::max(most, s.soft); }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
    return most;
}
constexpr float kMud = 0.12f;                            // from here on Mud Town calls it mud

void open(uintptr_t site, const t7offers::MudOffer* mud, int machine, int player, ULONGLONG ms) {
    const uintptr_t m = machine_at(site, machine);
    double at_[3];
    if (!m || (player ? worked_by(site, machine) != player : m != g_mine) || g_machines.rests(machine + 1, ms) || !place(m, at_) || soft_at(mud, at_[0], at_[2]) < kMud) return;
    Rescue* to = nullptr;
    for (Rescue& r : g_open) { if (r.machine == machine) return; if (r.machine < 0) to = &r; }
    if (!to) return;
    *to = Rescue(machine, player, at_[0], at_[2], ms);
    ml->Log(MOD, "rescue: player %d is stuck in the mud", player);
}
Hitch hitch(uintptr_t site, const Rescue& r) {
    Rope ropes[8];
    for (int i = 0, n = ropes_of(site, r.machine, ropes, 8); i < n; i++) {
        const uintptr_t x = machine_at(site, ropes[i].machine);
        const int by = worked_by(site, ropes[i].machine);
        double at_[3];
        if (!x || by < 0 || by >= kRescuers || by == r.of || (by ? by == worked_by(site, r.machine) : x != g_mine) || !place(x, at_)) continue;
        return {by, ropes[i].machine, at_[0], at_[2], ropes[i].line};
    }
    return {};
}
void pay(uintptr_t site, const Rescue& r, double money, ULONGLONG ms) {
    const int by = r.rescuer();
    const Who a = who(site, by ? by : -1), b = who(site, r.of ? r.of : -1);
    const uint64_t pair = RescuePause::pair(a.id, b.id);
    if (a.id == b.id || a.id.starts_with("n:") || (by && !net_heard(by))) { ml->Log(MOD, "rescue: player %d is not paid: without this mod", by); return; }
    if (g_pairs.rests(pair, ms)) { ml->Log(MOD, "rescue: players %d and %d had one a short while ago: no pay", by, r.of); return; }
    g_pairs.begin(pair, ms); g_machines.begin(r.machine + 1, ms);
    Act t;
    t.kind = 'r'; t.from = a.id; t.name = a.name; t.to = b.id; t.to_name = b.name; t.n = (int)money;
    show_act(t); net_act(t, 0);                          // before the money, so that the other game knows what it is for
    pay_reward(a.id, money, g_me);
    ml->Log(MOD, "rescue: player %d pulled player %d out of the mud: %.0f", by, r.of, money);
}
}  // namespace

void rescue_stuck(uintptr_t site, uintptr_t driven, bool stuck, bool guest, ULONGLONG ms) {
    if (!guest && driven) g_mine = driven;
    const int s = g_stuck.look(driven, stuck, ms);
    if (!s || !ml->Session(nullptr)) return;
    Act a;
    a.kind = 'm'; a.from = g_me; a.name = g_name; a.n = number_of(site, driven); a.minutes = s;
    if (a.n < 0) return;
    if (guest) net_act(a, 0); else rescue_said(a, 0);
}
void rescue_said(const Act& a, uint64_t from) { if (g_nsaid < 8 && a.minutes >= (int)kHeldFor) g_said[g_nsaid++] = {a.n, from}; }
void rescue_tick(uintptr_t site, const t7offers::MudOffer* mud, const RescueRule& rule, ULONGLONG ms) {
    if (!mud || !rule.on || !(rule.pays > 0) || !ml->Session(nullptr)) { for (Rescue& r : g_open) r = {}; g_nsaid = 0; return; }
    for (int k = 0; k < g_nsaid; k++) {
        const Said& s = g_said[k];
        int p = s.from ? -1 : 0;
        for (int i = 1; s.from && i < kRescuers; i++) if (net_player(i) == s.from) p = i;
        if (p >= 0) open(site, mud, s.machine, p, ms);
    }
    g_nsaid = 0;
    for (Rescue& r : g_open) {
        if (r.machine < 0) continue;
        const uintptr_t m = machine_at(site, r.machine);
        double at_[3];
        if (!m || !place(m, at_)) { r = {}; continue; }
        const float soft = soft_at(mud, at_[0], at_[2]);
        const Rescue::State s = r.look(at_[0], at_[2], soft >= 0 && soft < kMud, hitch(site, r), ms);
        if (s == Rescue::Open) continue;
        const Rescue was = r;
        r = {};
        if (s == Rescue::Done) pay(site, was, rule.pays, ms);
    }
}
void rescue_drop() { g_stuck = {}; g_machines = {}; g_mine = 0; g_nsaid = 0; for (Rescue& r : g_open) r = {}; }
}  // namespace mm
