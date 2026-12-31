// The host's rule for respawning (game/respawn.cpp): what the rest of the mod calls, and its game addresses.
#pragma once
#include "../core/respawn_rules.h"
#include "addresses.h"
#include <stdint.h>

namespace mm {
void respawn_start();                                    // from start(), once
void respawn_tick(uintptr_t site, int player, unsigned long long ms);       // every tick; site 0 on the menu
void respawn_game(const std::string& host_game);          // as a guest: which game this is, "" not known yet. Coming back to it goes on with its price
void respawn_set(const RespawnRule&);                    // the host's choice: this player's own, or as a guest what the host sent
void respawn_rest(uintptr_t site);                       // the mod is switched off: the game's own fee comes back, the price climbs on from here when it is on again
void respawn_stop();                                     // the game's own fee comes back
bool respawn_available(const char** why = nullptr);
double respawn_next();                                   // what this player's next one costs
bool respawn_refuses(uintptr_t site, uintptr_t request);                    // from the station board's hook (lock.cpp)

#ifndef T7_STAGING5                                      // those of staging5: addresses_staging5.h
// dirttown.exe build 8bc760ee0dcf; tests/respawn_tests.inc checks them on the file
namespace respawn_at {
inline constexpr uint32_t kAskCall = 0x975066, kAsk = 0x12BBCB0;            // the window "RESPAWN?": int (why, near, others, gamepad, double fee): 1 yes, 2 cancel, 0 still open
inline constexpr uint32_t kClass = 0xD521B0;             // std::string* (site, machine number): its row
inline constexpr uint32_t kAway = 0xD5A5C0;              // double (site, machine number, bool from the station the player is at): metres, below 0 no station
inline constexpr uint32_t kTaskHolds = 0xD568E0;         // bool (site, machine number)
inline constexpr uint32_t kFee = 0x2CB8, kFreeWithin = 0x2CBC;              // on the site: floats, from world.toml [respawn]
inline constexpr uint32_t kPaid = 0x114E8;               // on the site: double, all fees this session
inline constexpr uint32_t kToStation = 0x42;             // in a request with "bring": the machine moves. Without it only what it wears changes
}  // namespace respawn_at
#endif
}  // namespace mm
