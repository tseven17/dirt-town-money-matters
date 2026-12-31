// Shared by the DLL's files. Everything runs on the game's main thread; g_lock covers a frame drawn from another one.
#pragma once
#include "modloader.h"
#include "t7_keys.h"
#include "addresses.h"
#include "scores.h"
#include "awards.h"
#include "lock_rules.h"
#include <cstring>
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
inline uintptr_t box(uintptr_t site, uint32_t o) { return o ? at<uintptr_t>(site, o) : site; }       // where the numbers of off::k..Box are: the site itself, or an object it points to
struct Text { const char* p; uint64_t n; };              // the head of the game's std::string (libstdc++)
struct List { uintptr_t p; uint64_t n; };                // the head of the game's vectors on this build: pointer, count
bool yes(const char* setting, bool otherwise = true);                           // true, yes, on, 1, enabled; a word it does not know: otherwise
std::string str(uintptr_t text);                         // a game std::string, "" when it does not look like one
// a machine's row, as kKeys and lock_at::kRowOf give it
#ifdef T7_STAGING5
inline Text row_name(uintptr_t row) { return {(const char*)row, row ? strnlen((const char*)row, 512) : 0}; }
inline std::string row_text(uintptr_t row) { const Text t = row_name(row); return t.n < 512 ? std::string(t.p, t.n) : std::string(); }
#else
inline const Text& row_name(uintptr_t row) { return at<Text>(row); }
inline std::string row_text(uintptr_t row) { return str(row); }
#endif

extern std::recursive_mutex g_lock;
extern Store g_store;
extern std::string g_me, g_name;                         // this player's Steam id and name

// net.cpp
void net_start();
void net_tick(uintptr_t site, bool online, bool guest);
uint64_t net_player(int player);                         // a player's Steam id, 0 unknown
bool net_heard(int player);                              // on the host: their mod has spoken in this session
bool net_pays(int player);                               // on the host: their mod knows that only who delivers is paid
bool net_host_silent();                                  // as a guest: the host's mod was there and stopped. True once
bool net_host_has_mod();
bool net_may_hear();                                     // as a guest: just joined, the host's board may still come
unsigned long long net_held(const std::string& id);      // on the host: when their mod last said that it holds its crew share back, 0 it does not
int net_ping(int player);                                // ms, on the host only; 0 unknown
void net_act(const Act&, uint64_t except);               // guest: to the host; host: to everyone but except
void net_say(const std::string& text);                   // at once: guest: to the host; host: to everyone with the mod
void net_host_left();                                    // as a guest: the host has said that it turns its mod off
void net_rest(bool online);                              // while this mod is off: what others send is thrown away
void net_again();                                        // it is on again
// main.cpp, for net.cpp
Board* current();
void got_host(Store& msg, uint64_t host, const std::string& host_name);
void got_guest(Store& msg, uint64_t from);
bool net_ready(bool guest, unsigned* version);           // false: in a moment, the file is still being written. version: goes up with news
std::string net_text(bool guest);                        // what this game tells the others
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
// steam.cpp
void* steam_call(const char* name);                      // a function of the Steam library the game has loaded, null when it has none of that name
void steam_self();                                       // g_me and g_name
// main.cpp, for panel.cpp: a copy to draw from
struct View {
    bool ready = false, guest = false, lock = false, no_host_mod = false;
    Prices prices;                                       // of modded items
    RespawnRule respawn;                                 // what holds in this game
    bool pay = false;                                    // only who delivers is paid
    std::vector<std::string> shared;                     // on the host: whose own game still pays them a share
    std::string me;
    Board now;
    std::vector<Row> overall;
    unsigned news = 0;                                   // what the lists of other games and players were made from
    double crew = 0, best_before = 0;                    // crew sales nobody is named for; your best other game
    std::vector<Board> past;                             // newest first
    std::map<std::string, Profile> profiles;
    std::set<std::string> online, modded;                // in this game now; and with the mod
    Contest contest;
    std::vector<std::string> ores;                       // worth a contest on this map, dearest first
    Job doing = Job::None;                               // this player, now
    int ups_highest = 0;                                 // the upgrade level that works in this game, 0 none
};
void fill_view(View&, bool big);                         // big: with what only the big scoreboard shows
void panel_frame(uintptr_t site);
void panel_ask();                                        // the window t7 mods opens this one: the next frame does it
// main.cpp
Who who(uintptr_t site, int player);
Amount worth(uintptr_t site, uint64_t material, double tonnes);
std::string material_name(uintptr_t site, uint64_t material);
bool place(uintptr_t machine, double* xyz);
void badge_pop(const std::vector<Earned>&, bool first);  // shows what this player has earned. first: for all that was done before
void panel_close();                                      // the mod is switched off: the sheet goes, and the mouse is the game's
void panel_rest();                                       // on the tick: lets the mouse go when frames stopped coming
}  // namespace mm
