// The purchase lock for modded vehicles (game/lock.cpp): what the rest of the mod calls, and its game addresses.
#pragma once
#include <stdint.h>

namespace mm {
void lock_start();                                       // from start(), once
void lock_tick(uintptr_t site);                          // every tick with a site
void lock_saved();                                       // the game has written the account: what was bought is paid for good
void lock_stop();                                        // the mod stops: the shop gets its own list back
void lock_set(bool on);                                  // the host's choice: this player's own, or as a guest what the host sent
int owned_count(uintptr_t site);                         // how many kinds of machines and tools the player owns, 0 not known
bool lock_board_hooked();                                // from lock_start(): orders come through respawn.cpp as well
bool lock_available(const char** why = nullptr);         // false: every order goes through, and why

// dirttown.exe build 8bc760ee0dcf; tests/lock_tests.inc checks them on the file
namespace lock_at {
inline constexpr uint32_t kOrderCall = 0x97DFE2, kOrder = 0xD7A820;       // the board's button: (site, request*), result unused
inline constexpr uint32_t kBuyCall = 0x97FD63, kBuy = 0xD556A0;           // the shop's button: bool (site, std::string* row)
inline constexpr uint32_t kShop = 0xEEFD0;               // ShopRow vector* (): reads shop.toml the first time
inline constexpr uint32_t kCatalog = 0x5837E0;           // (out {rows, count}): every machine there is, the game's own first
inline constexpr uint32_t kFind = 0xD01150;              // node* (set*, chars, length); set + 8 when it is not in there
inline constexpr uint32_t kMine = 0xD57500;              // int (site, player, std::string* row): your machine of that row on the map, -1 none
inline constexpr uint32_t kNew = 0x1CFA9F0;              // operator new
inline constexpr uint32_t kMods = 0x1D17CF0;             // the loaded mods: vector of mods at +0, vector of their items at +0x30
inline constexpr uint32_t kModsAge = 0x1D17D00;          // goes up when they are loaded again
inline constexpr uint32_t kOwned = 0x11470, kPlayer = 0x15C14;            // on the site: std::set<std::string>, this game's player number
inline constexpr uint32_t kBring = 0x40, kMachine = 0x48, kFresh = 0x4C;  // in a request, after the row's name: send back is 0; -1 none; "new"
inline constexpr uint32_t kShopRow = 0x48, kTagline = 0x20, kPrice = 0x40;
inline constexpr uint32_t kCatalogRow = 0x20, kShown = 8, kKind = 0x18, kStock = 0x22;   // kind: 0 vehicle, 1 attachment, 2 trailer, 3 pipe
inline constexpr uint32_t kMod = 0xE8, kModPath = 0x60, kItems = 0x30, kItem = 0x70, kItemMod = 0x20;
}  // namespace lock_at
}  // namespace mm
