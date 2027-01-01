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
        "DUMP TRAILERS", "LOWBOYS AND FLATBEDS", "TANK TRAILERS", "LOG AND BALE TRAILERS", "DOLLIES", "OFFICES AND LIVING", "TOWED MACHINES", "OTHER TRAILERS", "AIRCRAFT"};
    static_assert(std::size(n) == kTypes);
    return t >= 0 && t < kTypes ? n[t] : "OTHER";
}

int in_order(int i) { return i < kOther ? i : i < kTypes - 1 ? i + 1 : kOther; }
std::vector<int> choices(int kind) {
    std::vector<int> r;
    for (int i = 0; i < kTypes; i++) {
        const int t = in_order(i);
        const bool machine = (t < kTrailers || t == kBuildings || t == kOther || t == kAircraft || t == kRail), tool = t >= kDigBuckets && t <= kOtherTools,
                   tow = (t >= kDumpTrailers && t <= kOtherTrailers) || t == kCrushers || t == kRollers || t == kGraders || t == kConveyors || t == kRail;
        if (kind == 0 ? machine : kind == 1 ? tool : kind == 2 && tow) r.push_back(t);
    }
    return r;
}
int type_named(const std::string& name, int kind) {
    for (int t : choices(kind)) if (name == type_name(t)) return t;
    return -1;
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
// ---- What a vehicle is (DESIGN.md, "How a vehicle is sorted"). Every hint gives its type some points: words and model numbers in the name, less for those in the
// id and still less for the mod's name, and how the thing is built. The type with the most points wins, so no single word decides against all else.
struct Word { const char* text; Type type; int points; };
// A space is the edge of a word: " ram " is a whole word, " trench" its beginning, "crusher" may stand anywhere. Accents are gone by then: o for the German o umlaut
constexpr Word kWords[] = {
    // what leaves no doubt, whatever else the name says
    {" low loader ", kTrucks, 14}, {"lowloader", kTrucks, 14}, {"lowboy", kTrucks, 14}, {" lowbed ", kTrucks, 14}, {" prime mover ", kTrucks, 14}, {"hooklift", kTrucks, 9}, {" heavy haul ", kTrucks, 12}, {" heavy hauler ", kTrucks, 14}, {" road train ", kTrucks, 8},
    {"bucket wheel", kMining, 16}, {"schaufelradbagger", kMining, 16}, {" bagger 288 ", kMining, 16}, {" bagger288 ", kMining, 16}, {" bagger 293 ", kMining, 16}, {"takraf", kMining, 12}, {" reach stacker ", kCranes, 16}, {" side boom ", kCranes, 12}, {" pipelayer ", kCranes, 12},
    {" loading ramp ", kBuildings, 16}, {" loader ramp ", kBuildings, 16}, {" ramp ", kBuildings, 9}, {" ramps ", kBuildings, 6}, {" bridge ", kBuildings, 12}, {" rw place ", kBuildings, 12}, {" building ", kBuildings, 10}, {" buildings ", kBuildings, 10}, {" portable ", kBuildings, 6},
    {" barn ", kBuildings, 8}, {" shed ", kBuildings, 8}, {" garage ", kBuildings, 8}, {" hangar ", kBuildings, 8}, {" house ", kBuildings, 8}, {" warehouse ", kBuildings, 8}, {" cabin ", kBuildings, 8}, {" office ", kBuildings, 8}, {" tent ", kBuildings, 8}, {" toilet ", kBuildings, 8}, {" barrier ", kBuildings, 8}, {" fence ", kBuildings, 8},
    {" car wash ", kBuildings, 16}, {" light tower ", kBuildings, 12}, {" generator ", kBuildings, 7}, {" fuel station ", kBuildings, 12},
    {"locomotive", kRail, 20}, {"lokomotiv", kRail, 20}, {" ore car ", kRail, 20}, {" orecar", kRail, 20}, {"railcar", kRail, 20}, {" rail car ", kRail, 20}, {" train ", kRail, 9}, {" tram ", kRail, 12}, {" wagon ", kRail, 9}, {" waggon ", kRail, 9}, {" rail ", kRail, 4},
    {"helicopter", kAircraft, 20}, {" little bird ", kAircraft, 16}, {"hubschrauber", kAircraft, 20}, {"skycrane", kAircraft, 20}, {" chopper ", kAircraft, 12}, {" drone ", kAircraft, 12}, {" quadcopter ", kAircraft, 16}, {"airplane", kAircraft, 16}, {"aircraft", kAircraft, 16}, {" plane ", kAircraft, 10}, {"вертолет", kAircraft, 20},
    // digging
    {"excavat", kExcavators, 10}, {" digger", kExcavators, 9}, {"backhoe", kExcavators, 11}, {"demolition robot", kExcavators, 12}, {" uds ", kExcavators, 16}, {" long reach ", kExcavators, 6}, {" material handler ", kExcavators, 9}, {"bagger ", kExcavators, 7}, {" pelle ", kExcavators, 8}, {"pelleteuse", kExcavators, 10}, {"excavad", kExcavators, 10}, {"escavad", kExcavators, 10},
    {"escavator", kExcavators, 10}, {"koparka", kExcavators, 10}, {"rypadlo", kExcavators, 10}, {" bagr ", kExcavators, 9}, {"gravmaskin", kExcavators, 10}, {"graafmachine", kExcavators, 10}, {"экскаватор", kExcavators, 10}, {"екскаватор", kExcavators, 10}, {"挖掘机", kExcavators, 10}, {"挖机", kExcavators, 10}, {" sennebogen ", kExcavators, 4},
    {"dragline", kShovels, 14}, {" peabody ", kShovels, 9}, {" marion ", kShovels, 9}, {" bucyrus ", kShovels, 6}, {" rope shovel ", kShovels, 14}, {" face shovel ", kShovels, 14}, {" front shovel ", kShovels, 14}, {" mining shovel ", kShovels, 14}, {" shovel ", kShovels, 9}, {"seilbagger", kShovels, 14}, {"hochloffel", kShovels, 12}, {"драглайн", kShovels, 14},
    {"loader", kLoaders, 8}, {" skid steer ", kLoaders, 11}, {"skidsteer", kLoaders, 11}, {"radlader", kLoaders, 10}, {"laderaupe", kLoaders, 14}, {"chargeur", kLoaders, 9}, {"chargeuse", kLoaders, 9}, {"cargador", kLoaders, 9}, {"carregadeira", kLoaders, 10}, {" pala ", kLoaders, 7}, {"ladowarka", kLoaders, 10}, {"nakladac", kLoaders, 9}, {"hjullastare", kLoaders, 10}, {"погрузчик", kLoaders, 10}, {"装载机", kLoaders, 10}, {" claas torion ", kLoaders, 9},
    {"dozer", kDozers, 9}, {"planierraupe", kDozers, 11}, {"raupe ", kDozers, 6}, {" topadora", kDozers, 10}, {"spychacz", kDozers, 10}, {"spycharka", kDozers, 10}, {" ruspa ", kDozers, 9}, {"schaktmaskin", kDozers, 10}, {"бульдозер", kDozers, 10}, {"推土机", kDozers, 10},
    {"grader ", kGraders, 11}, {" graders ", kGraders, 11}, {"scraper", kGraders, 11}, {"niveleuse", kGraders, 11}, {"motoniveladora", kGraders, 11}, {"rowniarka", kGraders, 11}, {" grejdr", kGraders, 11}, {"vaghyvel", kGraders, 11}, {"грейдер", kGraders, 11}, {"скрепер", kGraders, 11}, {"平地机", kGraders, 11},
    // hauling
    {" dump ", kHaulers, 7}, {"dumper", kHaulers, 9}, {"dumptruck", kHaulers, 9}, {"tipper", kHaulers, 9}, {" tipping ", kHaulers, 7}, {"kipper", kHaulers, 9}, {" mining truck ", kHaulers, 10}, {" haul truck ", kHaulers, 10}, {" rock truck ", kHaulers, 9}, {" quarry truck ", kHaulers, 9}, {" hauler", kHaulers, 6}, {" haul ", kHaulers, 3}, {"tombereau", kHaulers, 10},
    {" benne", kHaulers, 7}, {" cacamba", kHaulers, 10}, {"volquete", kHaulers, 10}, {" volqueta", kHaulers, 10}, {"basculante", kHaulers, 9}, {"wywrotka", kHaulers, 10}, {"sklapec", kHaulers, 10}, {"самосвал", kHaulers, 11}, {"自卸", kHaulers, 10}, {" belaz", kHaulers, 7}, {"белаз", kHaulers, 7},
    {" truck ", kTrucks, 3}, {" semi ", kTrucks, 4}, {" lorry ", kTrucks, 5}, {" lkw ", kTrucks, 5}, {" camion ", kTrucks, 4}, {" caminhao ", kTrucks, 4}, {" ciezarowka ", kTrucks, 5}, {" lastbil ", kTrucks, 5}, {"грузовик", kTrucks, 5}, {" tractor ", kTrucks, 4}, {"traktor", kTrucks, 6}, {" tracteur ", kTrucks, 5}, {" ciagnik ", kTrucks, 6}, {"трактор", kTrucks, 6}, {"тягач", kTrucks, 7},
    {" sattel", kTrucks, 6}, {" snow plow ", kTrucks, 5}, {" snowplow ", kTrucks, 5}, {" winter ", kTrucks, 5}, {" tow truck ", kTrucks, 9}, {" wrecker ", kTrucks, 9}, {" fuel truck ", kTrucks, 9}, {" water truck ", kTrucks, 9}, {" fire truck ", kTrucks, 9}, {" service truck ", kTrucks, 9}, {" concrete mixer ", kTrucks, 9}, {" cement mixer ", kTrucks, 9}, {" mixer truck ", kTrucks, 10}, {" flatbed ", kTrucks, 3},
    {" kenworth ", kTrucks, 5}, {" peterbilt ", kTrucks, 5}, {" freightliner ", kTrucks, 5}, {" mack ", kTrucks, 5}, {" western star ", kTrucks, 5}, {" scania ", kTrucks, 5}, {" iveco ", kTrucks, 5}, {" daf ", kTrucks, 5}, {" man tg", kTrucks, 5}, {" actros ", kTrucks, 5}, {" arocs ", kTrucks, 5}, {" unimog ", kTrucks, 5}, {" tatra ", kTrucks, 5}, {" oshkosh ", kTrucks, 5}, {" ural ", kTrucks, 5},
    {" maz ", kTrucks, 4}, {" kamaz ", kTrucks, 5}, {"камаз", kTrucks, 5}, {" kraz ", kTrucks, 5}, {" volvo fh", kTrucks, 5}, {" volvo vnl", kTrucks, 5}, {" volvo fmx", kTrucks, 5},
    {" fendt ", kTrucks, 6}, {" case ih ", kTrucks, 7}, {" mercedes ", kTrucks, 4}, {" axor ", kTrucks, 5}, {" massey ferguson ", kTrucks, 6}, {" steiger ", kTrucks, 6}, {" kirovets ", kTrucks, 6}, {"кировец", kTrucks, 6}, {" valtra ", kTrucks, 6}, {" deutz ", kTrucks, 5}, {" zetor ", kTrucks, 6}, {" ursus ", kTrucks, 6}, {" new holland ", kTrucks, 3},
    // roads
    {" roller ", kRollers, 10}, {" rollers ", kRollers, 10}, {" roadroller", kRollers, 11}, {"compactor", kRollers, 11}, {"compacteur", kRollers, 11}, {"compactador", kRollers, 11}, {"walze", kRollers, 11}, {" tandem ", kRollers, 4}, {"padfoot", kRollers, 11}, {"sheepsfoot", kRollers, 11}, {" rouleau", kRollers, 11}, {"rodillo", kRollers, 11}, {" rullo", kRollers, 11}, {" walec", kRollers, 11},
    {" каток", kRollers, 11}, {"压路机", kRollers, 11}, {" bomag ", kRollers, 5}, {" hamm ", kRollers, 5}, {" dynapac ", kRollers, 5},
    {" paver ", kRoad, 13}, {" pavers ", kRoad, 13}, {" paving machine ", kRoad, 13}, {"finisseur", kRoad, 13}, {"strassenfertiger", kRoad, 13}, {"асфальтоукладчик", kRoad, 13}, {"striper", kRoad, 12}, {" line paint", kRoad, 12}, {"reclaimer", kRoad, 11}, {" spreader ", kRoad, 9}, {" cold planer ", kRoad, 13}, {" milling machine ", kRoad, 12}, {" road mill", kRoad, 13}, {"kaltfrase", kRoad, 13},
    {"trencher", kRoad, 11}, {" drainage ", kRoad, 9}, {" rail setter ", kRoad, 16}, {"roadbuilder", kRoad, 11}, {" road builder ", kRoad, 11}, {" asphalt", kRoad, 7}, {" vogele ", kRoad, 6}, {" wirtgen ", kRoad, 6}, {" vermeer ", kRoad, 4}, {" slipform", kRoad, 12},
    // rock
    {"crusher", kCrushers, 12}, {" crush", kCrushers, 11}, {" separator ", kCrushers, 7}, {"screener", kCrushers, 11}, {" screening ", kCrushers, 11}, {"trommel", kCrushers, 11}, {" plant ", kCrushers, 9}, {" power unit ", kCrushers, 9}, {" wash plant ", kCrushers, 12}, {"brecher ", kCrushers, 11}, {"siebanlage", kCrushers, 11}, {"concasseur", kCrushers, 12}, {"cribleu", kCrushers, 11}, {"trituradora", kCrushers, 12},
    {" britador", kCrushers, 12}, {"frantoio", kCrushers, 12}, {"kruszarka", kCrushers, 12}, {" drtic", kCrushers, 12}, {"дробилка", kCrushers, 12}, {" shredder ", kCrushers, 13},
    {"conveyor", kConveyors, 12}, {"stacker", kConveyors, 12}, {"telebelt", kConveyors, 14}, {"feeder", kConveyors, 7}, {"forderband", kConveyors, 12}, {"convoyeur", kConveyors, 12}, {"конвейер", kConveyors, 12},
    {" roadheader ", kMining, 16}, {" tbm ", kMining, 16}, {"surface miner", kMining, 16}, {"strip miner", kMining, 16}, {"continuous miner", kMining, 16}, {"tunnel bor", kMining, 16}, {"tunnelbohr", kMining, 16}, {"tunnelier", kMining, 16}, {"tuneladora", kMining, 16}, {"盾构", kMining, 16}, {"kolossar", kMining, 14}, {"mole ", kMining, 12}, {" miner ", kMining, 5}, {" blasthole ", kMining, 14}, {" drill rig ", kMining, 13},
    {" drilling rig ", kMining, 13}, {" rock drill ", kMining, 12}, {" drill ", kMining, 7}, {" dredge", kMining, 10},
    // lifting
    {" crane ", kCranes, 13}, {" cranes ", kCranes, 13}, {"kran ", kCranes, 12}, {" grue ", kCranes, 12}, {" grua ", kCranes, 12}, {" guindaste ", kCranes, 12}, {" zuraw ", kCranes, 12}, {" dzwig ", kCranes, 12}, {" jerab ", kCranes, 12}, {" kraan ", kCranes, 12}, {" кран ", kCranes, 12}, {"起重机", kCranes, 12}, {"telehandler", kCranes, 13}, {"teleskoplader", kCranes, 14}, {" manitou ", kCranes, 6},
    {"forklift", kCranes, 11}, {"gabelstapler", kCranes, 11}, {" boom lift ", kCranes, 11}, {" scissor lift ", kCranes, 11}, {" cherry picker ", kCranes, 11},
    // woods
    {"skidder", kForestry, 13}, {" tree ", kForestry, 10}, {" timber", kForestry, 9}, {"mulcher", kForestry, 11}, {"harvester", kForestry, 11}, {" forwarder", kForestry, 13}, {" feller", kForestry, 12}, {" log loader ", kForestry, 14}, {" logging ", kForestry, 6}, {" log truck ", kForestry, 9}, {" wood chipper ", kForestry, 12}, {" ponsse ", kForestry, 7}, {" stump ", kForestry, 8},
    // small and fast
    {"dirtbike", kCars, 12}, {" dirt bike ", kCars, 12}, {"motorcycle", kCars, 12}, {"motorbike", kCars, 12}, {" motorrad ", kCars, 12}, {" moto ", kCars, 9}, {" bike ", kCars, 7}, {" buggy ", kCars, 10}, {" late model ", kCars, 12}, {" mobility scooter ", kCars, 12}, {" scooter ", kCars, 5}, {" rock bouncer ", kCars, 12}, {"snowmobile", kCars, 12}, {" sled ", kCars, 6}, {" groomer", kCars, 8}, {" snowcat ", kCars, 9}, {"bandvagn", kCars, 12}, {" rc car ", kCars, 14}, {" utv ", kCars, 12}, {" atv", kCars, 11},
    {" sxs ", kCars, 12}, {" side by side ", kCars, 9}, {"trike", kCars, 12}, {" quad ", kCars, 9}, {" dirtball ", kCars, 12}, {" skate", kCars, 12}, {" snowboard ", kCars, 12}, {" skis ", kCars, 12}, {" pickup", kCars, 9}, {" pick up ", kCars, 9}, {" monster truck ", kCars, 14}, {" jeep ", kCars, 9}, {" suv ", kCars, 9}, {" car ", kCars, 6}, {" rally ", kCars, 9}, {" wrc ", kCars, 11},
    {" off road", kCars, 5}, {" offroad", kCars, 5}, {" 4x4 ", kCars, 2}, {" spider ", kCars, 3}, {" battle tank ", kCars, 12}, {" heavy tank ", kCars, 12}, {" panzer ", kCars, 12}, {" boat ", kCars, 9}, {" hovercraft ", kCars, 11}, {" bus ", kCars, 8}, {" van ", kCars, 7},
    {" duramax ", kCars, 9}, {" cummins ", kCars, 5}, {" silverado ", kCars, 9}, {" sierra ", kCars, 9}, {" denali ", kCars, 7}, {" dodge ", kCars, 7}, {" ford ", kCars, 4}, {" chevy ", kCars, 6}, {" chevrolet ", kCars, 6}, {" gmc ", kCars, 5}, {" toyota ", kCars, 7}, {" hilux ", kCars, 9}, {" tacoma ", kCars, 9}, {" nissan ", kCars, 7}, {" land rover ", kCars, 9}, {" bronco ", kCars, 8},
    {" wrangler ", kCars, 9}, {" willys ", kCars, 9}, {" hummer ", kCars, 9}, {" humvee ", kCars, 9}, {" subaru ", kCars, 8}, {" challenger srt ", kCars, 9}, {" mustang ", kCars, 8}, {" lada ", kCars, 8}, {" uaz ", kCars, 7}, {" can am ", kCars, 9}, {" maverick ", kCars, 7}, {" polaris ", kCars, 9}, {" ktm ", kCars, 9}, {" yamaha ", kCars, 7}, {" cfmoto ", kCars, 9},
};
// ---- model numbers of the makers. With the maker's name a bare number counts too: "CAT 320", "Deere 850"
enum Maker { mAny, mCat, mKomatsu, mVolvo, mLiebherr, mHitachi, mDeere, mJcb, mBobcat, mKubota, mCase, mPeterbilt, mFord, mRam, mHamm, mBomag, mWirtgen };
constexpr struct { const char* word; Maker maker; } kMakers[] = {{" cat ", mCat}, {" caterpillar ", mCat}, {" kat ", mCat}, {" komatsu ", mKomatsu}, {" volvo ", mVolvo}, {" ovlov ", mVolvo}, {" liebherr ", mLiebherr}, {" hitachi ", mHitachi}, {" deere ", mDeere}, {" jd ", mDeere},
    {" jcb ", mJcb}, {" bobcat ", mBobcat}, {" kubota ", mKubota}, {" case ", mCase}, {" peterbilt ", mPeterbilt}, {" ford ", mFord}, {" ram ", mRam}, {" dodge ", mRam}, {" hamm ", mHamm}, {" bomag ", mBomag}, {" wirtgen ", mWirtgen}};
struct Model { Maker maker; const char* letters; int from, to; Type type; };          // letters: before the number, "" for a bare one. The first that fits counts
constexpr Model kModels[] = {
    {mCat, "d", 250, 400, kHaulers}, {mAny, "d", 3, 12, kDozers}, {mCat, "", 300, 399, kExcavators}, {mCat, "m", 312, 325, kExcavators}, {mCat, "", 5000, 5230, kShovels}, {mCat, "", 6015, 6120, kShovels}, {mCat, "", 7000, 8999, kShovels},
    {mCat, "", 12, 24, kGraders}, {mCat, "", 120, 163, kGraders}, {mCat, "", 216, 299, kLoaders}, {mCat, "", 414, 450, kExcavators}, {mCat, "", 518, 559, kForestry}, {mCat, "", 611, 660, kGraders}, {mCat, "", 725, 745, kHaulers}, {mCat, "", 768, 799, kHaulers},
    {mCat, "", 815, 816, kRollers}, {mCat, "", 825, 826, kRollers}, {mCat, "", 836, 836, kRollers}, {mCat, "", 814, 854, kDozers}, {mCat, "", 901, 999, kLoaders}, {mCat, "cs", 1, 99, kRollers}, {mCat, "cp", 1, 99, kRollers}, {mCat, "cb", 1, 99, kRollers}, {mCat, "ap", 100, 1200, kRoad}, {mCat, "pm", 100, 900, kRoad}, {mCat, "th", 200, 1300, kCranes},
    {mAny, "pc", 7, 8000, kExcavators}, {mKomatsu, "pw", 90, 250, kExcavators}, {mKomatsu, "d", 20, 600, kDozers}, {mKomatsu, "wa", 10, 1300, kLoaders}, {mKomatsu, "hd", 200, 1500, kHaulers}, {mKomatsu, "hm", 200, 500, kHaulers}, {mKomatsu, "gd", 500, 1000, kGraders}, {mAny, "rg", 100, 200, kGraders}, {mKomatsu, "br", 100, 600, kCrushers}, {mKomatsu, "", 685, 990, kHaulers},
    {mAny, "ec", 13, 980, kExcavators}, {mAny, "ecr", 15, 360, kExcavators}, {mAny, "ew", 60, 250, kExcavators}, {mAny, "ewr", 100, 250, kExcavators}, {mVolvo, "l", 20, 350, kLoaders}, {mVolvo, "a", 20, 300, kHaulers}, {mVolvo, "r", 60, 110, kHaulers}, {mVolvo, "g", 700, 990, kGraders}, {mVolvo, "sd", 20, 250, kRollers}, {mVolvo, "dd", 20, 250, kRollers}, {mVolvo, "", 50, 350, kLoaders},
    {mLiebherr, "ltm", 1000, 12000, kCranes}, {mLiebherr, "ltr", 1000, 2000, kCranes}, {mLiebherr, "lr", 1000, 14000, kCranes}, {mLiebherr, "lr", 600, 660, kLoaders}, {mLiebherr, "pr", 700, 780, kDozers}, {mLiebherr, "ta", 200, 300, kHaulers}, {mLiebherr, "t", 230, 290, kHaulers}, {mLiebherr, "l", 500, 590, kLoaders},
    {mLiebherr, "r", 900, 9999, kExcavators}, {mLiebherr, "a", 900, 960, kExcavators}, {mLiebherr, "lh", 16, 200, kExcavators}, {mLiebherr, "hs", 800, 9000, kCranes}, {mLiebherr, "mk", 60, 200, kCranes},
    {mAny, "zx", 8, 900, kExcavators}, {mHitachi, "ex", 8, 8000, kExcavators}, {mHitachi, "", 55, 900, kExcavators}, {mHitachi, "zw", 20, 550, kLoaders}, {mHitachi, "eh", 600, 5000, kHaulers},
    {mDeere, "", 310, 310, kExcavators}, {mDeere, "", 440, 440, kForestry}, {mDeere, "", 540, 540, kForestry}, {mDeere, "", 640, 640, kForestry}, {mDeere, "", 648, 648, kForestry}, {mDeere, "", 740, 740, kForestry}, {mDeere, "", 748, 748, kForestry}, {mDeere, "", 848, 848, kForestry}, {mDeere, "", 948, 948, kForestry},
    {mDeere, "", 450, 450, kDozers}, {mDeere, "", 550, 550, kDozers}, {mDeere, "", 650, 650, kDozers}, {mDeere, "", 700, 700, kDozers}, {mDeere, "", 750, 750, kDozers}, {mDeere, "", 850, 850, kDozers}, {mDeere, "", 950, 950, kDozers}, {mDeere, "", 1050, 1050, kDozers},
    {mDeere, "", 620, 622, kGraders}, {mDeere, "", 670, 672, kGraders}, {mDeere, "", 770, 772, kGraders}, {mDeere, "", 870, 872, kGraders}, {mDeere, "", 317, 333, kLoaders}, {mDeere, "", 344, 344, kLoaders}, {mDeere, "", 444, 444, kLoaders}, {mDeere, "", 524, 544, kLoaders}, {mDeere, "", 624, 644, kLoaders}, {mDeere, "", 724, 744, kLoaders}, {mDeere, "", 824, 844, kLoaders}, {mDeere, "", 944, 944, kLoaders},
    {mDeere, "", 5, 9, kTrucks}, {mDeere, "", 17, 900, kExcavators}, {mDeere, "", 4000, 9700, kTrucks},
    {mJcb, "js", 10, 500, kExcavators}, {mJcb, "", 3, 5, kExcavators}, {mJcb, "", 403, 457, kLoaders}, {mJcb, "", 505, 560, kCranes}, {mJcb, "", 8000, 8100, kExcavators}, {mJcb, "", 14, 400, kExcavators},
    {mBobcat, "e", 8, 170, kExcavators}, {mBobcat, "s", 60, 900, kLoaders}, {mBobcat, "t", 60, 900, kLoaders}, {mBobcat, "l", 20, 100, kLoaders}, {mBobcat, "", 400, 900, kLoaders},
    {mKubota, "kx", 8, 200, kExcavators}, {mKubota, "u", 8, 60, kExcavators}, {mKubota, "svl", 60, 120, kLoaders}, {mKubota, "ssv", 60, 80, kLoaders}, {mKubota, "scl", 500, 1500, kLoaders}, {mKubota, "r", 60, 700, kLoaders},
    {mAny, "cx", 75, 800, kExcavators}, {mCase, "", 570, 595, kExcavators}, {mCase, "sv", 100, 400, kLoaders}, {mCase, "tv", 300, 700, kLoaders}, {mCase, "", 521, 1221, kLoaders},
    {mFord, "f", 100, 550, kCars}, {mRam, "", 1500, 5500, kCars}, {mHamm, "", 5, 400, kRollers}, {mBomag, "bw", 50, 250, kRollers}, {mWirtgen, "w", 35, 400, kRoad}, {mPeterbilt, "", 281, 589, kTrucks},
};
// bare numbers that are known without a maker: a hint for names such as "LYNX 992", where nothing else says more
constexpr struct { int number; Type type; } kKnown[] = {{950, kLoaders}, {962, kLoaders}, {966, kLoaders}, {972, kLoaders}, {980, kLoaders}, {982, kLoaders}, {988, kLoaders}, {990, kLoaders}, {992, kLoaders}, {993, kLoaders}, {994, kLoaders}, {769, kHaulers}, {770, kHaulers}, {772, kHaulers}, {773, kHaulers}, {775, kHaulers}, {777, kHaulers}, {785, kHaulers}, {789, kHaulers}, {793, kHaulers}, {797, kHaulers},
    {627, kGraders}, {631, kGraders}, {637, kGraders}, {651, kGraders}, {657, kGraders}, {320, kExcavators}, {323, kExcavators}, {325, kExcavators}, {330, kExcavators}, {336, kExcavators}, {345, kExcavators}, {349, kExcavators}, {352, kExcavators}, {374, kExcavators}, {390, kExcavators}, {395, kExcavators}};
constexpr int kModelPoints = 6, kKnownPoints = 2;

// ---- attachments. English first, then what French, German, Spanish, Italian, Polish, Czech, Swedish and Russian mods call it. Here the order decides
struct Kind { const char* text; Type type; };
constexpr Kind kBucketWords[] = {{"bucket", kBuckets}, {"godet", kBuckets}, {"loffel", kBuckets}, {"loeffel", kBuckets}, {"schaufel", kBuckets}, {"cuchar", kBuckets}, {" cazo ", kBuckets}, {" cacamba", kBuckets}, {" balde ", kBuckets}, {" benna ", kBuckets}, {"lyzk", kBuckets}, {"lyzic", kBuckets}, {"lopat", kBuckets}, {"skopa ", kBuckets}, {"ковш", kBuckets}};
constexpr Kind kWhichBucket[] = {
    {" rock ", kRockBuckets}, {" rocks ", kRockBuckets}, {"skelet", kRockBuckets}, {"sieve", kRockBuckets}, {"riddle", kRockBuckets}, {"screen", kRockBuckets}, {"sorting", kRockBuckets}, {" roche", kRockBuckets}, {"stein", kRockBuckets}, {" sieb", kRockBuckets}, {"скальн", kRockBuckets},
    {"grading", kGradeBuckets}, {" grade", kGradeBuckets}, {"planing", kGradeBuckets}, {"ditch", kGradeBuckets}, {"finish", kGradeBuckets}, {"clean", kGradeBuckets}, {"nivel", kGradeBuckets}, {"curage", kGradeBuckets}, {"slope", kGradeBuckets}, {"svah", kGradeBuckets}, {"planier", kGradeBuckets}, {"boschung", kGradeBuckets}, {" mud ", kGradeBuckets}, {"планировоч", kGradeBuckets},
    {" dig", kDigBuckets}, {"trench", kDigBuckets}, {"tranch", kDigBuckets}, {"terrass", kDigBuckets}, {" cable ", kDigBuckets}, {" tooth ", kDigBuckets}, {" toothed ", kDigBuckets}, {" teeth ", kDigBuckets}, {"tief", kDigBuckets}, {"excavator bucket", kDigBuckets}};
constexpr Kind kHandlers[] = {                          // "pipe grapple": what takes hold of the big part, not the part
    {"grapple", kGrapples}, {" grab ", kGrapples}, {" clamp ", kGrapples}, {" tongs ", kGrapples}, {"greifer", kGrapples}, {" lifter ", kLifting}, {" fork", kLifting}, {" hook ", kLifting}, {" pipe layer ", kLifting}, {" pipelayer ", kLifting}, {" spreader ", kLifting}, {" lifting ", kLifting}};
constexpr Kind kBigParts[] = {                          // what a loader carries about: more telling than any tool's word in it
    {"tiltrotator", kCouplers}, {"rototilt", kCouplers}, {"powertilt", kCouplers}, {" coupler ", kCouplers}, {" quick hitch ", kCouplers}, {" tilt hitch ", kCouplers}, {"schnellwechsler", kCouplers}, {"attache rapide", kCouplers}, {"быстросъем", kCouplers},
    {"guard rail", kHouseParts}, {"guardrail", kHouseParts}, {" sleeper ", kRail}, {"track panel", kRail}, {" rail ", kRail}, {" rails ", kRail}, {" railbed ", kRail},
    {" pipe bridge ", kPlantParts}, {"bridge", kBridges}, {"brucke ", kBridges}, {" ramp ", kBridges}, {" ramps ", kBridges},
    {" roof ", kHouseParts}, {" door ", kHouseParts}, {" planter ", kHouseParts},
    {"culvert", kDrains}, {" pipe ", kDrains}, {" pipes ", kDrains}, {" drain ", kDrains}, {" headwall", kDrains}, {"manhole", kDrains}, {"inspection chamber", kDrains}, {"catch basin", kDrains}, {" tuyau", kDrains}, {" rohr ", kDrains}, {" tubo ", kDrains}, {" труба ", kDrains},
    {"container", kBodies}, {"flatrack", kBodies}, {"tipper body", kBodies}, {"truck body", kBodies}, {" dump body ", kBodies}, {"hooklift", kBodies}, {" skip ", kBodies}, {" benne ", kBodies}, {" mulde ", kBodies}, {"flatbed", kBodies}};
constexpr Kind kKits[] = {{" precast ", kConcrete}, {" concretes ", kConcrete}, {" pre moldados ", kConcrete}, {" city ", kHouseParts}, {" factory ", kPlantParts}};      // in the mod's name: sets of parts to build with
constexpr Kind kTools[] = {
    {"mulch", kTreeTools}, {" tree ", kTreeTools}, {" log ", kTreeTools}, {"timber", kTreeTools}, {"feller", kTreeTools}, {"harvester", kTreeTools}, {" stump ", kTreeTools},
    {" claw", kGrapples}, {" grab", kGrapples}, {"grapple", kGrapples}, {"clamshell", kGrapples}, {" clamp ", kGrapples}, {" thumb ", kGrapples}, {"griffe", kGrapples}, {" pince", kGrapples}, {"greifer", kGrapples}, {" garra", kGrapples}, {"chwytak", kGrapples}, {"захват", kGrapples}, {" klo ", kGrapples},
    {"broom", kSweepers}, {"sweeper", kSweepers}, {" brush", kSweepers}, {" mower ", kSweepers}, {"blower", kSweepers}, {" besen ", kSweepers}, {"kehr", kSweepers}, {" balai", kSweepers},
    {"breaker", kBreakers}, {"hammer", kBreakers}, {" drill", kBreakers}, {" auger", kBreakers}, {" shear", kBreakers}, {"pulveri", kBreakers}, {"crusher", kBreakers}, {" cutter", kBreakers}, {" saw ", kBreakers}, {" planer ", kBreakers}, {" trencher ", kBreakers},
    {"marteau", kBreakers}, {"martillo", kBreakers}, {"martello", kBreakers}, {"bohrer", kBreakers}, {" mlot ", kBreakers}, {"молот", kBreakers},
    {"ripper", kRippers}, {"scarif", kRippers}, {" rake", kRippers}, {" harrow ", kRippers}, {" tiller ", kRippers}, {"reisszahn", kRippers}, {"рыхл", kRippers},
    {"blade", kBlades}, {" plow", kBlades}, {"snowplow", kBlades}, {"plough", kBlades}, {" pusher ", kBlades}, {"dozer", kBlades}, {"grading beam", kBlades}, {"autolevel", kBlades}, {"leveller", kBlades}, {"leveler", kBlades},
    {" schild ", kBlades}, {" lame ", kBlades}, {" hoja ", kBlades}, {" pflug ", kBlades}, {"schneepflug", kBlades}, {"lemiesz", kBlades}, {"отвал", kBlades},
    {"compactor", kPlates}, {"compaction", kPlates}, {"compacteur", kPlates}, {" roller ", kPlates}, {"vibrating plate", kPlates}, {" plate ", kPlates}, {" walze ", kPlates}, {"rouleau", kPlates},
    {" fork", kLifting}, {" gabel", kLifting}, {"fourche", kLifting}, {"horquilla", kLifting}, {" forche", kLifting}, {" gaffl", kLifting}, {" widly ", kLifting}, {"вилы", kLifting},
    {" jib ", kLifting}, {" crane", kLifting}, {" hoist ", kLifting}, {" winch ", kLifting}, {" magnet ", kLifting}, {"lifting", kLifting}, {" lifter ", kLifting}, {" spreader bar", kLifting}, {"tow handle", kLifting}, {" lift hook ", kLifting}, {" crochet ", kLifting}, {" snatch block ", kLifting}, {"brytblock", kLifting},
    {" block ", kConcrete}, {" blocks ", kConcrete}, {"concrete", kConcrete}, {" beton", kConcrete}, {" slab ", kConcrete},
    {" house ", kHouseParts}, {"warehouse", kHouseParts}, {" building ", kHouseParts}, {" shelter ", kHouseParts}, {" garage ", kHouseParts}, {" hangar ", kHouseParts}, {" shed ", kHouseParts}, {" wall ", kHouseParts}, {" fence ", kHouseParts}, {" office ", kHouseParts}, {" barrier", kHouseParts}, {" sign ", kHouseParts}, {" props ", kHouseParts},
    {" tank ", kBodies}, {" hook ", kLifting}};
// ---- trailers
constexpr Kind kTows[] = {
    {"crusher", kCrushers}, {"screener", kCrushers}, {"trommel", kCrushers}, {" plant ", kCrushers}, {"compactor", kRollers}, {"compacteur", kRollers}, {" roller ", kRollers}, {" walze ", kRollers}, {"scraper", kGraders},
    {"feeder", kConveyors}, {"conveyor", kConveyors}, {"stacker", kConveyors}, {" rail ", kRail}, {" railway ", kRail},
    {" office ", kLiving}, {" living ", kLiving}, {"caravan", kLiving}, {"camper", kLiving}, {"toilet", kLiving}, {" cabin ", kLiving}, {"wohnwagen", kLiving}, {"mobile home", kLiving}, {"tiny house", kLiving},
    {" tank ", kTankTrailers}, {"tanker", kTankTrailers}, {" fuel ", kTankTrailers}, {" water ", kTankTrailers}, {"bowser", kTankTrailers}, {"cistern", kTankTrailers}, {"citerne", kTankTrailers},
    {" pole ", kLogTrailers}, {" pipe ", kLogTrailers}, {" log ", kLogTrailers}, {" logging ", kLogTrailers}, {"timber", kLogTrailers}, {" bale ", kLogTrailers},
    {"dump", kDumpTrailers}, {"tipp", kDumpTrailers}, {"kipper", kDumpTrailers}, {" benne ", kDumpTrailers}, {"live bottom", kDumpTrailers}, {" walking floor ", kDumpTrailers}, {"halfpipe", kDumpTrailers}, {"half pipe", kDumpTrailers}, {" pup ", kDumpTrailers}, {" grain ", kDumpTrailers}, {"самосвал", kDumpTrailers},
    {"lowboy", kDeckTrailers}, {"lowbed", kDeckTrailers}, {"low loader", kDeckTrailers}, {"lowloader", kDeckTrailers}, {"flatbed", kDeckTrailers}, {" deck ", kDeckTrailers}, {"gooseneck", kDeckTrailers}, {"tieflader", kDeckTrailers}, {"porte engin", kDeckTrailers}, {" float ", kDeckTrailers}, {" equipment ", kDeckTrailers}, {" excavator ", kDeckTrailers}, {" utility ", kDeckTrailers}, {" car hauler ", kDeckTrailers},
    {" dolly ", kDollies}, {" jeep ", kDollies}, {" booster ", kDollies}};

std::string spaced(const std::string& s) {               // " cat 988 rock bucket "
    // the letters C3 80 to C5 BF as plain ones; a space for the signs "times" and "divided by"
    static const char k80[] = "aaaaaaaceeeeiiiidnooooo ouuuuyts" "aaaaaaaceeeeiiiidnooooo ouuuuyty" "aaaaaaccccccccddddeeeeeeeeeegggg" "gggghhhhiiiiiiiiiiiijjkkklllllll" "lllnnnnnnnnnoooooooorrrrrrssssss" "ssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
    static_assert(sizeof k80 == 3 * 64 + 1);
    std::string o = " ";
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = (unsigned char)s[i];
        const unsigned char n = i + 1 < s.size() ? (unsigned char)s[i + 1] : 0;
        if (c >= 'A' && c <= 'Z') c += 32;
        else if (c >= 0xC3 && c <= 0xC5 && n >= 0x80 && n <= 0xBF) {
            i++;
            if (c == 0xC3 && n == 0x9F) o += 's';        // sharp s
            c = (unsigned char)k80[(c - 0xC3) * 64 + n - 0x80];
        } else if ((c == 0xD0 && n >= 0x90 && n <= 0xAF) || (c == 0xD0 && n == 0x81) || (c == 0xD1 && n == 0x91)) {      // Cyrillic capitals, and io as ie
            i++;
            const bool high = c == 0xD0 && n >= 0xA0;
            o += high ? '\xD1' : '\xD0';
            o += n == 0x81 || n == 0x91 && c == 0xD1 ? '\xB5' : (char)(high ? n - 32 : n + 32);
            continue;
        } else if (c == 0xC2 && n >= 0x80 && n <= 0xBF) { i++; c = ' '; }                    // dots and signs
        else if (c == 0xE2 && n == 0x80 && i + 2 < s.size()) { i += 2; c = ' '; }            // dashes and spaces
        const bool keep = c >= 128 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z');
        if (keep) o += (char)c; else if (o.back() != ' ') o += ' ';
    }
    if (o.back() != ' ') o += ' ';
    return o;
}
using Points = float[kTypes];
void by_words(const std::string& t, float share, Points& to) {        // the best word of each type counts, so that saying a thing twice is no more than once
    int best[kTypes] = {};
    for (const Word& w : kWords) if (w.points > best[w.type] && t.find(w.text) != std::string::npos) best[w.type] = w.points;
    for (int i = 0; i < kTypes; i++) to[i] += share * best[i];
}
unsigned makers(const std::string& t) { unsigned m = 0; for (const auto& k : kMakers) if (t.find(k.word) != std::string::npos) m |= 1u << k.maker; return m; }
// "cat d6xe", "cat d 6 xe", "volvo l350h": letters, a number, at most a few letters after it
void by_model(const std::string& t, unsigned made, float share, Points& to) {
    const auto word = [&](size_t from) { const size_t e = from < t.size() ? std::min(t.find(' ', from), t.size()) : from; return from < e ? t.substr(from, e - from) : std::string(); };
    const auto one_of = [](const std::string& s, std::initializer_list<const char*> l) { return std::any_of(l.begin(), l.end(), [&](const char* w) { return s == w; }); };
    int best[kTypes] = {};
    std::string before;                                  // the word before, when it is only a few letters
    for (size_t i = 1; i < t.size();) {
        const std::string w = word(i);
        i += w.size() + 1;
        size_t a = 0; while (a < w.size() && w[a] >= 'a' && w[a] <= 'z') a++;
        size_t b = a; while (b < w.size() && w[b] >= '0' && w[b] <= '9') b++;
        if (b == a || b - a > 5 || w.size() - b > 4) { before = a == w.size() && a <= 3 ? w : ""; continue; }
        const std::string letters = a ? w.substr(0, a) : before, after = w.substr(b);
        const int n = atoi(w.substr(a, b - a).c_str());
        before.clear();
        if (after.size() > 1 && after[0] == 'x' && after[1] >= '0' && after[1] <= '9') continue;                 // 6x6
        const auto unit = [&](const std::string& s) { return one_of(s, {"mm", "cm", "kg", "t", "ton", "tons", "tonne", "tonnes", "ft", "hp", "yd", "in", "inch", "km", "th", "x"}); };
        if (!a && (unit(after) || (after.empty() && (unit(word(i)) || word(i) == "m" || (n >= 1940 && n <= 2035))))) continue;       // a measure or a year
        const auto fits = [&](const std::string& l) {
            for (const Model& m : kModels) if (n >= m.from && n <= m.to && l == m.letters && (m.maker == mAny || (made & (1u << m.maker)))) { best[m.type] = kModelPoints; return true; }
            return false;
        };
        if (fits(letters) || (!a && fits(""))) break;                 // the first one is the machine's, what follows is of its tools
        if (!a) for (const auto& k : kKnown) if (k.number == n) best[k.type] = std::max(best[k.type], kKnownPoints);
    }
    for (int k = 0; k < kTypes; k++) to[k] += share * best[k];
}
template <size_t N> int by_word(const Kind (&w)[N], const std::string& t) {
    for (const Kind& k : w) if (t.find(k.text) != std::string::npos) return k.type;
    return -1;
}
bool in_body(const Parts& p, std::initializer_list<const char*> words) {
    return std::any_of(p.bodies.begin(), p.bodies.end(), [&](const std::string& b) { return std::any_of(words.begin(), words.end(), [&](const char* w) { return b.find(w) != std::string::npos; }); });
}
// how it is built: one type, and how sure that is
void by_build(const Parts& p, Points& to) {
    const auto has = [&](const char* t) { return p.tables.contains(t); };
    const auto body = [&](std::initializer_list<const char*> words) { return in_body(p, words); };
    const auto is = [&](Type t, float points) { to[t] += points; };
    const bool tracks = has("track_pair"), wheels = has("wheels") || has("axle"), belt = has("belt");
    if (has("shaker")) return is(kCrushers, 12);
    if (body({"dipper"})) return is(kShovels, 9);
    if (body({"stick", "balancier"}) && body({"boom", "fleche", "bras"})) return is(kExcavators, 10);
    if (body({"bowl"}) && body({"apron", "ejector"})) return is(kGraders, 10);
    if (has("container") && body({"scoop", "bowl"}) && body({"cutting_blade", "cutting_edge", "apron"})) return is(kGraders, 9);      // it cuts the ground and carries it off by itself
    if (body({"circle", "moldboard", "saddle"}) && body({"blade", "moldboard"})) return is(kGraders, 10);
    if (body({"mill_head", "mill_drum", "milling"})) return is(kRoad, 9);
    if (belt && has("jaw") && has("intake")) return is(kMining, 9);
    if (body({"screed", "mould"})) return is(kRoad, 10);
    if (belt) return is(kConveyors, 7);
    if (has("exciter")) return is(kRollers, 10);
    if (wheels && has("steer") && !has("ram") && p.bodies.size() == 2 && body({"rear"}) && body({"front"})) return is(kRollers, 9);      // two drums and a joint
    if (wheels && has("wheel_drive") && !has("steer") && !has("road_drive") && p.bodies.size() <= 2) return is(kRail, 9);               // nothing on it steers
    if (has("container") || body({"tipper", "benne", "ejector"}) || (wheels && has("ram") && std::find(p.bodies.begin(), p.bodies.end(), "bed") != p.bodies.end())) return is(kHaulers, 8);
    if (body({"bucket", "godet", "bracket"}) && body({"arm", "boom", "fleche", "front"})) return is(kLoaders, 7);
    if (tracks && body({"blade", "push_frame", "pushframe"})) return is(kDozers, 7);
    if (tracks && !wheels && p.bodies.size() <= 2 && !has("ram")) return has("hitch") || has("winch") ? is(kCars, 6) : is(kBuildings, 8);
    if (wheels && (p.axles > 2 || has("bogie") || (!p.bodies.empty() && p.bodies[0] == "tractor"))) return is(kTrucks, 8);
    if (wheels && p.axles > 0 && has("seat") && p.bodies.size() <= 12) return is(kCars, 4);
}
Type vehicle(const std::string& name, const std::string& id, const Parts* parts, const std::string& mod) {
    constexpr float kId = 0.6f, kMod = 0.35f;            // an id is often of an older version of the mod, a mod's name often that of a pack of many things
    Points p = {};
    const unsigned made = makers(name) | makers(id) | makers(mod);
    by_words(name, 1, p); by_words(id, kId, p); by_words(mod, kMod, p);
    by_model(name, made, 1, p); by_model(id, made, kId, p); by_model(mod, made, kMod, p);
    if (parts) by_build(*parts, p);
    int best = kOther;
    for (int i = 0; i < kTypes; i++) if (p[i] > p[best]) best = i;
    return (Type)best;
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
    if (r == kDrains || r == kBodies) if (const int h = by_word(kHandlers, name); h >= 0) r = h;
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
    if (kind == 2) return trailer(spaced(name) + "|" + spaced(id), parts, spaced(mod));
    return vehicle(spaced(name), spaced(id), parts, spaced(mod));
}

Layout lay_out(const std::vector<int>& group, const std::vector<int>& folded, int columns, float card, float heading) {
    Layout o;
    o.spots.resize(group.size());
    int column = 0;
    for (int i = 0; i < (int)folded.size(); i++) {
        const int g = i && folded.size() > kTypes ? 1 + in_order(i - 1) : i;
        const int n = (int)std::count(group.begin(), group.end(), g);
        if (!n && !folded[g]) continue;
        if (heading > 0) {
            if (column) { column = 0; o.height += card; }
            o.headings.push_back({g, n + folded[g], o.height, n == 0});
            o.height += heading;
        }
        for (size_t k = 0; n && k < group.size(); k++) {
            if (group[k] != g) continue;
            if (o.first < 0) o.first = (int)k;
            o.spots[k] = {column, o.height};
            if (++column == columns) { column = 0; o.height += card; }
        }
    }
    if (column) o.height += card;
    return o;
}
}  // namespace vs
