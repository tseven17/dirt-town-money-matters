// Game addresses for dirttown.exe build 8bc760ee0dcf (public 0.2.0, Steam 27535554). How each was found: RE_NOTES.md.
// Another build needs all of them again; tests.cpp checks the call sites and several of the offsets on the real file.
// The beta branch staging5 has the same names in addresses_staging5.h, those of lock.h, pay.h, respawn.h, upgrades.h and watch.h too.
#pragma once
#include "builds.h"
#include <stdint.h>

#ifdef T7_STAGING5
#include "addresses_staging5.h"
#else
namespace mm {
namespace rva {
inline constexpr uint32_t kSellPoint = 0xFAACC0, kSellTruck = 0x1007B59, kBookSale = 0xF57140;   // (site, Sale*, name, load, rocks)
inline constexpr uint32_t kPeerSaleCall = 0xC25843, kPeerSale = 0xFAA130;   // (site, player, tonnes, total, crew, net id, rocks)
inline constexpr uint32_t kNetCalls[2] = {0x97AEC6, 0xC29E24}, kNetPass = 0xC28C30;              // (net, site), once a frame
inline constexpr uint32_t kSteamLink = 0x1BEC010;        // the Steam connection's vtable slot +0x30
inline constexpr uint32_t kSavePath = 0x10C9970;         // std::string* (out, site)
inline constexpr uint32_t kSaveCalls[2] = {0x97A169, 0x980C55}, kSaves[2] = {0x10E03E0, 0x10DFCE0};      // bool (site, std::string* path, ...): the main loop saves the game, now and then and on leaving
inline constexpr uint32_t kSaveEndCall = 0x96EF77, kSaveEnd = 0x10CFB80;          // bool (site, bool* whole, 0): once a frame, true when the first one's thread has come to its end
inline constexpr uint32_t kAccountCalls[2] = {0x97A21A, 0x97B7F6}, kAccountWrite = 0xB6EA10;            // (owned*, double money): writes this player's account down, right after the first and on leaving
inline constexpr uint32_t kStepCalls[2] = {0x977BAC, 0x11C46EA}, kStep = 0x11B3E80;               // (site): one whole step of the simulation; the main loop, and ticks played again
inline constexpr uint32_t kSeatCall = 0x972374, kSeatSettings = 0xB83820;   // settings* (): the main loop asks for the seat's "Hydraulic speed"
inline constexpr uint32_t kFree = 0x1CFA970;             // operator delete
inline constexpr uint32_t kLoadOf = 0x11D6880;           // int (site, net id): the load's number, -1 none
inline constexpr uint32_t kLoadMachine = 0x11D5460;      // machine* (site, load)
inline constexpr uint32_t kLoadVolumes = 0xF585C0;       // {double* m3; n; cap}* (out, site, load): m3 by material, rocks too
inline constexpr uint32_t kStepLength = 0x1D29710;       // float, s: how long a step is, 1/60 or with half-rate physics 1/30. The game sets it at its start, after this DLL is loaded
}  // namespace rva
// a line of the game's sale: 16 bytes, and the four after the number are not written: they hold whatever was there (0xF57290 reads 32 bits)
struct SalePart { uint32_t material, unused; double tonnes; };
static_assert(sizeof(SalePart) == 16);
namespace off {
// on staging5 some of these lie in objects of their own, by pointer from the site. Here they are in the site: see box() in mm.h
inline constexpr uint32_t kAccountBox = 0, kFeedBox = 0, kShopBox = 0, kStartBox = 0;
inline constexpr uint32_t kReal = 0x2BE0, kEditor = 0x10740;            // bytes: 1 in a game, 0 in the editor's test drive; 1 on the editor's own site
inline constexpr uint32_t kAccount = 0x114D0;            // double: this player's money
inline constexpr uint32_t kAwaited = 0x15B10;            // float: a delivery's price that is still to be charged
inline constexpr uint32_t kLoadedTick = 0x2BE4, kTitle = 0x5C78, kSlot = 0x5DC0, kTick = 0x174BC, kResim = 0x163BA;
inline constexpr uint32_t kMaterials = 0x31B8, kMaterialSize = 0x178, kDensity = 0xC0, kPrice = 0xC4;
inline constexpr uint32_t kMachines = 0x15760, kSimulators = 0x15C18, kCrew = 0x16328, kCrewSize = 40;
inline constexpr uint32_t kFeederOn = 0x15990, kFeeder = 0x15998, kTrucks = 0x159A0, kTruckSize = 0xF0, kTruckLoad = 0x48;
inline constexpr uint32_t kLoads = 0x16710, kLoadSize = 0x340, kLoadPos = 0x60;
inline constexpr uint32_t kBedSlot = 0x1D0;              // a machine's slot: what bed it sells from (its load first, +0x87 sells, +0x120 has one)
inline constexpr uint32_t kPosSlot = 0xF0, kWalkers = 0x15690;
inline constexpr uint32_t kPeers = 0x1460, kPeerSlot = 8, kPeerGone = 0x6A, kLinkHandle = 8;
// alike in both builds: the soil in a load by its columns (rows of kCellSize, four heights in each) and how wide and long a column is; the name in a crew row; the tonnes and money of the game's sale
inline constexpr uint32_t kCells = 0x128, kCellSize = 32, kCellSoil = 0x10, kCellWide = 0x118, kCellLong = 0x11C;
inline constexpr uint32_t kCrewName = 8, kSaleTonnes = 0x18, kSaleMoney = 0x20;
}  // namespace off
}  // namespace mm
#endif
