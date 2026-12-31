// Where the sounds are in Dirt Town. How each was found: DESIGN.md. tests/sound_test.cpp looks each one up in both exes.
#pragma once
#include <cstdint>
namespace snd::ad {
#ifndef T7_STAGING5                                     // public build 8bc760ee0dcf
// calls
inline constexpr uint32_t kGatherCall = 0xBB4355, kGather = 0xBA2C50;   // void (sound, site, camera, float seconds, out): once a frame, what every machine sounds like now. The game holds its sound lock
inline constexpr uint32_t kOutCall = 0xBAE005, kOut = 0x1438710;        // bool (stream, const float*, int bytes): the finished sound on its way out, up to 32 frames at a time. The same lock is held
// the sound object. A row for each machine, in the order of the machines
inline constexpr uint32_t kRowSize = 0x1B60, kRowHits = 0x738, kRowHornStarts = 0x1AA0, kRowHornHeld = 0x1AA4;
// site
inline constexpr uint32_t kMachines = 0x15760;                          // {machine**, count}
inline constexpr uint32_t kHornHeld = 0x15D80, kHornStarts = 0x15D98;   // bytes, ints, one for each machine: those that other players drive; all
inline constexpr uint32_t kOwnHorn = 0x1EE30;                           // byte, byte, int at +4: the player's own horn key
inline constexpr uint32_t kSims = 0x15C18, kPlayer = 0x15C14, kDriven = 0x15B5C, kSeated = 0x15B60, kReplay = 0x163BA;
// machine
inline constexpr uint32_t kLoops = 0x21A4, kHits = 0x21B4, kHitCount = 0x21D4;           // what its render script asked for: four floats; the last eight hits, how many so far
inline constexpr uint32_t kVoices = 0x1FD0, kLoopNameSize = 0x70;   // in its item: the voice rows {loop rows, count}; the name comes first in a row
inline constexpr uint32_t kFormat2 = 0x1F3F870;
#else                                                   // beta branch staging5, build d92831bb5c11
inline constexpr uint32_t kGatherCall = 0xB21AAE, kGather = 0xAF16E0;
inline constexpr uint32_t kOutCall = 0xAFBF75, kOut = 0x130D2F0;
inline constexpr uint32_t kRowSize = 0x1BA0, kRowHits = 0x760, kRowHornStarts = 0x1AE0, kRowHornHeld = 0x1AE4;
inline constexpr uint32_t kMachines = 0x11820;
inline constexpr uint32_t kHornHeld = 0x11C80, kHornStarts = 0x11C98;
inline constexpr uint32_t kOwnHorn = 0x12B38;
inline constexpr uint32_t kSims = 0x11B18, kPlayer = 0x11B14, kDriven = 0x11A4C, kSeated = 0x11A50, kReplay = 0x121C2;
inline constexpr uint32_t kLoops = 0x245C, kHits = 0x246C, kHitCount = 0x248C;
inline constexpr uint32_t kVoices = 0x2130, kLoopNameSize = 0xB0;
inline constexpr uint32_t kFormat2 = 0x1D1CB60;
#endif
// the same in both
inline constexpr uint32_t kVolume = 0, kMuted = 0x1AD0, kBuffer = 0xDC98, kRows = 0x1B78, kRowCount = 0x1B80, kRowLoops = 0x63C, kRowLoopSize = 0xC;
inline constexpr uint32_t kEye = 0, kYaw = 0x20, kTilt = 0x24;          // camera: three doubles, floats
inline constexpr uint32_t kItem = 0x1D70, kHitName = 0x38;                // of a format 2 machine: its item; in its voices the [[klonk]] row's name
inline constexpr int kLoopMost = 4, kHitRing = 8;
}  // namespace snd::ad
