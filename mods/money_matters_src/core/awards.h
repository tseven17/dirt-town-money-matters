// Money Matters: the badges. Each is one figure of a player with up to three steps, bronze, silver and gold. What was earned
// stays earned; only figures that the mod reads for certain count. No game code.
#pragma once
#include "scores.h"

namespace mm {
enum class Group { Deliver, Money, Ores, Machines, Work, Together, Contests, Clean, Upgrades, Explore, Jobs };
inline constexpr int kGroups = 11;
const char* group_name(int);
struct AwardKind {
    const char* id;                                      // in the scores file and in messages: never changed
    Group group;
    const char *name, *how;                              // how: "Earn # delivering", # is the step's figure
    char unit;                                           // $ money, t tonnes, h hours, k kilometres, n a number
    double at[3];                                        // 0: there is no such step
    bool past = false;                                   // from before 2.0: only who has it sees it
    int steps() const { return at[1] > 0 ? 3 : 1; }
};
const std::vector<AwardKind>& award_kinds();
int award_index(const std::string& id);                  // -1 unknown
double award_figure(const Profile&, int kind);           // how far they are
std::string award_text(const AwardKind&, int step);      // "Earn $1,000,000 delivering"; step 1 to 3
std::string award_progress(const AwardKind&, double figure, int step);                 // "412 of 1,000 t"
const char* step_name(const AwardKind&, int step);       // "bronze"; a badge with one step has no name for it

struct Badge {
    int kind = 0, step = 0;                              // step 0: not earned yet
    long long when = 0;                                  // the day of the highest step, 0 not known
    double figure = 0, next = 0, part = 1;               // of the next step, 0 none; how far from the last step to it
};
std::vector<Badge> badges_of(const Profile&, bool own);  // all of them, in their order. own false: only what their card or its figures say
std::vector<Badge> best_first(std::vector<Badge>);       // the earned ones: highest step first, then newest
std::vector<Badge> next_goals(std::vector<Badge>);       // the ones to come, nearest first
struct Earned { int kind, step; };
// writes down what is new. first: this player's badges were never worked out before, so nobody knows since when
std::vector<Earned> give_awards(Profile&, long long now);

// how hours went without a mishap, from the figures as they change
void watch_upright(Deeds&, double hours, int recoveries);
void count_company(const Store&, const std::string& me, Deeds&);       // who this player was in a game with
}  // namespace mm
