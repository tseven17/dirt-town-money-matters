// What type a vehicle, an attachment or a trailer is, from its name and from how its mod built it. And where the cards go under their headings. No game code.
#pragma once
#include <set>
#include <string>
#include <vector>

namespace vs {
enum Type { kExcavators, kShovels, kLoaders, kDozers, kHaulers, kGraders, kRollers, kRoad, kCrushers, kConveyors, kMining, kCranes, kTrucks, kCars, kForestry,
            kTrailers, kPipes, kBuildings, kOther, kStation,                        // up to here Road Manager's copy has the same numbers
            // attachments
            kDigBuckets, kGradeBuckets, kRockBuckets, kBuckets, kGrapples, kLifting, kBreakers, kBlades, kRippers, kPlates, kCouplers, kSweepers, kTreeTools, kBodies,
            kRail, kBridges, kDrains, kConcrete, kHouseParts, kPlantParts, kOtherTools,
            // trailers; a towed crusher, roller or feeder is with the machines of its kind
            kDumpTrailers, kDeckTrailers, kTankTrailers, kLogTrailers, kDollies, kLiving, kTowed, kOtherTrailers,
            // vehicles again: new types go at the end
            kAircraft, kTypes };
const char* type_name(int);
int in_order(int i);                                     // the types as the lists show them: OTHER is the last one
std::vector<int> choices(int kind);                      // what a player can put an item of this kind under. None for the materials: they have only one
int type_named(const std::string& name, int kind);       // of those, -1: none

struct Parts {                                           // of a machine's own file
    std::set<std::string> tables;                        // the tables it has: "track_pair", "container"
    std::vector<std::string> bodies;                     // "boom", "blade"
    int axles = 0;
};
Parts read_parts(const std::string& toml);
Type type_of(const std::string& id, const std::string& name, int kind, const Parts* parts, const std::string& mod);   // kind: of the catalog row, 0 vehicle, 1 attachment, 2 trailer, 3 pipe. parts: null for the game's own machines

struct Heading { int group, count; float y; bool folded; };
struct Layout {
    struct Spot { int column = -1; float y = 0; };       // column -1: not drawn
    std::vector<Spot> spots;                             // by row
    std::vector<Heading> headings;
    int first = -1;                                      // the row that comes first
    float height = 0;
};
// group by row, -1 not shown. folded[g]: how many cards a folded group keeps back. heading 0: no headings, the groups follow each other
// the board measures in the game's font size, in pixels: 18 at 1080p, 25 at 1440p, about 38 at 4K
inline bool font_size_ok(float px) { return px >= 1 && px <= 400; }
Layout lay_out(const std::vector<int>& group, const std::vector<int>& folded, int columns, float card, float heading);
}  // namespace vs
