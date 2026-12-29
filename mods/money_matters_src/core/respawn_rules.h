// Whether machines and players may be moved by a respawn, and what it costs. No game or Windows code in here.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>

namespace mm {
enum Tele { kTeleAllowed, kTelePaid, kTeleNoVehicles, kTeleOff };           // as the game has it; at a climbing cost; players on foot only; nobody
struct RespawnRule {
    int mode = kTeleAllowed;
    int cost = 500, climb = 50, cool = 20;               // the first one; percent more each time; minutes of play that take one step off, 0 never
    bool operator==(const RespawnRule&) const = default;
};
inline RespawnRule sane(RespawnRule r) {
    r.mode = std::clamp(r.mode, 0, 3); r.cost = std::clamp(r.cost, 0, 1000000); r.climb = std::clamp(r.climb, 0, 300); r.cool = std::clamp(r.cool, 0, 600);
    return r;
}
inline int tele_mode(std::string t) {                    // as people type it; a word it does not know: allowed
    std::string s;
    for (char c : t) if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) s += (char)(c | 32);
    if (s == "paid" || s == "cost" || s == "costs") return kTelePaid;
    if (s == "novehicles" || s == "novehicle" || s == "vehiclesoff") return kTeleNoVehicles;
    if (s == "off" || s == "false" || s == "no" || s == "none") return kTeleOff;
    return kTeleAllowed;
}
inline const char* tele_word(int mode) { static const char* const w[] = {"allowed", "paid", "no vehicles", "off"}; return w[std::clamp(mode, 0, 3)]; }
inline int whole_number(const std::string& t, int otherwise) {              // "$1,500": 1500
    long long n = 0; bool any = false;
    for (char c : t) { if (c == '.') break; if (c >= '0' && c <= '9') { any = true; n = std::min(n * 10 + (c - '0'), 1000000000ll); } }
    return any ? (int)n : otherwise;
}
inline double respawn_price(const RespawnRule& r, int steps) {              // to the next ten
    const double p = r.cost * std::pow(1 + r.climb / 100.0, std::clamp(steps, 0, 40));
    return std::min(1e6, std::round(p / 10) * 10);
}
// the game's respawn window. why: 1 the player asked for it (Backspace, the menu), 2 fell off the map, 3 the station did: those two always work
inline bool key_refused(int mode, int why, bool seated) { return why == 1 && (mode == kTeleOff || (mode == kTeleNoVehicles && seated)); }
// the station board's RESPAWN and DESPAWN
struct Move {
    bool moves = false;                                  // brings a machine on the map to the station, or sends it back
    bool back = false;                                   // sends it back
    bool station = false, field = false, task = false;   // it is a forward station; it stands away from the one at hand; a rescue task holds it
};
// At a cost: what stands away comes for the fee. Sending it back and ordering it again would be a way around that
inline bool move_refused(int mode, const Move& m) {
    if (m.task) return false;
    return mode == kTelePaid ? m.back && m.field : mode >= kTeleNoVehicles && m.moves && (m.station || m.field);
}

struct Climb {                                           // how far this player's price has climbed
    int steps = 0;
    double rest = 0;                                     // seconds of play since the last one
    void paid() { steps = std::min(steps + 1, 40); rest = 0; }
    void play(const RespawnRule& r, double seconds) {
        if (!steps || r.cool <= 0) { rest = 0; return; }
        rest += seconds;
        if (rest >= r.cool * 60.0) { rest = 0; steps--; }
    }
};
}  // namespace mm
