// Where the ground is changed in Dirt Town: 8bc760ee0dcf (public) and d92831bb5c11 (staging5). How each was found: DESIGN.md
#pragma once
#include <cstdint>

namespace road {
#ifdef T7_STAGING5
inline constexpr uint32_t kGrid = 0x1BB8, kMaterials = 0x13E8, kCount = 0x129E4, kMachines = 0x11820, kBodyWorld = 0x2C60, kRev1 = 0x920, kRev2 = 0x938;
inline constexpr uint32_t kNowCell = 0x8B6410, kPutCell = 0x8CAB60, kPlates = 0x4F1890;
inline constexpr uint32_t kStrength = 0xFE9170, kStrengthCall = 0x10121A5;
inline constexpr uint32_t kShove = 0x100C740, kShoveCalls[] = {0x1011D96, 0x1012A0D, 0x10138D3, 0x1013B95, 0xF41C57, 0xF41F9C, 0x102EA7A, 0x102F998, 0x1030FB1};      // wheels: 4, rocks: 2, tools: 3
inline constexpr uint32_t kScrape = 0x101F9B0, kScrapeCalls[] = {0xF53EB4, 0x1025AD7, 0x1025F6B};
inline constexpr uint32_t kOver = 0x18C3410, kOverCalls[] = {0x102FF4B};
// In this build the first of the two stands inside the function itself. Its results are on the stack when it asks for the cell a moment later: how low, and the middle of the box
inline constexpr uint32_t kLowCall = 0x10292A5, kLowAt = 0x3CC, kLowBox[3] = {0x130, 0x974, 0xE8};
inline constexpr uint32_t kResist = 0xFEBFB0, kResistCall = 0xE168F6;
inline constexpr uint32_t kSpin = 0x1014010, kSpinCall = 0x10183DA, kSpinIn = 0x12F80, kSpinList = 0x90;
inline constexpr uint32_t kCellAt = 0x1A39D50, kCellAtCall = 0x10195F8, kLoose = 0x6CE700, kLooseCall = 0x1019655;
inline constexpr uint32_t kMoney = 0xAB5680, kMoneyCalls[] = {0x92BFDD, 0x92C6DE}, kSavePath = 0xF95910, kFree = 0x1B24C60;
inline constexpr uint32_t kBack = 0x8C7770, kBackCall = 0xC0BD64, kLiveTiles = 0x370, kLiveMore = 0x8A8;
inline constexpr uint32_t kModded = 0x1D1CB60;
#else
inline constexpr uint32_t kGrid = 0x3978, kMaterials = 0x31B8, kCount = 0x174BC, kMachines = 0x15760, kBodyWorld = 0x4A40, kRev1 = 0x938, kRev2 = 0x950;
inline constexpr uint32_t kNowCell = 0x8F9FB0, kPutCell = 0x9149C0, kPlates = 0x4B9E60;      // (grid, cell); (grid, {cell, -1, 0}, cell); (bodies, body, {rows, count, room, ..}): its boxes, 0x80 bytes, the middle first
// How strong the ground is under a wheel: (site, cell, height there, three more). Weaker than the wheel's pressure: the cell goes down
inline constexpr uint32_t kStrength = 0x10FE320, kStrengthCall = 0x11234CF;
// Pushes what is above a height to the sides: (site, cell, height, eleven more)
inline constexpr uint32_t kShove = 0x111E110, kShoveCalls[] = {0x11230BE, 0x1123D17, 0x1124C6F, 0x1124F35, 0x106C9E7, 0x106CD2C, 0x1143B51, 0x1147F27, 0x114926E};
// Takes soil out of a cell from one height to another: (site, cell, two ints, from, to, six more; staging5 one more, an int). Rocks that roll, soil that slides
inline constexpr uint32_t kScrape = 0x113A860, kScrapeCalls[] = {0x1078044, 0x113F967, 0x113FDB5};
// Is this box of a tool over the middle of a cell, and from which height to which? (box, x, z, radius, radius, out, low*, high*, out)
inline constexpr uint32_t kOver = 0x19F0730, kOverCalls[] = {0x11436C3, 0x11483E2};
// How hard the ground holds up a tool or a part at a place, Pa: (site, x, z, height, five more)
inline constexpr uint32_t kResist = 0x11010F0, kResistCall = 0xF29F46;
// Wheels that spin dig: (site, three more), for the cells in a list of the site, 24 bytes each, the cell first
inline constexpr uint32_t kSpin = 0x11253B0, kSpinCall = 0x1128B10, kSpinIn = 0, kSpinList = 0x24598;
// Wheels and tracks rub the top of the ground away. One after the other for each cell: where it is (grid, {cell, in, part}), then how much of it is loose (rows of materials, cell)
inline constexpr uint32_t kCellAt = 0x1BE7F80, kCellAtCall = 0x1129F3A, kLoose = 0x6A44A0, kLooseCall = 0x1129F8B;
// The account goes to the disk, with each save and on leaving: (owned, double). The path of the save: std::string* (out, site)
inline constexpr uint32_t kMoney = 0xB6EA10, kMoneyCalls[] = {0x97A21A, 0x97B7F6}, kSavePath = 0x10C9970, kFree = 0x1CFA970;
// Slopes slide on the graphics card. This takes the ground back from it: (grid, eight more). Which tiles it can change, two lists in the grid: {x | z << 16}, {number}
inline constexpr uint32_t kBack = 0x911B60, kBackCall = 0xCD8204, kLiveTiles = 0x388, kLiveMore = 0x8C0;
inline constexpr uint32_t kModded = 0x1F3F870;
#endif
// the grid of the ground
inline constexpr uint32_t kWide = 0x9C, kHigh = 0xA0, kTilesWide = 0xA4, kTilesHigh = 0xA8, kCellSize = 0xAC, kOriginX = 0xBC, kOriginZ = 0xC0, kCells = 0xF0;
// for each tile of 32 x 32 cells: two counts of its changes, and how many changed cells wait. Lists are {pointer, count}
inline constexpr uint32_t kEdits = kRev1 == 0x938 ? 0x748 : 0x730;
inline constexpr uint32_t kRow = 0x178, kName = 0x20, kPackMax = 0x130;        // a row of materials: its name as {text, length}
// a machine of a mod: what its file said of it; the numbers of its bodies in the world. In the first: {rows, count} of its bodies, the name of one is {text, length}
inline constexpr uint32_t kHolder = 0x1D70, kBodyIds = 0xFC8, kBlockBodies = 0x20, kBlockBodyRow = 0x1D0, kPlateRow = 0x80;
}  // namespace road
