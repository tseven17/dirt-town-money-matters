#include "types.h"
#include <algorithm>
#include <cstring>
#include <iterator>

namespace vs {
const char* type_name(int t) {
    static const char* const n[] = {"EXCAVATORS", "SHOVELS AND DRAGLINES", "LOADERS", "DOZERS", "HAUL AND DUMP TRUCKS", "GRADERS AND SCRAPERS", "ROLLERS AND COMPACTORS",
        "ROAD BUILDING", "CRUSHERS, SCREENS AND PLANTS", "CONVEYORS AND FEEDERS", "MINING MACHINES", "CRANES", "TRUCKS AND TRACTORS", "CARS AND OFF-ROAD", "FORESTRY",
        "TRAILERS", "PIPES", "BUILDINGS AND SITE PARTS", "OTHER", "FORWARD STATION",
        "DIGGING AND TRENCHING BUCKETS", "GRADING AND DITCHING BUCKETS", "ROCK AND SIEVE BUCKETS", "OTHER BUCKETS", "CLAWS AND GRABS", "FORKS, HOOKS AND LIFTING",
        "BREAKERS, DRILLS AND CUTTERS", "BLADES AND PLOWS", "RIPPERS AND RAKES", "ROLLERS AND PLATES", "TILTROTATORS AND COUPLERS", "BROOMS AND MOWERS", "FORESTRY TOOLS",
        "CONTAINERS AND TRUCK BODIES", "RAIL AND TRACK", "BRIDGES AND RAMPS", "PIPES, CULVERTS AND DRAINS", "CONCRETE AND PRECAST", "BUILDING AND STREET PARTS",
        "FACTORY AND PLANT PARTS", "OTHER ATTACHMENTS",
        "DUMP TRAILERS", "LOWBOYS AND FLATBEDS", "TANK TRAILERS", "LOG AND BALE TRAILERS", "DOLLIES", "OFFICES AND LIVING", "TOWED MACHINES", "OTHER TRAILERS"};
    static_assert(std::size(n) == kTypes);
    return t >= 0 && t < kTypes ? n[t] : "OTHER";
}

Parts read_parts(const std::string& t) {
    Parts p;
    bool body = false;
    for (size_t i = t.starts_with("\xEF\xBB\xBF") ? 3 : 0; i < t.size();) {
        const size_t e = std::min(t.find('\n', i), t.size());
        size_t a = i;
        i = e + 1;
        while (a < e && (t[a] == ' ' || t[a] == '\t')) a++;
        if (a == e || t[a] == '#') continue;
        if (t[a] == '[') {
            while (a < e && (t[a] == '[' || t[a] == ' ')) a++;
            const std::string name = t.substr(a, std::min(t.find_first_of(".] \t\r\n", a), e) - a);
            body = name == "body";
            if (name == "axle") p.axles++;
            if (!name.empty() && p.tables.size() < 200) p.tables.insert(name);
        } else if (body && t.compare(a, 4, "name") == 0 && p.bodies.size() < 200) {
            const size_t q = t.find_first_of("\"'", a), z = q < e ? t.find(t[q], q + 1) : std::string::npos;
            if (z != std::string::npos && z < e && t.find('=', a) < q) p.bodies.push_back(t.substr(q + 1, z - q - 1));
        }
    }
    return p;
}

namespace {
struct Word { const char* text; Type type; };
// A name decides by the first of these it holds; a space is the edge of a word. The order matters: a "dozer roller" rolls.
constexpr Word kSure[] = {
    {" portable ", kBuildings}, {" rw place ", kBuildings}, {" building ", kBuildings}, {" ramp ", kBuildings}, {" bridge ", kBuildings},
    {" roadheader ", kMining}, {" tbm ", kMining}, {"surface miner", kMining}, {"strip miner", kMining}, {"continuous miner", kMining}, {"tunnel bor", kMining}, {"kolossar", kMining},
    {"roadmax", kRoad}, {"roadbuilder", kRoad}, {" paver ", kRoad}, {"striper", kRoad}, {"line paint", kRoad}, {"reclaimer", kRoad}, {"spreader", kRoad}, {"asphalt", kRoad},
    {"cold planer", kRoad}, {"trencher", kRoad}, {"drainage", kRoad}, {"rail setter", kRoad}, {"mudiron", kRoad},
    {" roller ", kRollers}, {"compactor", kRollers}, {"walze", kRollers}, {" tandem ", kRollers}, {"padfoot", kRollers}, {"sheepsfoot", kRollers},
    {"crush", kCrushers}, {"screener", kCrushers}, {"screening", kCrushers}, {"trommel", kCrushers}, {" plant ", kCrushers}, {" power unit ", kCrushers}, {"wash", kCrushers},
    {"conveyor", kConveyors}, {"stacker", kConveyors}, {"telebelt", kConveyors},
    {"bagger 288", kMining}, {"bagger288", kMining}, {"takraf", kMining}, {"bucket wheel", kMining},
    {"dragline", kShovels}, {" shovel ", kShovels},
    {" crane ", kCranes}, {"kran ", kCranes}, {" grue ", kCranes}, {"telehandler", kCranes},
    {"skidder", kForestry}, {" tree ", kForestry}, {"timber", kForestry}, {"mulcher", kForestry}, {"harvester", kForestry}, {"forwarder", kForestry}, {"feller", kForestry},
    {"grader", kGraders}, {" 140h ", kGraders}, {" mg140 ", kGraders}, {"scraper", kGraders},
    {"excavat", kExcavators}, {" digger ", kExcavators}, {"backhoe", kExcavators}, {"demolition robot", kExcavators}, {" uds ", kExcavators},
    {"low loader", kTrucks}, {"lowloader", kTrucks}, {"lowboy", kTrucks}, {"prime mover", kTrucks}, {"hooklift", kTrucks}, {" winter ", kTrucks},
    {"loader", kLoaders}, {"dozer", kDozers}, {"raupe", kDozers},
    {"dump", kHaulers}, {"tipper", kHaulers}, {"kipper", kHaulers},
    {"dirtbike", kCars}, {"snowmobile", kCars}, {"bandvagn", kCars}, {" drone ", kCars}, {" rc car ", kCars}, {" utv ", kCars}, {" atv", kCars}, {" sxs ", kCars}, {"trike", kCars},
    {" quad ", kCars}, {"dirtball", kCars}, {" skate", kCars}, {" snowboard ", kCars}, {" skis ", kCars}, {" pickup ", kCars}, {" jeep ", kCars},
};
// only when how it is built says nothing
constexpr Word kMaybe[] = {{"feeder", kConveyors}, {"haul", kHaulers}, {" tractor ", kTrucks}, {" semi ", kTrucks}, {" truck ", kTrucks}, {" miner ", kMining}, {"spider", kCars}, {" car ", kCars}, {" bike ", kCars}, {"tracked", kOther}};

// ---- attachments. English first, then what French, German, Spanish, Italian, Polish, Czech, Swedish and Russian mods call it
constexpr Word kBucketWords[] = {{"bucket", kBuckets}, {"godet", kBuckets}, {"l\xC3\xB6" "ffel", kBuckets}, {"loffel", kBuckets}, {"loeffel", kBuckets}, {"schaufel", kBuckets}, {"cuchar", kBuckets},
    {" balde ", kBuckets}, {" benna ", kBuckets}, {"lyzk", kBuckets}, {"lyzic", kBuckets}, {"\xC5\x82y\xC5\xBCk", kBuckets}, {"lopat", kBuckets}, {"skopa ", kBuckets}, {"\xD0\xBA\xD0\xBE\xD0\xB2\xD1\x88", kBuckets}};
constexpr Word kWhichBucket[] = {
    {"rock", kRockBuckets}, {"skelet", kRockBuckets}, {"sieve", kRockBuckets}, {"riddle", kRockBuckets}, {"screen", kRockBuckets}, {"sorting", kRockBuckets}, {" roche", kRockBuckets}, {"stein", kRockBuckets},
    {"grading", kGradeBuckets}, {"grade", kGradeBuckets}, {"planing", kGradeBuckets}, {"ditch", kGradeBuckets}, {"finish", kGradeBuckets}, {"clean", kGradeBuckets}, {"nivel", kGradeBuckets}, {"curage", kGradeBuckets},
    {"slope", kGradeBuckets}, {"svah", kGradeBuckets}, {"planier", kGradeBuckets}, {"b\xC3\xB6schung", kGradeBuckets},
    {" dig", kDigBuckets}, {"trench", kDigBuckets}, {"tranch", kDigBuckets}, {"terrass", kDigBuckets}, {" cable ", kDigBuckets}, {" tooth ", kDigBuckets}, {"tief", kDigBuckets}, {"excavator bucket", kDigBuckets}};
constexpr Word kBigParts[] = {                           // what a loader carries about: more telling than any tool's word in it
    {"tiltrotator", kCouplers}, {"rototilt", kCouplers}, {"powertilt", kCouplers}, {" coupler ", kCouplers}, {"schnellwechsler", kCouplers}, {"attache rapide", kCouplers},
    {" sleeper ", kRail}, {"track panel", kRail}, {" rail ", kRail}, {" railbed ", kRail},
    {" pipe bridge ", kPlantParts}, {"bridge", kBridges}, {"br\xC3\xBC" "cke", kBridges}, {" ramp ", kBridges}, {" ramps ", kBridges},
    {" roof ", kHouseParts}, {" door ", kHouseParts}, {" planter ", kHouseParts},
    {"culvert", kDrains}, {" pipe ", kDrains}, {" drain ", kDrains}, {"manhole", kDrains}, {"inspection chamber", kDrains}, {"catch basin", kDrains}, {" tuyau ", kDrains}, {" rohr ", kDrains},
    {"container", kBodies}, {"flatrack", kBodies}, {"tipper body", kBodies}, {"truck body", kBodies}, {"hooklift", kBodies}, {" skip ", kBodies}, {" benne ", kBodies}, {" mulde ", kBodies}, {"flatbed", kBodies}};
constexpr Word kKits[] = {{" precast ", kConcrete}, {" concretes ", kConcrete}, {" city ", kHouseParts}, {" factory ", kPlantParts}};      // in the mod's name: sets of parts to build with
constexpr Word kTools[] = {
    {"mulch", kTreeTools}, {" tree ", kTreeTools}, {" log ", kTreeTools}, {"timber", kTreeTools}, {"feller", kTreeTools}, {"harvester", kTreeTools}, {" stump ", kTreeTools},
    {" claw", kGrapples}, {" grab", kGrapples}, {"grapple", kGrapples}, {"clamshell", kGrapples}, {" thumb ", kGrapples}, {"griffe", kGrapples}, {" pince", kGrapples}, {"greifer", kGrapples}, {" garra", kGrapples}, {"chwytak", kGrapples},
    {"\xD0\xB7\xD0\xB0\xD1\x85\xD0\xB2\xD0\xB0\xD1\x82", kGrapples}, {" klo ", kGrapples},
    {"broom", kSweepers}, {"sweeper", kSweepers}, {" brush", kSweepers}, {" mower ", kSweepers}, {"blower", kSweepers}, {" besen ", kSweepers}, {"kehr", kSweepers}, {" balai", kSweepers},
    {"breaker", kBreakers}, {"hammer", kBreakers}, {" drill", kBreakers}, {" auger", kBreakers}, {" shear", kBreakers}, {"pulveri", kBreakers}, {"crusher", kBreakers}, {" cutter", kBreakers}, {" saw ", kBreakers}, {" planer ", kBreakers},
    {"marteau", kBreakers}, {"martillo", kBreakers}, {"martello", kBreakers}, {"bohrer", kBreakers}, {" mlot ", kBreakers}, {"\xD0\xBC\xD0\xBE\xD0\xBB\xD0\xBE\xD1\x82", kBreakers},
    {"ripper", kRippers}, {"scarif", kRippers}, {" rake", kRippers}, {" harrow ", kRippers}, {" tiller ", kRippers}, {"rei\xC3\x9Fzahn", kRippers}, {"\xD1\x80\xD1\x8B\xD1\x85\xD0\xBB", kRippers},
    {"blade", kBlades}, {" plow", kBlades}, {"snowplow", kBlades}, {"plough", kBlades}, {" pusher ", kBlades}, {"dozer", kBlades}, {"grading beam", kBlades}, {"autolevel", kBlades}, {"leveller", kBlades}, {"leveler", kBlades},
    {" schild ", kBlades}, {" lame ", kBlades}, {" hoja ", kBlades}, {" pflug ", kBlades}, {"schneepflug", kBlades}, {"lemiesz", kBlades}, {"\xD0\xBE\xD1\x82\xD0\xB2\xD0\xB0\xD0\xBB", kBlades},
    {"compact", kPlates}, {" roller ", kPlates}, {"vibrating plate", kPlates}, {" walze ", kPlates}, {"rouleau", kPlates},
    {" fork", kLifting}, {" gabel", kLifting}, {"fourche", kLifting}, {"horquilla", kLifting}, {" forche", kLifting}, {" gaffl", kLifting}, {" widly ", kLifting}, {"\xD0\xB2\xD0\xB8\xD0\xBB\xD1\x8B", kLifting},
    {" jib ", kLifting}, {" crane", kLifting}, {" hoist ", kLifting}, {"lifting", kLifting}, {" tow handle", kLifting}, {"tow handle", kLifting}, {" lift hook ", kLifting}, {" crochet ", kLifting},
    {" block ", kConcrete}, {"brytblock", kConcrete}, {"concrete", kConcrete}, {" beton", kConcrete}, {" slab ", kConcrete},
    {" house ", kHouseParts}, {"warehouse", kHouseParts}, {" building ", kHouseParts}, {" shelter ", kHouseParts}, {" garage ", kHouseParts}, {" hangar ", kHouseParts}, {" shed ", kHouseParts}, {" wall ", kHouseParts}, {" fence ", kHouseParts}, {" office ", kHouseParts},
    {" hook ", kLifting}};
// ---- trailers
constexpr Word kTows[] = {
    {"crusher", kCrushers}, {"screener", kCrushers}, {"trommel", kCrushers}, {" plant ", kCrushers}, {"compact", kRollers}, {" roller ", kRollers}, {" walze ", kRollers},
    {"feeder", kConveyors}, {"conveyor", kConveyors}, {"stacker", kConveyors}, {" rail ", kRail}, {" railway ", kRail},
    {" office ", kLiving}, {" living ", kLiving}, {"caravan", kLiving}, {"camper", kLiving}, {"toilet", kLiving}, {" cabin ", kLiving}, {"wohnwagen", kLiving}, {"mobile home", kLiving}, {"tiny house", kLiving},
    {" tank ", kTankTrailers}, {"tanker", kTankTrailers}, {" fuel ", kTankTrailers}, {" water ", kTankTrailers}, {"bowser", kTankTrailers}, {"cistern", kTankTrailers}, {"citerne", kTankTrailers},
    {" pole ", kLogTrailers}, {" log ", kLogTrailers}, {" logging ", kLogTrailers}, {"timber", kLogTrailers}, {" bale ", kLogTrailers},
    {"dump", kDumpTrailers}, {"tipp", kDumpTrailers}, {"kipper", kDumpTrailers}, {" benne ", kDumpTrailers}, {"live bottom", kDumpTrailers}, {" pup ", kDumpTrailers},
    {"lowboy", kDeckTrailers}, {"low loader", kDeckTrailers}, {"lowloader", kDeckTrailers}, {"flatbed", kDeckTrailers}, {" deck ", kDeckTrailers}, {"gooseneck", kDeckTrailers}, {"tieflader", kDeckTrailers}, {"porte engin", kDeckTrailers}, {" float ", kDeckTrailers},
    {" dolly ", kDollies}, {" jeep ", kDollies}, {" booster ", kDollies}};

std::string spaced(const std::string& s) {               // " cat 988 rock bucket "
    std::string o = " ";
    for (unsigned char c : s) {
        const unsigned char lead = o.size() > 1 ? (unsigned char)o.back() : 0;         // capitals of two bytes: accents and Cyrillic
        if (c >= 'A' && c <= 'Z') c += 32;
        else if (lead == 0xC3 && c >= 0x80 && c <= 0x9E && c != 0x97) c += 32;
        else if (lead == 0xD0 && c >= 0x90 && c <= 0x9F) c += 32;
        else if (lead == 0xD0 && c >= 0xA0 && c <= 0xAF) { o.back() = (char)0xD1; c -= 32; }
        const bool keep = c >= 128 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z');
        if (keep) o += (char)c; else if (o.back() != ' ') o += ' ';
    }
    if (o.back() != ' ') o += ' ';
    return o;
}
template <size_t N> int by_word(const Word (&w)[N], const std::string& t) {
    for (const Word& k : w) if (t.find(k.text) != std::string::npos) return k.type;
    return -1;
}
int by_build(const Parts& p) {
    const auto has = [&](const char* t) { return p.tables.contains(t); };
    const auto body = [&](std::initializer_list<const char*> words) {
        return std::any_of(p.bodies.begin(), p.bodies.end(), [&](const std::string& b) { return std::any_of(words.begin(), words.end(), [&](const char* w) { return b.find(w) != std::string::npos; }); });
    };
    const bool tracks = has("track_pair"), wheels = has("wheels") || has("axle"), belt = has("belt");
    if (body({"dipper"})) return kShovels;
    if (body({"stick", "balancier"}) && body({"boom", "fleche", "bras"})) return kExcavators;
    if (body({"bowl"}) && body({"apron", "ejector"})) return kGraders;
    if (body({"circle", "moldboard", "saddle"}) && body({"blade", "moldboard"})) return kGraders;
    if (has("shaker")) return kCrushers;
    if (belt && has("jaw") && has("intake")) return kMining;
    if (belt) return kConveyors;
    if (body({"screed"})) return kRoad;
    if (has("exciter")) return kRollers;
    if (wheels && has("steer") && !has("ram") && p.bodies.size() == 2 && body({"rear"}) && body({"front"})) return kRollers;      // two drums and a joint
    if (has("container") || body({"tipper", "benne", "ejector"}) || (wheels && has("ram") && std::find(p.bodies.begin(), p.bodies.end(), "bed") != p.bodies.end())) return kHaulers;
    if (body({"bucket", "godet", "bracket"}) && body({"arm", "boom", "fleche", "front"})) return kLoaders;
    if (tracks && body({"blade", "push_frame", "pushframe"})) return kDozers;
    if (tracks && !wheels && p.bodies.size() <= 1 && !has("ram")) return has("hitch") || has("winch") ? kCars : kBuildings;
    if (wheels && (p.axles > 2 || has("bogie") || (!p.bodies.empty() && p.bodies[0] == "tractor"))) return kTrucks;
    if (wheels && p.axles > 0 && has("seat") && p.bodies.size() <= 12) return kCars;
    return -1;
}
bool in_body(const Parts& p, std::initializer_list<const char*> words) {
    return std::any_of(p.bodies.begin(), p.bodies.end(), [&](const std::string& b) { return std::any_of(words.begin(), words.end(), [&](const char* w) { return b.find(w) != std::string::npos; }); });
}
Type attachment(const std::string& name, const std::string& id, const Parts* p, const std::string& mod) {
    const std::string t = name + "|" + id;
    const auto has = [&](const char* table) { return p && p->tables.contains(table); };
    int r = by_word(kBigParts, t);
    if (r == kCouplers || r == kRail) return (Type)r;
    if (has("bucket") || by_word(kBucketWords, t) >= 0) {
        int b = by_word(kWhichBucket, name);             // the shown name knows better than the id
        if (b < 0) b = by_word(kWhichBucket, id);
        return b < 0 ? kBuckets : (Type)b;
    }
    if (r < 0) r = by_word(kKits, mod);
    if (r < 0) r = by_word(kTools, t);
    if (r < 0 && p) {
        if (has("catch") || in_body(*p, {"jaw", "claw"})) r = kGrapples;
        else if (in_body(*p, {"bucket", "bowl"})) { r = by_word(kWhichBucket, t); if (r < 0) r = kBuckets; }
        else if (in_body(*p, {"moldboard", "blade"})) r = kBlades;
        else if (in_body(*p, {"tines", "ripper"})) r = kRippers;
        else if (in_body(*p, {"fork"})) r = kLifting;
        else if (has("container")) r = kBodies;
    }
    if (r < 0) r = by_word(kBigParts, mod);
    if (r < 0) r = by_word(kTools, mod);
    return r < 0 ? kOtherTools : (Type)r;
}
Type trailer(const std::string& t, const Parts* p, const std::string& mod) {
    int r = by_word(kTows, t);
    if (r < 0 && p) {
        if (p->tables.contains("container") || in_body(*p, {"benne", "tub", "bin", "tailgate"})) r = kDumpTrailers;
        else if (in_body(*p, {"ramp", "deck"})) r = kDeckTrailers;
        else if (p->tables.contains("belt") || p->tables.contains("shaker") || p->tables.contains("engine")) r = kTowed;
    }
    if (r < 0) r = by_word(kTows, mod);
    return r < 0 ? kOtherTrailers : (Type)r;
}
}  // namespace

Type type_of(const std::string& id, const std::string& name, int kind, const Parts* parts, const std::string& mod) {
    if (id == "forward_station") return kStation;
    if (kind == 3) return kPipes;
    if (kind == 1) return attachment(spaced(name), spaced(id), parts, spaced(mod));
    const std::string t = spaced(name) + "|" + spaced(id);
    if (kind == 2) return trailer(t, parts, spaced(mod));
    int r = by_word(kSure, t);
    if (r < 0 && parts) r = by_build(*parts);
    if (r < 0) r = by_word(kMaybe, t);
    if (r < 0) r = by_word(kSure, spaced(mod));
    return r < 0 ? kOther : (Type)r;
}

Layout lay_out(const std::vector<int>& group, const std::vector<int>& folded, int columns, float card, float heading) {
    Layout o;
    o.spots.resize(group.size());
    int column = 0;
    for (int g = 0; g < (int)folded.size(); g++) {
        const int n = (int)std::count(group.begin(), group.end(), g);
        if (!n && !folded[g]) continue;
        if (heading > 0) {
            if (column) { column = 0; o.height += card; }
            o.headings.push_back({g, n + folded[g], o.height, n == 0});
            o.height += heading;
        }
        for (size_t i = 0; n && i < group.size(); i++) {
            if (group[i] != g) continue;
            if (o.first < 0) o.first = (int)i;
            o.spots[i] = {column, o.height};
            if (++column == columns) { column = 0; o.height += card; }
        }
    }
    if (column) o.height += card;
    return o;
}
}  // namespace vs
