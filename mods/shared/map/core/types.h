// What type of vehicle a machine is, from its names and from how its mod built it. No game code.
// Vehicle Search sorts it (vehicle_search_src/core/types.cpp, compiled in by types.cpp here): one list of words for all. Here are only the types as a map needs them
#pragma once
#include "../../../vehicle_search_src/core/types.h"
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace rm {
enum Type { kExcavators, kShovels, kLoaders, kDozers, kHaulers, kGraders, kRollers, kRoad, kCrushers, kConveyors, kMining, kCranes, kTrucks, kCars, kForestry,
            kTrailers, kPipes, kBuildings, kOther, kStation,        // up to here Vehicle Search has the same numbers
            kTrains, kAircraft, kTypes };                            // new ones at the end: what a player hid is kept by number
const char* type_name(int);                              // for the player: "Excavator"

struct Parts : vs::Parts {};                             // the tables and bodies of a machine's own file
Parts read_parts(const std::string& toml);
Type type_of(const std::string& id, const std::string& name, int kind, const Parts* parts, const std::string& mod);   // kind: the catalog's. parts: null for the game's own machines

struct Made { Parts parts; std::string mod; };           // how an item was built, and its mod's name
std::optional<Made> read_made(const std::string& folder, const std::string& id);  // not on the game's thread: opening a file can take long. Reads the mod's mod.toml and the one file it names for the item
}  // namespace rm
