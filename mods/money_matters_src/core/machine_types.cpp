#include "machine_types.h"

namespace mm {
const char* class_name(int c) {
    static const char* const n[kClasses] = {TrMark("Excavators and shovels"), TrMark("Loaders"), TrMark("Dozers"), TrMark("Haul and dump trucks"), TrMark("Graders and scrapers"), TrMark("Rollers"), TrMark("Road builders"),
                                            TrMark("Crushers and plants"), TrMark("Mining machines"), TrMark("Cranes"), TrMark("Trucks and tractors"), TrMark("Cars and bikes"), TrMark("Forestry machines"), TrMark("Other machines")};
    return c >= 0 && c < kClasses ? n[c] : n[kClasses - 1];
}
namespace {
// The first word that a name holds decides; a space is the edge of a word. The order matters: a "dozer roller" rolls.
// Only what the card's classes need. Vehicle Search has longer lists of its own: it sorts attachments and trailers too, and reads a mod's files.
struct Word { const char* text; int cls; };
constexpr int kOther = kClasses - 1;
constexpr Word kVehicles[] = {
    {" portable ", kOther}, {" rw place ", kOther}, {" building ", kOther}, {" ramp ", kOther}, {" bridge ", kOther},
    {" roadheader ", 8}, {" tbm ", 8}, {"surface miner", 8}, {"strip miner", 8}, {"continuous miner", 8}, {"tunnel bor", 8}, {"kolossar", 8},
    {"roadmax", 6}, {"roadbuilder", 6}, {" paver ", 6}, {"striper", 6}, {"line paint", 6}, {"reclaimer", 6}, {"spreader", 6}, {"asphalt", 6},
    {"cold planer", 6}, {"trencher", 6}, {"drainage", 6}, {"rail setter", 6}, {"mudiron", 6},
    {" roller ", 5}, {"compactor", 5}, {"walze", 5}, {" tandem ", 5}, {"padfoot", 5}, {"sheepsfoot", 5},
    {"crush", 7}, {"screener", 7}, {"screening", 7}, {"trommel", 7}, {" plant ", 7}, {" power unit ", 7}, {"wash", 7}, {"conveyor", 7}, {"stacker", 7}, {"telebelt", 7},
    {"bagger 288", 8}, {"bagger288", 8}, {"takraf", 8}, {"bucket wheel", 8},
    {"dragline", 0}, {" shovel ", 0},
    {" crane ", 9}, {"kran ", 9}, {" grue ", 9}, {"telehandler", 9},
    {"skidder", 12}, {" tree ", 12}, {"timber", 12}, {"mulcher", 12}, {"harvester", 12}, {"forwarder", 12}, {"feller", 12},
    {"grader", 4}, {" 140h ", 4}, {" mg140 ", 4}, {"scraper", 4},
    {"excavat", 0}, {" digger ", 0}, {"backhoe", 0}, {"demolition robot", 0}, {" uds ", 0},
    {"low loader", 10}, {"lowloader", 10}, {"lowboy", 10}, {"prime mover", 10}, {"hooklift", 10}, {" winter ", 10},
    {"loader", 1}, {"dozer", 2}, {"raupe", 2},
    {"dump", 3}, {"tipper", 3}, {"kipper", 3},
    {"dirtbike", 11}, {"snowmobile", 11}, {"bandvagn", 11}, {" drone ", 11}, {" rc car ", 11}, {" utv ", 11}, {" atv", 11}, {" sxs ", 11}, {"trike", 11},
    {" quad ", 11}, {"dirtball", 11}, {" skate", 11}, {" snowboard ", 11}, {" skis ", 11}, {" pickup ", 11}, {" jeep ", 11},
    // less sure, so they come last
    {"feeder", 7}, {"haul", 3}, {" tractor ", 10}, {" semi ", 10}, {" truck ", 10}, {" miner ", 8}, {"spider", 11}, {" car ", 11}, {" bike ", 11}};
constexpr Word kTowed[] = {                              // machines on a trailer's wheels; every other trailer is "Other machines"
    {"crusher", 7}, {"screener", 7}, {"trommel", 7}, {" plant ", 7}, {"compact", 5}, {" roller ", 5}, {" walze ", 5}, {"feeder", 7}, {"conveyor", 7}, {"stacker", 7}};

void spaced(const std::string& s, std::string& to) {     // adds " cat 988 loader "
    to += ' ';
    for (unsigned char c : s) {
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c >= 128 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z')) to += (char)c;
        else if (to.back() != ' ') to += ' ';
    }
    if (to.back() != ' ') to += ' ';
}
template <size_t N> int first(const Word (&words)[N], const std::string& t) {
    for (const Word& w : words) if (t.find(w.text) != std::string::npos) return w.cls;
    return kOther;
}
}  // namespace
int class_of(const std::string& id, const std::string& name, int kind) {
    if ((kind != 0 && kind != 2) || id == "forward_station") return kOther;
    std::string t;
    spaced(name, t); t += '|'; spaced(id, t);
    return kind ? first(kTowed, t) : first(kVehicles, t);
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
