// What type of vehicle a machine is, from its name and from how its mod built it. No game code. From our Vehicle Search.
#pragma once
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace rm {
enum Type { kExcavators, kShovels, kLoaders, kDozers, kHaulers, kGraders, kRollers, kRoad, kCrushers, kConveyors, kMining, kCranes, kTrucks, kCars, kForestry,
            kTrailers, kPipes, kBuildings, kOther, kStation, kTypes };
const char* type_name(int);                              // for the player: "Excavator"

struct Parts {                                           // of a machine's own file
    std::set<std::string> tables;                        // the tables it has: "track_pair", "container"
    std::vector<std::string> bodies;                     // "boom", "blade"
    int axles = 0;
};
Parts read_parts(const std::string& toml);
Type type_of(const std::string& id, const std::string& name, int kind, const Parts* parts, const std::string& mod);   // kind: the catalog's. parts: null for the game's own machines

bool build_matters(const std::string& id, const std::string& name, int kind);     // false: the name says it all, its file need not be read

struct Made { Parts parts; std::string mod; };           // how an item was built, and its mod's name
std::optional<Made> read_made(const std::string& folder, const std::string& id);  // reads the mod's mod.toml and the one file it names for the item
}  // namespace rm
