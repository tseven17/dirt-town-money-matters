// Pay for pulling another player's machine out of the mud, with the mod Mud Town: rescue.cpp
#pragma once
#include "addresses.h"
#include "scores.h"
#include <stdint.h>

namespace t7offers { struct MudOffer; }
namespace mm {
struct RescueRule { bool on = false; double pays = 0; };           // the host's settings
void rescue_stuck(uintptr_t site, uintptr_t driven, bool stuck, bool guest, unsigned long long ms);       // on everyone's game, a few times a second: the machine this player drives
void rescue_said(const Act&, uint64_t from);             // on the host: a guest is stuck
void rescue_tick(uintptr_t site, const t7offers::MudOffer*, const RescueRule&, unsigned long long ms);    // on the host, as often
void rescue_drop();                                      // the game is over, or the mod is switched off
void rescue_shown(const Act&);                           // the host's word that someone was pulled out

#ifndef T7_STAGING5                                      // those of staging5: addresses_staging5.h
// dirttown.exe build 8bc760ee0dcf. Chains and winch lines; tests/rope_world.cpp checks them in the game's own code
namespace rope_at {
inline constexpr uint32_t kBox = 0, kRopes = 0x10F70, kSize = 0x420;         // pointer, count
inline constexpr uint32_t kOtherEnd = 0x60, kState = 0, kKind = 8, kMachine = 0xC, kSolved = 0xCC;       // two ends; state 2: fastened; kind 1: to a machine's eye, 4: to a winch's drum; the solver's number for it
inline constexpr uint32_t kSolver = 0x4A68, kSolverBox = 0, kLines = 0xB8, kLine = 0x5E0, kParts = 0x1C0;      // pointer, +0xA0 pointer, (staging5: pointer,) +kLines the rows; in a row: pointer, count of doubles, m: how much of the line is out
}  // namespace rope_at
#endif
}  // namespace mm
