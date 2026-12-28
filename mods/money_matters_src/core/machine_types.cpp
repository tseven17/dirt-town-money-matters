#include "machine_types.h"
#include "types.h"

namespace mm {
const char* class_name(int c) {
    static const char* const n[kClasses] = {"Excavators and shovels", "Loaders", "Dozers", "Haul and dump trucks", "Graders and scrapers", "Rollers", "Road builders",
                                            "Crushers and plants", "Mining machines", "Cranes", "Trucks and tractors", "Cars and bikes", "Forestry machines", "Other machines"};
    return c >= 0 && c < kClasses ? n[c] : n[kClasses - 1];
}
bool file_matters(const std::string& id, const std::string& name, int kind) {
    vs::Parts shovel, crusher;                           // a name that tells wins over either
    shovel.bodies = {"dipper"}; crusher.tables = {"shaker"};
    return kind == 0 && vs::type_of(id, name, kind, &shovel, "") != vs::type_of(id, name, kind, &crusher, "");
}
int class_of(const std::string& id, const std::string& name, int kind, const vs::Parts* parts, const std::string& mod) {
    switch (vs::type_of(id, name, kind, parts, mod)) {
    case vs::kExcavators: case vs::kShovels: return 0;
    case vs::kLoaders: return 1;
    case vs::kDozers: return 2;
    case vs::kHaulers: return 3;
    case vs::kGraders: return 4;
    case vs::kRollers: return 5;
    case vs::kRoad: return 6;
    case vs::kCrushers: case vs::kConveyors: return 7;
    case vs::kMining: return 8;
    case vs::kCranes: return 9;
    case vs::kTrucks: return 10;
    case vs::kCars: return 11;
    case vs::kForestry: return 12;
    default: return 13;
    }
}
Trade trade_of_class(int c) {
    switch (c) {
    case 0: case 1: case 8: return Trade::Digger;
    case 2: return Trade::Dozer;
    case 3: return Trade::Hauler;
    case 4: return Trade::Grader;
    case 5: return Trade::Roller;
    case 7: return Trade::Plant;
    default: return Trade::Any;
    }
}
}  // namespace mm
