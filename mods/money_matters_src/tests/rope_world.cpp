// The ropes as the game's own code makes them, read by the mod's own code (game/rescue.cpp). Run by rope_world.py
// rope_world.exe <dirttown.exe> <site.toml> <machine> <machine with a winch>
#include "../../machines_stay_running_src/tests/world.h"
#include "../game/rescue.cpp"
namespace mm {
const MLApi* ml; bool g_off; std::string g_me, g_name; static int g_fails;
void fault(const char*, unsigned long) {} void net_act(const Act&, uint64_t) {} uint64_t net_player(int) { return 0; } bool net_heard(int) { return false; }
Who who(uintptr_t, int) { return {}; } void show_act(const Act&) {} void pay_reward(const std::string&, double, const std::string&) {}
bool place(uintptr_t machine, double* xyz) { alignas(32) double c[4] = {}; (*(void* (***)(double*, uintptr_t))machine)[off::kPosSlot / 8](c, machine); for (int i = 0; i < 3; i++) xyz[i] = c[i]; return true; }
#define CHECK(x) do { if (!(x)) { g_fails++; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)
#ifdef T7_STAGING5
constexpr uint32_t kApply = 0xD35230, kChain = 0xD36740, kWorld = 0x2C60, kSolverOf = 0x4EB500, kWind = 0x12D05C0;
#else
constexpr uint32_t kApply = 0xE42050, kChain = 0xE43520, kWorld = 0x4A40, kSolverOf = 0x4B3C70, kWind = 0x13EDE70;
#endif
// What the game's own hands ask for. kind 0: take the hook off a drum; 1: hang it onto a machine
struct Edit { uint8_t kind; int rope, number, player; uint8_t end, more[7], a[0x20], b[0x20]; float length; uint8_t way; int last[2]; };
static_assert(sizeof(Edit) == 0x68);
static void end_(uint8_t* e, int kind, int machine, int eye) { memset(e, 0, 0x20); ::at<int64_t>((uintptr_t)e, 4) = -1; e[0] = (uint8_t)kind; if (kind) { ::at<int>((uintptr_t)e, 4) = machine; ::at<int>((uintptr_t)e, 8) = eye; } }
static int run(int c, char** v) {
    const uintptr_t s = NewSite(v[2], nullptr); const int a = atoi(v[3]), b = atoi(v[4]); (void)c;
    for (int i = 0; i < 60; i++) WorldTick(s);
    Rope r[8]; CHECK(ropes_of(s, a, r, 8) == 0 && ropes_of(s, b, r, 8) == 0);
    CHECK(number_of(s, machine_at(s, a)) == a && number_of(s, 1) == -1 && worked_by(s, a) >= 0);
    bool tied = false; for (int x = 0; x < 2 && !tied; x++) for (int y = 4; y >= 0 && !tied; y--) for (float l = 3; l < 16 && !tied; l++) tied = ((bool (*)(uintptr_t, int, int, int, int, float))(g_exe + kChain))(s, a, x, b, y, l);
    CHECK(tied); WorldTick(s);
    CHECK(ropes_of(s, a, r, 8) == 1 && r[0].machine == b && r[0].line == 0); CHECK(ropes_of(s, b, r, 8) == 1 && r[0].machine == a && r[0].line == 0);
    printf("   a chain between %d and %d is seen from both\n", a, b);
    // the winch of b, its hook taken and hung onto a before the hand lets go
    const uintptr_t box = rope_at::kBox ? at<uintptr_t>(s, rope_at::kBox) : s; const int me = ::at<int>(s, oMe);
    auto rows = [&] { return at<List>(box, rope_at::kRopes); };
    Edit take = {}; take.player = me; end_(take.a, 4, b, 0); end_(take.b, 0, 0, 0); take.length = 20;
    CHECK(((bool (*)(uintptr_t, void*, void*))(g_exe + kApply))(s, &take, nullptr)); const uintptr_t row = rows().p + (rows().n - 1) * rope_at::kSize;
    CHECK(rows().n == 2 && ropes_of(s, a, r, 8) == 1);   // in the hand: not on a yet
    bool hung = false;
    for (int eye = 0; eye < 5 && !hung; eye++) {
        Edit e = {}; e.kind = 1; e.rope = at<int>(row, 0xD0); e.player = me; e.end = 1; e.length = 20; end_(e.a, 1, a, eye); end_(e.b, 0, 0, 0);
        hung = ((bool (*)(uintptr_t, void*, void*))(g_exe + kApply))(s, &e, nullptr);
    }
    CHECK(hung); WorldTick(s);
    auto out = [&](int of) { const int n = ropes_of(s, of, r, 8); CHECK(n == 2); float l = 0; for (int i = 0; i < n; i++) l = std::max(l, r[i].line); return l; };
    const float before = out(a); CHECK(before > 3 && before < 26); CHECK(out(b) == 0);       // it is b's line: seen from b it is no help that b gets
    // the hand was far off, so the game lays the hook down again: the same line goes on, on the ground
    const int solved = at<int>(row, rope_at::kSolved); CHECK(std::fabs(line_out(s, solved) - before) < 0.01f); const auto solver = ((uintptr_t (*)(uintptr_t))(g_exe + kSolverOf))(s + kWorld);
    for (int i = 0; i < 40; i++) { ((void (*)(uintptr_t, int, int, float))(g_exe + kWind))(solver, solved, 0, -0.05f); WorldTick(s); }       // as the winch does in a step
    const float after = line_out(s, solved); printf("   a winch line: %.2f m out, %.2f after winding in 2 m\n", before, after); CHECK(before - after > 1.5f && before - after < 2.5f);
    return g_fails;
}
}
int main(int c, char** v) { setvbuf(stdout, nullptr, _IONBF, 0); if (!LoadExe(v[1])) return 1; const int bad = mm::run(c, v); printf(bad ? "%d FAILED\n" : "ropes passed\n", bad); fflush(stdout); TerminateProcess(GetCurrentProcess(), bad != 0); }
