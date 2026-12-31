// What this player bought (game/lock.cpp): what the rest of the mod calls, and its game addresses.
#pragma once
#include "../core/lock_rules.h"
#include "addresses.h"
#include <stdint.h>

namespace mm {
void lock_start();                                       // from start(), once
void lock_tick(uintptr_t site);                          // every tick; site 0 on the menu
void lock_saved();                                       // the game has written the account: what was bought is paid for good
void lock_rest();                                        // while the mod is off, now and then: writes what could not be written
void lock_set(bool on, const Prices&);                   // the host's choice: this player's own, or as a guest what the host sent
int owned_count(uintptr_t site);                         // how many kinds of machines and tools the player owns, 0 not known
bool lock_board_hooked();                                // from lock_start(): orders come through respawn.cpp as well
bool lock_available(const char** why = nullptr);         // false: every order goes through, and why

#ifndef T7_STAGING5                                      // those of staging5: addresses_staging5.h
// dirttown.exe build 8bc760ee0dcf; tests/lock_tests.inc checks them on the file
namespace lock_at {
inline constexpr uint32_t kOrderCall = 0x97DFE2, kOrder = 0xD7A820;       // the board's button: (site, request*), result unused
inline constexpr uint32_t kBuyCall = 0x97FD63, kBuy = 0xD556A0;           // the shop's button: al (site, std::string* row), 1 bought
inline constexpr uint32_t kShopCalls[2] = {0x136DDCE, 0xEF1F1}, kShop = 0xEEFD0;            // ShopRow vector* (): what is for sale; for the board, and to find one row
inline constexpr uint32_t kListedCalls[2] = {0x136DAD9, 0x136DCE2}, kListed = 0xD4ABD0;     // al (site, std::string* row): the player may order it, so it is in its tab
inline constexpr uint32_t kNoneCalls[2] = {0x13727E3, 0x13737EF}, kTranslate = 0x13BE2D0;   // const char* (english): "Nothing found yet. ...", vehicles and trailers, attachments
inline constexpr uint32_t kDefaultTool = 0x582F30, kRegistry = 0x49A270;  // std::string* (out, {length, chars}* row, registry): what a machine comes with; registry ()
inline constexpr uint32_t kCatalog = 0x5837E0;           // (out {rows, count}): every machine there is, the game's own first
inline constexpr uint32_t kFind = 0xD01150;              // node* (set*, chars, length); set + 8 when it is not in there
inline constexpr uint32_t kMine = 0xD57500;              // int (site, player, std::string* row): your machine of that row on the map, -1 none
inline constexpr uint32_t kWorn = 0xD50D70, kRowOf = 0xD521B0;            // int (site, machine): the attachment it has on, a machine too, -1 none; std::string* (site, machine): its row
inline constexpr uint32_t kModsAge = 0x1D17D00;          // a number that goes up when the mods are loaded again
inline constexpr uint32_t kOwned = 0x11470, kPlayer = 0x15C14;            // on the site: std::set<std::string>, this game's player number
inline constexpr uint32_t kWearing = 0x20, kBring = 0x40, kMachine = 0x48, kFresh = 0x4C;   // in a request, after the row's name: the attachment it is to have; send back is 0; -1 none; "new"
inline constexpr uint32_t kCatalogRow = 0x20, kShown = 8, kKind = 0x18, kStock = 0x22;      // kind: 0 vehicle, 1 attachment, 2 trailer, 3 pipe
}  // namespace lock_at
#endif
}  // namespace mm
