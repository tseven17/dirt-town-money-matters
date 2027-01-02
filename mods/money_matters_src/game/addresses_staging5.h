// Game addresses for dirttown.exe build d92831bb5c11 (staging5). Same names as in addresses.h, lock.h, pay.h, respawn.h, upgrades.h and watch.h, where the words are.
// How this build differs: DESIGN.md. tests.cpp checks the call sites and many of the offsets on the real file.
#pragma once
#include <stdint.h>

namespace mm {
namespace rva {
inline constexpr uint32_t kSellPoint = 0xE4F977, kSellTruck = 0xEC47A5, kBookSale = 0xEBF930;
inline constexpr uint32_t kPeerSaleCall = 0xB737B8, kPeerSale = 0xEC0860;
inline constexpr uint32_t kNetCalls[2] = {0x92436A, 0xB747D4}, kNetPass = 0xB73810;
inline constexpr uint32_t kSteamLink = 0x1A3E0F0;
inline constexpr uint32_t kSavePath = 0xF95910;
inline constexpr uint32_t kSaveCalls[2] = {0x930D3F, 0x92F877}, kSaves[2] = {0xFAD120, 0xFAC410};
inline constexpr uint32_t kSaveEndCall = 0x91D21E, kSaveEnd = 0xFA6820;
inline constexpr uint32_t kAccountCalls[2] = {0x92BFDD, 0x92C6DE}, kAccountWrite = 0xAB5680;
inline constexpr uint32_t kStepCalls[2] = {0x9282A6, 0x10AEFAA}, kStep = 0x109F9E0;
inline constexpr uint32_t kSeatCall = 0x921A47, kSeatSettings = 0xABDBB0;
inline constexpr uint32_t kFree = 0x1B24C60;
inline constexpr uint32_t kStepLength = 0x1B5AD90;
inline constexpr uint32_t kLoadOf = 0x10CC640;
inline constexpr uint32_t kLoadMachine = 0x10CB230;
inline constexpr uint32_t kLoadVolumes = 0xEBF500;
}  // namespace rva
struct SalePart { uint32_t material, unused; double tonnes; };       // as in the public build: 0xEBFA90 reads 32 bits
static_assert(sizeof(SalePart) == 16);
namespace off {
// objects of their own here, by pointer from the site: the player's account; the load-out's feeder and its trucks; what the shop still has to charge; how the game was started
inline constexpr uint32_t kAccountBox = 0xE018, kFeedBox = 0x11A18, kShopBox = 0x11A20, kStartBox = 0x10F0;
inline constexpr uint32_t kReal = 0x68, kLoadedTick = 0x6C;             // in kStartBox
inline constexpr uint32_t kAccount = 0x68;               // in kAccountBox
inline constexpr uint32_t kAwaited = 0x48;               // in kShopBox
inline constexpr uint32_t kFeederOn = 0x20, kFeeder = 0x28, kTrucks = 0x30, kTruckSize = 0xF0, kTruckLoad = 0x48;         // in kFeedBox
inline constexpr uint32_t kEditor = 0xD8E8, kTitle = 0x3F00, kTick = 0x129E4, kResim = 0x121C2;
inline constexpr uint32_t kSlot = 0x3FB8;                // the text itself here: const char*
inline constexpr uint32_t kMaterials = 0x13E8, kMaterialSize = 0x178, kDensity = 0xC0, kPrice = 0xC4;
inline constexpr uint32_t kMachines = 0x11820, kSimulators = 0x11B18, kCrew = 0x12130, kCrewSize = 40;
inline constexpr uint32_t kLoads = 0x12390, kLoadSize = 0x340, kLoadPos = 0x60;
inline constexpr uint32_t kBedSlot = 0x1D8;
inline constexpr uint32_t kPosSlot = 0xF8, kWalkers = 0x11750;
inline constexpr uint32_t kPeers = 0x1460, kPeerSlot = 8, kPeerGone = 0x6A, kLinkHandle = 8;
// alike in both builds: the soil in a load by its columns (rows of kCellSize, four heights in each) and how wide and long a column is; the name in a crew row; the tonnes and money of the game's sale
inline constexpr uint32_t kCells = 0x128, kCellSize = 32, kCellSoil = 0x10, kCellWide = 0x118, kCellLong = 0x11C;
inline constexpr uint32_t kCrewName = 8, kSaleTonnes = 0x18, kSaleMoney = 0x20;
}  // namespace off
namespace lock_at {
inline constexpr uint32_t kOrderCall = 0x92F6E0, kOrder = 0xEEA330;
inline constexpr uint32_t kBuyCall = 0x92FA36, kBuy = 0xCF5C50;
inline constexpr uint32_t kShopCalls[2] = {0x12369E8, 0xE2221}, kShop = 0xE1E30;
inline constexpr uint32_t kListedCalls[1] = {0x1236814}, kListed = 0xCF1AD0;            // al (site, {length, chars}* row): the board has one loop, and asks once
inline constexpr uint32_t kNoneCalls[2] = {0x123AD2D, 0x123C60A}, kTranslate = 0x12885E0;
inline constexpr uint32_t kDefaultTool = 0x5B0700, kRegistry = 0x4CC690;
inline constexpr uint32_t kCatalog = 0x5B0B30;
inline constexpr uint32_t kFind = 0x12130E0;
inline constexpr uint32_t kMine = 0xC6C5E0;
inline constexpr uint32_t kWorn = 0xC68640, kRowOf = 0xC68850;           // kRowOf: const char* (site, machine), see row_name() in mm.h
inline constexpr uint32_t kModsAge = 0x1B4AB78;
inline constexpr uint32_t kOwned = 0, kPlayer = 0x11B14;                 // kOwned: at the head of kAccountBox
inline constexpr uint32_t kWearing = 0x20, kBring = 0x40, kMachine = 0x48, kFresh = 0x4C;
inline constexpr uint32_t kCatalogRow = 0x20, kShown = 8, kKind = 0x18, kStock = 0x22;
}  // namespace lock_at
namespace pay_at {
inline constexpr uint32_t kOwnCall = 0xEBF992, kPeerCall = 0xEC0A3C, kShare = 0x748A60;
inline constexpr uint32_t kCrewCount = 0x12138;
inline constexpr uint32_t kMoney = 0x68, kEarned = 0xB8;                 // in kAccountBox
}  // namespace pay_at
namespace rope_at {
inline constexpr uint32_t kBox = 0xDF60, kRopes = 0, kSize = 0x420;
inline constexpr uint32_t kOtherEnd = 0x60, kState = 0, kKind = 8, kMachine = 0xC, kSolved = 0xCC;
inline constexpr uint32_t kSolver = 0x2C88, kSolverBox = 1, kLines = 0xB8, kLine = 0x5E0, kParts = 0x1C0;
}  // namespace rope_at
namespace respawn_at {
inline constexpr uint32_t kAskCall = 0x92C4D8, kAsk = 0x118F230;
inline constexpr uint32_t kClass = 0xC68850;             // as lock_at::kRowOf
inline constexpr uint32_t kAway = 0xCF8140;
inline constexpr uint32_t kTaskHolds = 0xC6BB50;
inline constexpr uint32_t kFee = 0x1198, kFreeWithin = 0x119C;
inline constexpr uint32_t kPaid = 0xC0;                  // in kAccountBox
inline constexpr uint32_t kToStation = 0x42;
}  // namespace respawn_at
namespace up_at {
inline constexpr uint32_t kAccount = off::kAccount, kAwaited = off::kAwaited, kReal = off::kReal, kEditor = off::kEditor;       // each in its box
inline constexpr uint32_t kSpecSlot = 0x28;
// in a Spec: 0x38 bytes came in before the torque
inline constexpr uint32_t kTorque = 0x98, kRimpull = 0xA4, kPower = 0xA8, kTopSpeed = 0xAC, kRise = 0xB4, kStroke = 0xBC, kStart = 0x11C, kDiff = 0x180;
inline constexpr uint32_t kBrake = 8, kMaxSpeed = 0xC;
struct Model { uint32_t vtable, holder, spec, road; };
inline constexpr uint32_t kModded = 0x1D1CB60;
inline constexpr uint32_t kHasRoad = 0x1150;
inline constexpr Model kModels[] = {
    {kModded, 0x1D70, 0xA0, 0x1110},
    {0x1D1DFB0, 0x10A0, 0x70, 0},                     // bulldozer
    {0x1D1E650, 0x10A0, 0, 0x448},                    // trucks
    {0x1D1E970, 0x1058, 0, 0},                        // feeder
    {0x1D1EC90, 0x11C8, 0x3D0, 0},                    // tracked carrier
    {0x1D1EFB0, 0x1210, 0, 0},                        // loaders
    {0x1D1FE00, 0x10A0, 0, 0},                        // hauler
    {0x1D207F0, 0x1060, 0, 0x404},                    // hook truck
    {0x1D20B90, 0x10A0, 0, 0},                        // compactor
    {0x1D20EB0, 0x1640, 0, 0},                        // excavator
};
inline constexpr uint32_t kRams = 0x38, kRamSize = 0x100, kRamRate = 0x68, kRamForce = 0x6C;
inline constexpr uint32_t kDozer = 0x1D1DFB0, kCarrier = 0x1D1EC90, kExcavator = 0x1D20EB0, kLoader = 0x1D1EFB0, kFeederKind = 0x1D1E970;
struct Arm { uint32_t vtable, at; bool force; };
inline constexpr Arm kArms[] = {
    {kDozer, 0x4B4, false}, {kDozer, 0x508, false}, {kDozer, 0x510, false}, {kDozer, 0x520, true}, {kDozer, 0x524, true}, {kDozer, 0x528, true},
    {kCarrier, 0x894, false}, {kFeederKind, 0xA6C, false},
    {kExcavator, 0x960, true}, {kExcavator, 0x964, true}, {kExcavator, 0x968, true},
    {kLoader, 0x890, true}, {kLoader, 0x89C, true},
};
inline constexpr uint32_t kSeatFirst = 0xEC, kSeatKinds = 13, kSeatUsual = 0x3B0;
}  // namespace up_at
namespace act_at {
inline constexpr uint32_t kBook = 0xDFC8, kBookRoot = 0xDFD0, kBookCount = 0xDFE8, kBookOn = 0xDFF0;
inline constexpr uint32_t kLeft = 0x10, kRight = 0x18, kKey = 0x20, kSeconds = 0x40, kTonnes = 0x48, kRecovered = 0x50;
inline constexpr uint32_t kDriven = 0x11A4C, kSeat = 0x11A50, kKeys = 0x11838;          // kKeys: the texts themselves, see row_name() in mm.h
inline constexpr uint32_t kInputs = 0x11A00, kInputSize = 0xE8, kInputs4 = 57, kNewInput = 11;          // a float came in at +0x2C: it is left out, so that the numbers of the others stay
inline constexpr uint32_t kWalkerKind = 0x1D1F2D0, kToolKind = 0x1D1D3F0, kBodyKind = 0x1D204A0, kCarrier = 0x1060;
inline constexpr uint32_t kContactSlot = 0xE8, kWheels = 0xF88, kPack = 0x20;
inline constexpr uint32_t kTranslate = 0x12885E0;
}  // namespace act_at
}  // namespace mm
