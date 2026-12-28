// Money Matters: the scoreboard itself. No game, Steam or Windows in here, so tests.cpp runs it as it is.
#pragma once
#include "respawn_rules.h"
#include "pay_rules.h"
#include "activity.h"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace mm {

struct Amount { double value = 0, tonnes = 0; };
using Ores = std::map<std::string, Amount>;              // by the game's name for the material; empty when nobody knows
struct Row { std::string id, name; double money = 0, tonnes = 0; Ores ores; int loads = 0; double best = 0; int tips = 0, dumps = 0; double lost = 0, lost_worth = 0; int ways = 0; };    // lost: tonnes that never arrived; ways: ore that fell off on the way
struct Spill { int tick = 0; std::string id; double worth = 0, tonnes = 0; bool tipped = false, way = false; };      // neither: dumped
struct Sale { int tick = 0; std::string id; double money = 0, tonnes = 0; Ores ores; };
struct Fed { double value = 0, tonnes = 0; Ores ores; }; // what a player has put in the hopper and no truck has sold yet

// One game: a save of yours (Mine), a host's as the host sent it (Host), or what a guest saw by itself (Seen)
enum class Kind { Mine = 0, Host = 1, Seen = 2 };
struct Board {
    std::string uid, save, map, host;                    // save: the slot's path while a save continues this board
    std::string host_id, slot;                           // whose game it was; the slot a new game will save to, until it has
    int fed = 0;                                         // the tick something last went into the hopper
    Kind kind = Kind::Mine;
    long long created = 0, last = 0;
    std::vector<Row> rows;
    double loose_money = 0, loose_tonnes = 0;            // truckloads nobody can be named for
    Ores loose_ores;
    std::map<std::string, Fed> hopper;
    std::vector<Sale> sales;                             // the latest, to take back what a load of the save undoes
    std::vector<Spill> spills;
    PayList pay;                                         // what each guest has earned from trucks here: one who left takes it when they come back
    Work work;                                           // what this player did in this game: seconds, tonnes, metres. Never sent
    struct { int loads = -1, spills = -1, was = 0; } clean;                            // this player's, as far as they are in their run of loads without a loss (-1: not looked at yet); the run the last spill ended. Never sent
};

struct Machine {
    std::string name;                                    // the game's key: the exact machine, one from a mod has its own
    double hours = 0, tonnes = 0;
    int recoveries = 0;
    std::string shown;                                   // what the game calls it: "MJ WP25". Kept, so it is still right without the mod
    int type = -1;                                       // its class, machine_types.h; -1 not known
};
struct Award { int step = 0; long long when[3] = {}; };  // 0 at when: before the mod kept dates
struct Deeds {                                           // what only the badges need. Never sent
    int told = 0;                                        // the badges were worked out before: news is news
    int run = 0, run_best = 0;                           // loads in a row without losing one
    int cheering = 0, races = 0, crew = 0, shared = 0, owned = 0;
    double upright_best = 0, upright_from = 0;           // hours in machines without one being recovered
    int recoveries = -1;
};
struct Profile {
    std::string id, name;
    double money = 0, tonnes = 0;                        // their own overall, as their game sent it
    std::vector<Machine> machines;                       // most hours first
    double hours = 0, moved = 0;                         // over all machines, not only the ones listed
    long long seen = 0;
    double best_sale = 0, best_game = 0;                 // personal bests: one delivery, one game
    int games = 0, maps = 0;
    double account = 0;                                  // what they have to spend: the game keeps one for all maps
    int loads = 0, level = 0, ping = 0;                  // deliveries, Steam level, ms to the host (as the host sees it)
    int wins = 0, cheers = 0;                            // contests won, "nice load"s received
    std::string driving;                                 // the machine they sit in now, "" on foot
    Ores ores;                                           // their own overall
    std::map<std::string, Award> awards;                 // by the badge's id
    Deeds deeds;
    int ups[8] = {}; bool ups_known = false;             // upgrade levels bought
    Work work;                                           // what the hours went into, as far as it was measured
    double here[kJobs] = {};                             // the same in the game they play now, seconds
    std::map<int, double> types;                         // hours by class of machine, over all of them
};

// A race over a few minutes. The host's game runs it; guests get it as it stands.
enum class Goal { Money = 0, Tonnes = 1, Load = 2, Ore = 3 };          // Load: the biggest single delivery
struct Contest {
    long long id = 0;                                    // 0: there is none
    Goal goal = Goal::Money;
    std::string ore, by;                                 // what counts for Goal::Ore, by its shown name; who started it (id)
    int minutes = 0;
    double left = 0;                                     // seconds; 0: it is over
    std::vector<Row> rows;                               // money holds the score
};
// Something a player did to the others: a cheer (n: which phrase), a contest started or stopped
struct Act { char kind = 0; std::string from, name, to, to_name, ore; int n = 0, minutes = 0; };
inline constexpr const char* kPhrases[] = {"Nice load!", "Race you!", "Need a hand?", "Good game!"};

inline constexpr int kSpeaks = 3;                        // what this version tells the others: 2 has spills, 3 also ore lost on the way and ore picked up after a tip-over
struct Store {
    std::vector<Board> boards; std::map<std::string, Profile> profiles;
    std::string replayed;                                // the newest of the game's logs whose sales are in here
    std::map<std::string, std::string> marks;            // the same for each Steam account on this computer: each has its own logs
    PayTaken taken;                                      // as a guest: how far each host's trucks were paid
    bool ores = false;                                   // every sale has its ores as far as the logs know them (1.0 lost most of them)
    // only in messages
    std::vector<Sale> own;                               // a guest's own sales with their ores: the game does not send those
    Contest contest;
    std::vector<Act> acts;
    bool lock = false;                                   // the host wants modded vehicles bought first
    int version = 0;                                     // the sender's kSpeaks, 0 before there was one
    RespawnRule respawn;                                 // the host's rule for teleporting
    PayList pay;                                         // the host's: who is paid, and the trucks' money. A guest's: only that it knows of this
    int upgrades = 0;                                    // the highest upgrade level the host allows, 0 off
};

// A site was loaded. loaded_tick < 0: the game started fresh, so this is a new board even in a used slot.
Board& start_game(Store&, const std::string& save, const std::string& map, int loaded_tick, long long now, const std::string& uid);
// Before start_game: a new game that was left before its first save was seen owns its slot if that was written since.
void settle_slot(Store&, const std::string& save, long long written);
std::string& mark_of(Store&, const std::string& me);      // that account's newest counted log
void trim_store(Store&, const std::string& me, const std::string& keep = "");          // keeps other people's boards and cards from growing without end
std::string clip(const std::string&, size_t bytes);      // never through the middle of a letter
// add_sale and add_truck return what they booked, one entry a player
std::vector<Sale> add_sale(Board&, const std::string& id, const std::string& name, double money, double tonnes, int tick, long long now, const Ores& ores = {});
void add_fed(Board&, const std::string& id, const std::string& name, double value, double tonnes, const Ores& ores = {});
std::vector<Sale> add_truck(Board&, double money, double tonnes, int tick, long long now, const Ores& ores = {});    // split by who filled the hopper
void add_spill(Board&, const std::string& id, const std::string& name, double worth, double tonnes, bool tipped, int tick, bool way = false);
bool add_to_tip(Board&, const std::string& id, double worth, double tonnes, int tick, int within);      // more of that player's last tip-over, when it is that recent
bool take_spill_back(Board&, const std::string& id, double tonnes, bool tipped, bool way = false);
bool tip_ore_back(Board&, const std::string& id, double tonnes);                          // it was picked up: the tip-over stays, its ore is not lost
bool hauls(const std::string& machine, bool sells);      // carries loads somewhere, rather than digging or pushing: by its name, else as the game says (its bed can sell)
bool is_plant(const std::string& machine);               // takes ore that no bed then shows
bool name_ores(Board&, Sale& told);                                                // a booked sale's ores became known; false: no such sale. told is cut to what was sold
Ores ores_of(const Board&);
int fill_ores(Store&, const std::string& log);                                     // ores for sales already in here, out of a log
std::string ore_name(const std::string& material);                                 // "blue_ore_2" -> "Azurite"
struct OreLine { std::string name; double value, tonnes; };
std::vector<OreLine> ore_lines(const Ores&);                                       // by shown name, worth most first
void score(Contest&, const Sale&, bool named_later = false);
std::vector<Row> standings(const Contest&);
void rename_id(Board&, const std::string& from, const std::string& to);           // a player's Steam id became known
Board* find_board(Store&, const std::string& uid);
bool take_host_board(Store&, Board b, const std::string& host, const std::string& host_id = "");    // false: it is one of your own, or another host's
std::vector<Row> ranked(const Board&);
std::vector<Row> overall(const Store&);                                           // every board, best first
Row overall_of(const Store&, const std::string& id);
void drop_empty(Store&);                                 // boards of games where nothing was sold and no work is worth keeping
std::map<std::string, std::string> known_ids(const Store&);                        // name -> Steam id, for rows made before the id was known
bool stands_twice(const Store&, const Board&);           // a guest's own count of a game whose host's board is here too

std::string write_store(const Store&);
bool read_store(const std::string& text, Store& out);
std::string write_message(const Board* board, const std::vector<const Profile*>& profiles, const Store* more = nullptr);   // more: own, contest, acts
std::string fit_message(const Board*, const std::vector<const Profile*>&, const Store* more, size_t most);    // the same, leaving out what matters least when it gets longer
bool read_message(const std::string& text, Store& out);
inline int send_pause(size_t bytes) { return std::max(500, (int)(bytes / 32)); }        // ms until the next one: big cards go out less often, 32 KB a second at most to each player

// The sales of a play session from before the mod (or without it), out of the game's own log. A log says what was sold
// in which save and how many played, not who filled a truck: alone it is yours, in a crew it stays the crew's.
int replay_log(Store&, const std::string& log, const std::string& file, const std::string& me, const std::string& my_name);
long long log_time(const std::string& file);                                         // from run.<date>-<time>.<process>.log
std::string map_label(const std::string& title, const std::string& save);
double read_account(const std::string& owned_toml);
int read_owned(const std::string& owned_toml);                                       // how many kinds of machines and tools are in it
struct Title { const char* name; const char* next; double from, to; };                 // by hours; next null at the top
Title title_of(double hours);
std::string machine_name(const Machine&);                                            // as the game shows it, else out of its key
std::string machine_name(const Profile&, const std::string& key);
void keep_names(const std::vector<Machine>& had, std::vector<Machine>& now);         // what a new reading of the logbook does not know
void sort_machines(std::vector<Machine>&);
std::string trade_of(const Profile&);                                                // "Hauler": most of the measured hours, "" when too little is known
void read_logbook(const std::string& toml, Profile& out);
std::string pretty(const std::string& machine_id);
std::string money_text(double);
std::string map_from_save(const std::string& save);
}  // namespace mm
