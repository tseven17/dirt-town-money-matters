// Money Matters: what a player's hours at the controls went into, told from what the machine really does. The seconds are the
// game's own logbook's, so pause, menus, another speed of the game and a passenger's seat are right without a word about them here.
// No game code: tests/activity_tests.inc plays the situations.
#pragma once
#include "say.h"
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>

namespace mm {
// the numbers are in the scores file and in messages: only add at the end
enum class Job { Dig, Load, Push, Grade, Roll, RollStill, Haul, Empty, Tow, Plant, Travel, Other, Idle, Foot, None = -1 };
inline constexpr int kJobs = 14, kSeated = 13;           // the first kSeated are hours in a machine; on foot is not in the logbook
struct JobKind { const char *name, *what, *trade; };     // trade: what someone is called who does mostly this, null: says nothing
const JobKind& job_kind(int);

struct Done { double s = 0, t = 0, m = 0; };             // seconds, tonnes, metres
struct Mud { double s = 0, stuck = 0; int times = 0, rescues = 0; double earned = 0; void add(const Mud&); };       // driven in mud and stuck in it, seconds; how often. Part of the hours, told by Mud Town. rescues: others pulled out, and the pay for it
struct Work {
    Done all[kJobs];
    std::map<std::string, Done> by[kJobs];               // by machine
    Mud mud;
    double seated() const;
    double loaded_m() const { return all[(int)Job::Haul].m; }
    double driven_m() const;
    bool any() const { return seated() > 0 || all[(int)Job::Foot].s > 0; }
    void add(Job, const std::string& machine, const Done&, double sign = 1);
    void add(const Work&);
};
struct Part { int job; double s, share; };               // job kJobs: hours from before this was measured
// what the bar shows, most first, the unmeasured last. It adds up to at least hours: the logbook's, over all machines
std::vector<Part> parts_of(const Work&, double hours);

// how a machine works, from its type
enum class Trade { Digger, Dozer, Grader, Roller, Hauler, Plant, Any };
// one look at what this player does, a few times a second
struct Look {
    bool seated = false;                                 // else on foot
    std::string machine;                                 // its key in the logbook
    int index = -1;                                      // which one on this map
    double s = 0, t = 0;                                 // its seconds and tonnes in the logbook; on foot: the site's clock
    double at[3] = {};
    Trade trade = Trade::Any;
    bool turned = false;                                 // a control stands otherwise than at the last look
    bool pressed = false;                                // a pedal, stick or the wheel is held
    bool bed = false;                                    // it, or a trailer behind it, has a bed that sells
    double bed_t = 0;                                    // what lies in there
    bool filled = false;                                 // its bucket got emptier and another machine's bed or a hopper next to it fuller
    bool plant = false;                                  // material goes through it
    bool pulls = false;                                  // another machine comes along: on a rope, a trailer or a hook
    bool vibrates = false;                               // a drum that packs the ground now
};
bool hands_on(const float* inputs, int n);                  // a pedal, stick, wheel or a modded machine's own control stands off its middle, in the game's input record
// Mud Town counts for each machine since the map was loaded, whoever drives it. What it counts while this player has the controls is theirs
class MudWatch {
public:
    void look(uint64_t machine, const Mud& now, Mud& all, Mud& here);      // 0: at no controls
private:
    uint64_t machine_ = 0;
    Mud was_;
};
class Detector {
public:
    Job look(const Look&, Work& all, Work& here);        // books the time since the last look; what it is seen as now
    void forget() { *this = {}; }                        // another site
    Job now() const { return job_; }
private:
    struct Step { double s, d[3]; };
    bool have_ = false;
    Look was_;
    std::deque<Step> path_;                              // the last second and a half
    double clock_ = 0, turned_ = -1e9, moved_ = -1e9, seen_ = -1e9, cut_ = -1e9, mark_ = 0;      // in logbook seconds of this seat
    Job job_ = Job::None;
    Done cycle_;                                         // dug since the bucket was last emptied: loading, if it goes into a truck
};
}  // namespace mm
