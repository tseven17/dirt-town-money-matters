// The purchase lock for modded vehicles: what one costs, who has bought what, whether an order may go. No game or
// Windows in here. The hooks are game/lock.cpp (another name than this file's: both make an .obj in one folder).
#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mm {
struct ItemFile { std::string id, file; };               // file: relative to the mod's folder
std::vector<ItemFile> items_of(const std::string& mod_toml);      // the [[item]] list; only plain paths inside the folder

struct Stats { double tonnes = 0, kw = 0; bool engine = false, cut = false, grade = false, bed = false, tracked = false; };
bool item_stats(const std::string& item_toml, Stats& out);        // false: it has no mass, so it gets no price
double lock_price(const Stats&);                         // 8,000 to 100,000,000, two figures
std::string lock_tagline(const Stats&);                  // "26 t, 447 kW, tracked, digs"

// The record of what a player bought: an id a line, # comments. Lines are only ever added.
std::set<std::string> read_unlocks(const std::string& text);
std::string add_unlocks(std::string text, const std::map<std::string, uint64_t>& ids);      // with the account file's date at the purchase
// The game takes the money but writes the account down later. written: that file's date now. A purchase from before a newer
// one is paid for good; when a game starts (fresh) from a file without it, the money is back and so the purchase goes: into gone
std::string settle_unlocks(const std::string& text, uint64_t written, bool fresh, std::vector<std::string>& gone);

// An order from the station's board. Every field starts at "do not know", and what is not known is allowed.
struct Order {
    bool on = false;                                     // the host's switch
    bool bring = false;                                  // not a send back
    bool here = true;                                    // it calls a machine that is on the map already
    bool priced = false;                                 // a modded vehicle that the shop sells because of us
    bool known = false;                                  // the game's owned list and our record could both be read
    bool owned = false;                                  // in either of them
};
bool may_order(const Order&);
std::string refusal(const std::string& name, double price);       // fits the loader's toast (127 bytes)
}  // namespace mm
