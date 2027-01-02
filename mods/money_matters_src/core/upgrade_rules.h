// Upgrades that players buy for the machines they drive: what there is, what it costs, what it changes, the record of what
// was bought, and the bookkeeping of numbers changed in the game's memory. No game code in here.
#pragma once
#include "say.h"
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace mm {
enum class Up { Engine, Pull, Speed, Brakes, Response, Starter, Hydraulics, Force };
inline constexpr int kUps = 8, kUpLevels = 10;
struct UpKind {
    const char *id, *name, *what;                        // id: in the record file, never changed
    double price[kUpLevels];
    int percent[kUpLevels];
    bool less;                                           // the percent come off (a time gets shorter)
};
const UpKind& up_kind(Up);
double up_factor(Up, int level);                         // 1 at level 0
std::string up_effect(Up, int level, bool log = false);  // "+10% engine power"; "" at level 0. log: always English

// ---- what a player bought. A level is "unsaved" from the purchase until the game has written the account down too: should
// the game crash in between, the money is back on the next start, and the level goes back with it.
struct UpUnsaved { Up kind; int level; double price; };
struct UpRecord {
    int level[kUps] = {};
    std::vector<UpUnsaved> unsaved;
};
bool read_ups(const std::string& text, UpRecord&);       // false: not such a file. An empty text is an empty record
std::string write_ups(const UpRecord&);
void up_add(UpRecord&, Up, double price);                // the next level
void up_undo(UpRecord&, Up);                             // the level bought last was not paid
bool up_confirm(UpRecord&);                              // the game has written the account. True: changed
bool up_paid(UpRecord&, const UpRecord& paid);          // what is known to be paid stays, whatever the record says. True: changed
std::vector<UpUnsaved> up_drop_unsaved(UpRecord&);       // a game starts from the account's file: what is not paid in there goes

// ---- may the next level be bought?
struct UpAsk {
    int host = 0;                                        // the highest level the host allows, 0: upgrades are off
    int level = 0;                                       // bought so far
    bool known = false;                                  // the record was read
    bool real = false;                                   // a real game: no test drive, no editor
    bool busy = false;                                   // the game waits for a delivery it still has to charge
    double account = 0;
};
std::string up_refusal(Up, const UpAsk&);                // "" yes; else why not, for the player

// ---- numbers changed in memory, only for as long as one step of the simulation takes. In between everyone, other mods too,
// sees and changes the machine's own numbers, so it works on top of what they set and never adds up.
struct UpWant { float* at; double factor; };
class UpLoan {
public:
    void lend(uintptr_t owner, const std::vector<UpWant>&);                 // owner: the block the numbers lie in, readable now
    void give_back(const std::function<bool(uintptr_t)>& alive);            // what is not alive now waits: its block may come back
    size_t out() const { return lent_.size(); }
private:
    struct Lent { uintptr_t owner; float* at; float base, ours; };
    std::vector<Lent> lent_;
};
}  // namespace mm
