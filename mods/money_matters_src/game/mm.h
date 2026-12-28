// Shared by the DLL's files. Everything runs on the game's main thread; g_lock covers a frame drawn from another one.
#pragma once
#include "modloader.h"
#include "addresses.h"
#include "scores.h"
#include "awards.h"
#include "jobs.h"
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace mm {
inline constexpr const char* MOD = "money_matters";
inline constexpr int kMostMessage = 128 * 1024;          // bytes; a longer one is not read
extern const MLApi* ml;
extern bool g_off;
void fault(const char* where, unsigned long code);

template <class T> T& at(uintptr_t p, uint32_t o = 0) { return *(T*)(p + o); }
struct Text { const char* p; uint64_t n; };              // the head of the game's std::string (libstdc++)
struct List { uintptr_t p; uint64_t n; };                // the head of the game's vectors on this build: pointer, count
bool yes(const char* setting, bool otherwise = true);                           // true, yes, on, 1, enabled; a word it does not know: otherwise
std::string str(uintptr_t text);                         // a game std::string, "" when it does not look like one

extern std::recursive_mutex g_lock;
extern Store g_store;
extern std::string g_me, g_name;                         // this player's Steam id and name

// net.cpp
void net_start();
void net_tick(uintptr_t site, bool online, bool guest);
uint64_t net_player(int player);                         // a player's Steam id, 0 unknown
bool net_heard(int player);                              // on the host: their mod has spoken in this session
bool net_counts(int player);                             // on the host: their mod tells of spills
int net_host_speaks();                                   // as a guest: the kSpeaks of the host's mod, 0 not known
bool net_pays(int player);                               // on the host: their mod knows that only who delivers is paid
bool net_host_silent();                                  // as a guest: the host's mod was there and stopped. True once
bool net_host_has_mod();
bool net_may_hear();                                     // as a guest: just joined, the host's board may still come
unsigned long long net_held(const std::string& id);      // on the host: when their mod last said that it holds its crew share back, 0 it does not
int net_ping(int player);                                // ms, on the host only; 0 unknown
void net_act(const Act&, uint64_t except);               // guest: to the host; host: to everyone but except
// main.cpp, for net.cpp
Board* current();
void got_host(Store& msg, uint64_t host, const std::string& host_name, const std::string& text);
void got_guest(Store& msg, uint64_t from, const std::string& text);      // text: the whole message, for the desk
std::string net_text(bool guest, unsigned* version);     // what this game tells the others
void changed();                                          // there is news for the file and the others
bool is_guest();
bool account_watched();                                  // the mod sees when the game writes this player's account to disk
bool known_ore(const std::string&);                      // one that this map's contests can be about
void forget_board(const std::string& uid);               // a past board, out of the totals for good
struct Who { std::string id, name; };
std::vector<Who> look_who(uintptr_t site);
std::vector<Who> present();                              // everyone in this game now, this player first
// together.cpp: contests and cheers
void act(Act);                                           // this player did it
void host_act(Act, uint64_t from);                       // on the host: anyone did it
void show_act(const Act&);
void tell_badge(const char* id, int step, int more);     // this player earned it: to the others
void contest_sales(const std::vector<Sale>&, bool named_later);
void contest_rename(const std::string& from, const std::string& to);
void contest_tick();
void contest_from_host(const Contest&);
void contest_drop();
const Contest& contest();
// steam.cpp: what Steam tells about a player
void* steam_call(const char* name);                      // a function of the Steam library the game has loaded, null when it has none of that name
void steam_self();                                       // g_me and g_name
int steam_level(const std::string& id);
const uint32_t* steam_face(const std::string& id);       // 32 x 32 RGBA, null until it is there
// main.cpp, for panel.cpp: a copy to draw from
struct View {
    bool ready = false, guest = false, lock = false, no_host_mod = false;
    RespawnRule respawn;                                 // what holds in this game
    bool pay = false;                                    // only who delivers is paid
    std::vector<std::string> shared;                     // on the host: whose own game still pays them a share
    std::string me;
    Board now;
    std::vector<Row> overall;
    double crew = 0, best_before = 0;                    // crew sales nobody is named for; your best other game
    std::vector<Board> past;                             // newest first
    std::map<std::string, Profile> profiles;
    std::vector<std::string> old;                        // on the host: who plays with a version that does not tell of spills
    std::set<std::string> online, modded;                // in this game now; and with the mod
    Contest contest;
    std::vector<std::string> ores;                       // worth a contest on this map, dearest first
    Job doing = Job::None;                               // this player, now
    int ups_highest = 0;                                 // the upgrade level that works in this game, 0 none
    Book jobs;                                           // the job board and the companies
    JobRule rule;                                        // what holds
    int outside_set = 50;                                // what this player has set for ore outside a job
    bool jobs_on = false, jobs_heard = false, rule_known = false, asking = false, firm_names = true;
};
void fill_view(View&);
void panel_frame(uintptr_t site);
// spill.cpp: loads that never arrive
void spill_start();                                      // its hooks
void spill_heard(const Act&);                            // on the host: a guest's mod tells of its own player's
void spill_tick(uintptr_t site, Board&, ULONGLONG ms, int me, bool online);
void spill_sold(int load);
void spill_drop();
bool spill_counts();                                     // this game's own spills are being followed
Who who(uintptr_t site, int player);
Amount worth(uintptr_t site, uint64_t material, double tonnes);
std::string material_name(uintptr_t site, uint64_t material);
bool place(uintptr_t machine, double* xyz);
void badge_pop(const std::vector<Earned>&, bool first);  // shows what this player has earned. first: for all that was done before
void panel_rest();                                       // on the tick: lets the mouse go when frames stopped coming
}  // namespace mm
