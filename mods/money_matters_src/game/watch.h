// What this player does right now, read off the game for core/activity.*; and what the game calls its machines.
#pragma once
#include "scores.h"
#include "addresses.h"
#include <stdint.h>
#include <map>
#include <string>
#include <vector>

namespace mm {
void activity_tick(uintptr_t site, int player, unsigned long long ms, Work& all, Work* here);       // every tick; looks a few times a second. Only reads
void activity_drop();                                    // the site is gone
Job activity_now();
bool read_live_logbook(uintptr_t site, std::vector<Machine>& out);      // the logbook as it stands now; its file is only as new as the last save. false: not there
std::string shown_name(const std::string& id);           // by the game's list of machines, "" when it has no such
int machine_kind(const std::string& id);                 // 0 vehicle, 1 attachment, 2 trailer, 3 pipe, -1 unknown
int machine_class(const std::string& id);                // -1 unknown
struct Item { std::string id; int kind = 0; bool modded = false; };
const std::vector<Item>& known_items();                  // every vehicle, attachment and trailer there is, in the game's order. Good until the mods are loaded again
bool modded_item(const std::string& id);                 // one of them that came with a mod

#ifndef T7_STAGING5                                      // those of staging5: addresses_staging5.h
// dirttown.exe build 8bc760ee0dcf. How each was found: RE_NOTES.md, "The logbook and what a machine does"
namespace act_at {
inline constexpr uint32_t kBook = 0x113C0, kBookRoot = 0x113C8, kBookCount = 0x113E0, kBookOn = 0x113E8;          // std::map: its head, root, count; byte: it was read
inline constexpr uint32_t kLeft = 0x10, kRight = 0x18, kKey = 0x20, kSeconds = 0x40, kTonnes = 0x48, kRecovered = 0x50;       // in its nodes
inline constexpr uint32_t kDriven = 0x15B5C, kSeat = 0x15B60, kKeys = 0x15778;           // int: the machine this player moves, walker included; 2: in control; vector of names by machine
inline constexpr uint32_t kInputs = 0x15958, kInputSize = 0xE4, kInputs4 = 57;           // floats by machine: pedal, wheel, brake, sticks, then a modded machine's own controls
inline constexpr uint32_t kWalkerKind = 0x1F41F30, kToolKind = 0x1F40140, kBodyKind = 0x1F43060, kCarrier = 0x1050;       // vtables: a figure on foot, an attachment, a hook truck's body; what carries those two
inline constexpr uint32_t kContactSlot = 0xE0, kWheels = 0x100, kPack = 0x20;            // Contact* (out, machine, wheel): how a wheel meets the ground; float in it: above 0 it packs
inline constexpr uint32_t kTranslate = 0x13BE2D0;        // const char* (english)
}  // namespace act_at
#endif
}  // namespace mm
