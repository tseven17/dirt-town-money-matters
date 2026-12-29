// The purchase lock for modded vehicles, trailers and attachments: who has bought what, whether an order may go. No game or Windows in here. What
// asks is game/lock.cpp (another name than this file's: both make an .obj in one folder).
#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace mm {
// What the host asks for each modded item, by kind. 0: that kind need not be bought
struct Prices {
    int vehicle = 75000, trailer = 30000, attachment = 10000;
    int of(int kind) const { return kind == 0 ? vehicle : kind == 1 ? attachment : kind == 2 ? trailer : 0; }      // the game's kinds; a pipe is never ours
    bool operator==(const Prices&) const = default;
};
// The record of what a player bought: an id a line, # comments. Lines are only ever added.
std::set<std::string> read_unlocks(const std::string& text);
std::string add_unlocks(std::string text, const std::set<std::string>& ids, bool unsaved);  // unsaved: the game has not written the account since
// The game takes the money but writes the account down later. saved: it has, so what was bought is paid for good. A game that
// starts (fresh) without that has its money back, and so the purchase goes: into gone
std::string settle_unlocks(const std::string& text, bool saved, bool fresh, std::vector<std::string>& gone);

// The record while a game runs. Nothing counts as written before it is: a file that is held is tried again with everything that was to go in
struct Unlocks {
    std::set<std::string> bought, unsaved;               // unsaved: bought, not in the file yet
    bool saved = false;                                  // the game has written the account since
    bool waiting = false;                                // the file has purchases that the game has not written down yet
    bool known = false;                                  // the file was read for this game, or there is none
    bool lost = false;                                   // a game has begun without the account that paid for what waits in the file
    void begin(bool watched) { known = false; bought.clear(); lost = !saved; if (lost && watched) unsaved.clear(); }      // watched: the hook on the account is in
    bool idle() const { return known && !lost && !saved && unsaved.empty() && !waiting; }
    bool account() { return saved = saved || !unsaved.empty() || waiting; }                                       // the game has written it. True: there is something to write
    std::string next(const std::string& text, bool watched, std::vector<std::string>& gone);                      // what the file should say
    void written(const std::string& text);               // and now it does
};

// An order from the station's board. Every field starts at "do not know", and what is not known is allowed.
struct Order {
    bool on = false;                                     // the host's switch
    bool bring = false;                                  // not a send back
    bool here = true;                                    // it calls a machine that is on the map already
    bool modded = false;                                 // a modded item that has to be bought
    bool known = false;                                  // the game's owned list and our record could both be read
    bool owned = false;                                  // in either of them
};
bool may_order(const Order&);
std::string refusal(const std::string& name, double price);    // fits the loader's toast (127 bytes)
}  // namespace mm
