// Watch live: this player looks at a vehicle, a player or a place on the map from outside, for as long as they like. And mini windows: small live
// pictures that stay on the screen while the player plays on. The mod Live Feed does both (live_feed_src/game/watch.cpp). Road Manager has the same
// functions in live_link.cpp, which hand each call over to that mod when it is there, and say that there is nothing when it is not.
#pragma once
#include "people.h"
#include <cstdint>
#include <string>

namespace rm {
bool live_there();                                       // watching can be had. In Road Manager: the mod Live Feed is there
// null: on its way there, close the map. Else why not, for the player
const char* watch_vehicle(uint64_t key);
const char* watch_player(int player);
const char* watch_pin(uint64_t id);
bool watch_on();                                         // the view is not the player's own: the mouse has to be free
void watch_stop();                                       // back, as with Esc
void watch_drop();                                       // at once back to the normal view
struct Seen_from { double x, y, z; float turn, tilt, lens; };
bool watch_view(Seen_from*);                             // what is drawn is seen from here. false: from the game's own view

// Each mini window keeps its own target and its own angle
inline constexpr int kMostMinis = 2;                     // more is possible, and costs more
struct Watched { enum Kind { Vehicle, Player, Pin } kind = Vehicle; uint64_t key = 0; int player = -1; };
int mini_count();
std::string mini_name(int i);                            // "": this one is not open
bool mini_has(const Watched&);
void mini_flash(const Watched&);                         // shows which one it is
const char* mini_open(const Watched&);                   // null: it is there. Else why not, for the player
void mini_close(int i);
void mini_close_all();
bool mini_arranging();                                   // no window of ours is open, the pointer is there, and the mini windows can be moved
void mini_arrange(bool on);
struct Mini_ways { int rate = 10; bool fast = true; bool operator==(const Mini_ways&) const = default; };      // pictures a second in each window, at most; without shadows, grass and far things, else as the main picture
Mini_ways mini_ways();
void mini_ways(const Mini_ways&);                        // and it is kept

// each frame with Dear ImGui, after paper::Begin
void watch_frame(uintptr_t site);                        // first. While watching the keys are kept from the game
struct Mini_says { bool live = false, done = false; };   // one was opened as the full live view; arranging has ended
Mini_says mini_frame(uintptr_t site, bool front);        // the windows, after all else. front: above the other windows
}  // namespace rm
