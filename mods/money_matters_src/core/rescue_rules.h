// Pay for a rescue: who pulled whose machine out of the mud. No game or Windows code in here.
// The stuck player's game says that it is stuck. The host's game sees the ropes and how far everything moves, and decides.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace mm {
inline constexpr double kHeldFor = 15;                   // seconds really stuck before it counts, on top of the five that Mud Town waits
inline constexpr double kPulledOut = 4, kPulledFar = 20; // m from where it was stuck: onto firm ground, or this far through the mud
inline constexpr uint64_t kRescueEnds = 10 * 60000, kRescuePause = 15 * 60000;
inline constexpr int kRescuers = 16;                     // players in a session

// On the stuck player's own game
class StuckWatch {
public:
    int look(uint64_t machine, bool stuck, uint64_t ms) {        // the machine this player drives. Seconds it has been stuck when it is time to tell the host, else 0
        if (!machine || !stuck || machine != machine_) { machine_ = stuck ? machine : 0; since_ = ms; told_ = 0; return 0; }
        if (ms - since_ < kHeldFor * 1000 || (told_ && ms - told_ < 20000)) return 0;       // again now and then: the host may not have been ready
        told_ = ms;
        return (int)((ms - since_) / 1000);
    }
private:
    uint64_t machine_ = 0, since_ = 0, told_ = 0;
};

// What is on the other end of the rope
struct Hitch {
    int player = -1, machine = -1;                       // -1: no rope to another player's machine
    double x = 0, z = 0, line = 0;                       // where that machine is; how much of its own winch's line is out, 0 a chain
};
class Rescue {                                           // on the host: one stuck machine
public:
    int machine = -1, of = -1;                           // and the player who was stuck in it
    Rescue() = default;
    Rescue(int machine, int of, double x, double z, uint64_t ms) : machine(machine), of(of), x_(x), z_(z), px_(x), pz_(z), ends_(ms + kRescueEnds) {}
    enum State { Open, Over, Done };
    // firm: it stands on firm ground now
    State look(double x, double z, bool firm, const Hitch& h, uint64_t ms) {
        if (!std::isfinite(x) || !std::isfinite(z) || ms > ends_ || std::hypot(x - px_, z - pz_) > 15) return Over;       // too late, or brought elsewhere
        px_ = x; pz_ = z;
        far_ = std::max(far_, std::hypot(x - x_, z - z_));
        if (h.player != on_.player || h.machine != on_.machine || (h.line > 0) != (on_.line > 0)) { settle(); on_ = h; from_ = far_; }
        if (h.player >= 0 && h.player < kRescuers) {     // no more than that machine did for it: one that only stands there on a slack chain has not pulled
            const double did = std::hypot(h.x - on_.x, h.z - on_.z) + std::max(0.0, on_.line - h.line);
            now_ = std::max(now_, std::min(far_ - from_, 2 * did));
        }
        double all = now_; for (double d : by_) all += d;
        if (far_ - all > std::max(3.0, all)) return Over;        // it got out by itself
        return rescuer() >= 0 && ((firm && far_ >= kPulledOut) || far_ >= kPulledFar) ? Done : Open;
    }
    int rescuer() const {                                // who pulled it furthest, -1 nobody far enough
        int best = -1; double most = kPulledOut - 0.5;
        for (int p = 0; p < kRescuers; p++) if (const double d = by_[p] + (p == on_.player ? now_ : 0); d > most) { most = d; best = p; }
        return best;
    }
private:
    void settle() { if (on_.player >= 0 && on_.player < kRescuers) by_[on_.player] += now_; now_ = 0; }
    double x_ = 0, z_ = 0, px_ = 0, pz_ = 0, far_ = 0, from_ = 0, now_ = 0, by_[kRescuers] = {};
    Hitch on_;                                           // the rope as it was when it was hooked on
    uint64_t ends_ = 0;
};

// So that nobody makes a living of it: a while without pay for the same two players, whoever pulls, and for the same machine
class RescuePause {
public:
    static uint64_t pair(const std::string& a, const std::string& b) { return std::max<uint64_t>(1, sum(std::min(a, b)) * 31 + sum(std::max(a, b))); }
    bool rests(uint64_t what, uint64_t ms) const { for (const Row& r : rows_) if (r.what == what && ms < r.until) return true; return false; }
    void begin(uint64_t what, uint64_t ms) {
        Row* to = &rows_[0];
        for (Row& r : rows_) { if (r.what == what) { to = &r; break; } if (r.until < to->until) to = &r; }
        *to = {what, ms + kRescuePause};
    }
private:
    struct Row { uint64_t what = 0, until = 0; } rows_[64];
    static uint64_t sum(const std::string& s) { uint64_t h = 14695981039346656037ull; for (unsigned char c : s) h = (h ^ c) * 1099511628211ull; return h; }
};
}  // namespace mm
