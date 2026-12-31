// Upgrades bought with the player's own money (game/upgrades.cpp): what the rest of the mod calls, and its game addresses.
#pragma once
#include "addresses.h"
#include <stdint.h>
#include <string>
#include <vector>

namespace mm {
void upgrades_start();                                   // from start(), once
void upgrades_saved();                                   // the game has written the account: what was bought is paid for good
void upgrades_tick(uintptr_t site, bool guest);          // every tick; site 0 on the menu
void upgrades_rest(bool left);                           // while the mod is off, now and then: writes what could not be written. left: that game is over
void upgrades_stop();                                    // the mod stops: every machine gets its own numbers back
void upgrades_set(int highest);                          // the host's choice, 0 off, else the highest level in use (1 to 10)
bool upgrades_available(const char** why = nullptr);     // false: none are at work, and why
bool upgrades_levels(int (&level)[8]);                   // what this player bought, whatever this game allows. false: not read yet
int upgrades_highest();                                  // that works in this game, 0 none
void upgrades_buy(int kind);                             // from the panel: the next level. Done on the next tick, a note says how it went
struct UpgradeLine {
    std::string name, effect, next;                      // "Engine"; "+5% engine power" now at work, or ""; what the next level gives
    int level = 0, used = 0;                             // bought; in use, after the host's limit
    std::string here;                                    // on the machine you are in: "481 to 529 kW"
    double paid = 0, left = 0;                           // for the levels bought, at list price; for all the others
    double price = 0;                                    // of the next level, 0 when there is none
    bool can_buy = false;
    std::string why;                                     // why it cannot be bought
    bool fits = true;                                    // false: does nothing on the machine you are in
};
std::vector<UpgradeLine> upgrades_list();                // for the panel; index = kind

#ifndef T7_STAGING5                                      // those of staging5: addresses_staging5.h
// dirttown.exe build 8bc760ee0dcf; tests/upgrade_tests.inc checks them on the file
namespace up_at {
inline constexpr uint32_t kAccount = 0x114D0;            // on the site: double, this player's money
inline constexpr uint32_t kAwaited = 0x15B10;            // float: a delivery's price that is still to be charged
inline constexpr uint32_t kReal = 0x2BE0;                // byte: 1 in a game, 0 in the editor's test drive
inline constexpr uint32_t kEditor = 0x10740;             // byte: 1 on the editor's own site
inline constexpr uint32_t kSpecSlot = 0x28;              // in a machine's vtable: Spec* (machine), what every drive reads each tick
// in a Spec
inline constexpr uint32_t kTorque = 0x60, kRimpull = 0x6C, kPower = 0x70, kTopSpeed = 0x74, kRise = 0x7C, kStroke = 0x84, kStart = 0xE4, kDiff = 0x150;
// in a truck's road block: what 0x3D8150 gets as its fifth argument
inline constexpr uint32_t kBrake = 8, kMaxSpeed = 0xC;
// the game's kinds of machines that are driven, by vtable: where the getter finds the spec, and the road block behind it
struct Model { uint32_t vtable, holder, spec, road; };
inline constexpr uint32_t kModded = 0x1F3F870;           // every machine from a format 2 mod; has a road block only with [road_drive]
inline constexpr uint32_t kHasRoad = 0x1038;             // byte in its item: it has a [road_drive]. 0x1010 is only its option range_box
inline constexpr Model kModels[] = {
    {kModded, 0x1D70, 0xA0, 0xFF8},
    {0x1F40CD0, 0x1090, 0x70, 0},                     // bulldozer
    {0x1F41330, 0x1090, 0, 0x458},                    // trucks
    {0x1F41630, 0x1048, 0, 0},                        // feeder
    {0x1F41930, 0x11B8, 0x3D0, 0},                    // tracked carrier
    {0x1F41C30, 0x1210, 0, 0},                        // loaders
    {0x1F42A00, 0x1090, 0, 0},                        // hauler
    {0x1F433A0, 0x1050, 0, 0x414},                    // hook truck
    {0x1F43720, 0x1090, 0, 0},                        // compactor
    {0x1F43A20, 0x1620, 0, 0},                        // excavator
};
// what works the arms. A modded machine: a list of rams in its item, its speed (rad/s, m/s) and its strength (N m, N) read every step
inline constexpr uint32_t kRams = 0x38, kRamSize = 0x100, kRamRate = 0x68, kRamForce = 0x6C;
// the game's own: numbers of their own in the block
inline constexpr uint32_t kDozer = 0x1F40CD0, kCarrier = 0x1F41930, kExcavator = 0x1F43A20, kLoader = 0x1F41C30, kFeederKind = 0x1F41630;
struct Arm { uint32_t vtable, at; bool force; };
inline constexpr Arm kArms[] = {
    {kDozer, 0x4C4, false}, {kDozer, 0x518, false}, {kDozer, 0x520, false}, {kDozer, 0x530, true}, {kDozer, 0x534, true}, {kDozer, 0x538, true},
    {kCarrier, 0x8A4, false}, {kFeederKind, 0xA7C, false},
    {kExcavator, 0x970, true}, {kExcavator, 0x974, true}, {kExcavator, 0x978, true},
    {kLoader, 0x8A0, true}, {kLoader, 0x8AC, true},
};
// the seat's "Hydraulic speed" in the settings, one a kind of machine; and in the main loop's frame, the usual one of the kind driven
inline constexpr uint32_t kSeatFirst = 0xEC, kSeatKinds = 13, kSeatUsual = 0x350;
}  // namespace up_at
#endif
}  // namespace mm
