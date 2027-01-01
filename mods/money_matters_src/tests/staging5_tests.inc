// The same as exe() in tests.cpp with its account_exe(), lock_exe() and the others, for build d92831bb5c11: what the DLL relies on in the real file.
static void exe(const char* path) {
    using namespace rva; using namespace off;
    auto g = (const uint8_t*)LoadLibraryExA(path, nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!g) { fails++; printf("cannot map the exe (%lu)\n", GetLastError()); return; }
    for (auto [site, to] : {
        std::pair{kSellPoint, kBookSale}, {kSellTruck, kBookSale}, {kPeerSaleCall, kPeerSale}, {kNetCalls[0], kNetPass},
        {kNetCalls[1], kNetPass}, {kSaveCalls[0], kSaves[0]}, {kSaveCalls[1], kSaves[1]}, {kSaveEndCall, kSaveEnd},
        {kAccountCalls[0], kAccountWrite}, {kAccountCalls[1], kAccountWrite}, {kStepCalls[0], kStep}, {kStepCalls[1], kStep},
        {kSeatCall, kSeatSettings}, {lock_at::kOrderCall, lock_at::kOrder}, {lock_at::kBuyCall, lock_at::kBuy}, {lock_at::kShopCalls[0], lock_at::kShop},
        {lock_at::kShopCalls[1], lock_at::kShop}, {lock_at::kListedCalls[0], lock_at::kListed}, {lock_at::kNoneCalls[0], lock_at::kTranslate}, {lock_at::kNoneCalls[1], lock_at::kTranslate},
        {0x1234570, lock_at::kDefaultTool}, {0x1234538, lock_at::kRegistry}, {0xC6C606, lock_at::kCatalog}, {0x1239671, lock_at::kFind},
        {0xEE9421, lock_at::kMine}, {0xEE94F3, lock_at::kWorn}, {0xEE951F, lock_at::kRowOf}, {pay_at::kOwnCall, pay_at::kShare},
        {pay_at::kPeerCall, pay_at::kShare}, {respawn_at::kAskCall, respawn_at::kAsk}, {0xCF892E, respawn_at::kClass}, {0xCF89EB, respawn_at::kAway},
        {0xCF894C, respawn_at::kTaskHolds}, {0xEBF884, kLoadVolumes}, {0xEC67D2, 0x3D57B0}})
        if (g[site] != 0xE8 || rel(g, site) != to) { fails++; printf("FAIL call %X\n", site); }
    CHECK(std::fabs(*(const float*)(g + kStepLength) - 1 / 60.f) < 1e-7f);
    // the numbers as the game's own code has them: where, in how many bytes, which
    static const struct { uint32_t at; int bytes; uint32_t is; } numbers[] = {
        {0xEBF961, 4, pay_at::kCrewCount}, {0xEBF99A, 4, kAccountBox}, {0xEBF9A9, 1, pay_at::kMoney}, {0xEBF9AE, 4, pay_at::kEarned},
        {0xEBF9E4, 4, kMaterials}, {0xEBFAAE, 4, kMaterialSize}, {0xEC0A44, 4, kAccountBox}, {0xEC0A58, 1, pay_at::kMoney},
        {0xEC0A5D, 4, pay_at::kEarned}, {0xCF62B5, 1, kAccount}, {0xCF62CE, 1, kAccount}, {0xCF5C76, 4, kAccountBox},
        {0xCF5EFA, 4, kShopBox}, {0xCF5F06, 1, kAwaited}, {0x9193CF, 1, kReal}, {0xCF8A9A, 4, kEditor},
        {0xCF8AB6, 4, respawn_at::kFee}, {0xCF8A02, 4, respawn_at::kFreeWithin}, {0xCF8AEF, 4, respawn_at::kPaid}, {0xEC617B, 1, kFeeder},
        {0x10CC661, 4, kMachines}, {0xF95918, 4, kSlot}, {0xE8D420, 4, kTitle}, {0x10E5B4F, 4, act_at::kBookOn},
        {0x10E5B5C, 4, kResim}, {0x10E5B8F, 4, act_at::kSeat}, {0x10E5B9C, 4, act_at::kDriven}, {0x10E5BD5, 4, act_at::kKeys},
        {0x10E5BDC, 4, act_at::kBookRoot}, {0x10E5BE3, 4, act_at::kBook}, {0x10E5DF1, 1, act_at::kSeconds}, {0x10AB697, 4, act_at::kInputSize},
        {0x10AB69E, 4, act_at::kInputs}, {0xB738E4, 4, kPeers}, {0xB50626, 1, kPeerGone}, {0xEBF52E, 4, kLoads},
        {0x10CD3D5, 4, kLoadSize}, {0x10CD3E4, 1, kLoadPos}, {0x42B1AA, 4, up_at::kPower}, {0x42B1BE, 4, up_at::kRimpull},
        {0x42B2E7, 4, up_at::kTopSpeed}, {0x39ED4F, 4, up_at::kPower}, {0x39ECB6, 4, up_at::kRimpull}, {0x39ECCB, 4, up_at::kTopSpeed},
        {0x39F670, 4, up_at::kStroke}, {0x42B96D, 4, up_at::kRise}, {0x417324, 4, up_at::kDiff}, {0x10AB606, 4, up_at::kStart},
        {0x4174A2, 4, up_at::kTorque}, {0x41723C, 1, up_at::kMaxSpeed}, {0x5F836E, 4, up_at::kModels[2].road}, {0x39493C, 4, up_at::kModels[7].road},
        {0x1A1C4BD, 4, up_at::kModels[0].road + up_at::kMaxSpeed}, {0x1EC1F2, 4, up_at::kHasRoad}, {0x1D5929, 1, up_at::kRamRate}, {0x1D5B03, 1, up_at::kRamForce},
        {0x921A43, 4, up_at::kSeatUsual}, {0x921A59, 4, up_at::kSeatFirst}, {0xABCE92, 4, up_at::kSeatFirst}, {0xABCE9D, 1, up_at::kSeatKinds},
        {0x31062C, 4, up_at::kArms[8].at}, {0x31064F, 4, up_at::kArms[9].at}, {0x31066B, 4, up_at::kArms[10].at}, {0x304F4A, 4, up_at::kArms[7].at},
        {0x3ED02A, 4, up_at::kArms[11].at}, {0x3ED5F1, 4, up_at::kArms[12].at}, {0x37794C, 4, act_at::kWheels}, {0xCF1ADF, 4, kAccountBox},
        {0x41762F, 1, up_at::kBrake}, {0x1060643, 4, kStartBox}, {0x1060649, 1, kLoadedTick}, {0xEC60C0, 4, kFeedBox},
        {0xEC60C8, 1, kFeederOn}, {0xEC656E, 1, kTrucks}, {0xEC6577, 4, kTruckSize}, {0xEC65D6, 1, kTruckLoad},
        {0x1236A2B, 1, 0x48}, {0xEE8848, 4, lock_at::kPlayer}, {0x9196FC, 4, act_at::kBookCount}, {0x92DF04, 4, kTick},
        {0xEBF95E + 3, 4, kCrew + 8},
        {0xEBF980, 1, kSaleMoney}, {0xEBF9D1, 1, kSaleTonnes}, {0xF01363, 1, kCrewSize}, {0xF01389, 1, kCrewName},
        {0xEC67CE, 4, 0x108}, {0x3D57C4, 1, kCells - 0x108}, {0x3D57B7, 1, 5}, {0x3D57F9, 1, kCellSoil}, {0x3D594A, 1, kCellWide - 0x108}, {0x3D5950, 1, kCellLong - 0x108},          // the soil in a load: from 0x108 on
    };
    for (auto& n : numbers) { uint32_t v = 0; memcpy(&v, g + n.at, n.bytes); if (v != n.is) { fails++; printf("FAIL %X is %X, not %X\n", n.at, v, n.is); } }
    auto has = [&](uint32_t at, std::initializer_list<int> want) {
        int i = 0;
        for (int c : want) if (g[at + i++] != (uint8_t)c) { fails++; printf("FAIL bytes at %X\n", at); return; }
    };
    has(0x9193C2, {0x83, 0xF0, 1});                                  // kReal: not a test drive
    has(0xEBFA90, {0x8B, 0x03, 0xC5, 0xFB, 0x10, 0x43, 8});          // a sale's line: the material is 32 bits wide
    has(0x91D210, {0x45, 0x31, 0xC0, 0x48, 0x8D, 0x94, 0x24}); has(0x91D21B, {0x48, 0x89, 0xF9, 0xE8}); has(0x91D223, {0x84, 0xC0});     // the end of a save: (site, whole, 0), and its answer is al
    has(0x91D24F, {0x80, 0xBC, 0x24, 0x90, 0x32, 0, 0, 0}); { int32_t d; memcpy(&d, g + 0x91D260, 4); CHECK(!strcmp((const char*)g + 0x91D264 + d, "saved")); }      // whole: the game says "saved"
    // the shop and the lists
    has(0x12369ED, {0x48, 0x8B, 0x30, 0x48, 0x8B, 0x40, 0x08});      // the board reads pointer and count, and keeps the rows
    has(0x1236A28, {0x48, 0x83, 0xC6, 0x48}); has(0x1236A31, {0x4C, 0x8B, 0x66, 0x08, 0x4C, 0x8B, 0x2E});      // rows of 0x48 that begin with their id
    has(0x1236819, {0x84, 0xC0});                                    // only al counts
    has(0xCF1AE3, {0x48, 0x8B, 0x32, 0x48, 0x8B, 0x6A, 0x08});       // kListed's row: the length, then the chars
    has(0xCF1B0C, {0x4C, 0x8B, 0x6B, 0x28}); has(0xCF1B1F, {0x48, 0x8B, 0x53, 0x20});          // against a node's: length at +0x28, chars at +0x20
    has(0xCF1AEA, {0x48, 0x8B, 0x5F, 0x10}); has(0xCF1AF7, {0x48, 0x83, 0xC7, 0x08});          // what the player owns is at the head of the account: root at +0x10, end at +8
    has(0xCF62BD, {0x48, 0x40}); has(0xE22F3, {0x41, 0x40});         // a row's price
    has(0xCF5F07, {0xC5, 0xF8, 0x2F, 0xC8, 0x0F, 0x87});             // a purchase waits for a delivery that is not paid
    has(0x5B0C16, {0x41, 0xB8, 0x40, 0x04, 0, 0});                   // the catalog: 0x22 rows of 0x20 are the game's own
    has(0xC6C690, {0x41, 0x80, 0x7F, 0x18, 0x03});                   // the kind
    has(0xC68763, {0xB8, 0xFF, 0xFF, 0xFF, 0xFF});                   // no attachment on: -1
    auto points = [&](uint32_t at, int n, uint32_t to) { int32_t d; memcpy(&d, g + at + n - 4, 4); if (at + n + d != to) { fails++; printf("FAIL address at %X\n", at); } };
    points(0x4BAF4F, 7, lock_at::kModsAge); points(0xE1E3E, 7, 0x1E3E570);
    // a request: "bring", to the station, "new", which machine, what it is to wear
    has(0xEEA3FA, {0x80, 0x7B, 0x40, 0}); has(0xEEA40B, {0x80, 0x7B, 0x42, 0}); has(0xEEA45B, {0x80, 0x7B, 0x4C, 0}); has(0xEEA465, {0x44, 0x8B, 0x4B, 0x48}); has(0xEEA416, {0x4C, 0x8B, 0x53, 0x20});
    has(0x12307E2, {0xC6, 0x84, 0x24, 0x92, 2, 0, 0, 1});            // RESPAWN sets "to the station"
    // respawning
    has(respawn_at::kAskCall + 5, {0x83, 0xF8, 0x02});               // 2: cancel
    has(0x924587, {0xC7, 0x84, 0x24, 0x54, 0x0E, 0, 0, 3}); has(0x9268E2, {0xC7, 0x84, 0x24, 0x54, 0x0E, 0, 0, 2}); has(0x925319, {0x83, 0xBC, 0x24, 0x54, 0x0E, 0, 0, 1});      // why: 3 the station fell off, 2 this player did, 1 asked
    has(0x118F663, {0x83, 0xFB, 0x03});                              // the window's cancel: 2, or 3 when the station is lost
    // each kind's spec: mov rax, [rcx + holder]; add rax, spec; ret
    const auto nt = (const IMAGE_NT_HEADERS*)(g + ((const IMAGE_DOS_HEADER*)g)->e_lfanew);
    auto slot = [&](uint32_t table, uint32_t o) { uint64_t f; memcpy(&f, g + table + o, 8); return (uint32_t)(f - (uint64_t)g < 0x2000000 ? f - (uint64_t)g : f - 0x140000000); };
    for (const up_at::Model& k : up_at::kModels) {
        const uint32_t at = slot(k.vtable, up_at::kSpecSlot);
        const uint8_t* c = at < nt->OptionalHeader.SizeOfImage ? g + at : nullptr;
        uint32_t spec = 0, n = 7, holder = 0;
        if (c && c[7] == 0x48 && c[8] == 0x83 && c[9] == 0xC0) { spec = c[10]; n = 11; }
        else if (c && c[7] == 0x48 && c[8] == 0x05) { memcpy(&spec, c + 9, 4); n = 13; }
        if (c) memcpy(&holder, c + 3, 4);
        if (!c || c[0] != 0x48 || c[1] != 0x8B || c[2] != 0x81 || holder != k.holder || spec != k.spec || c[n] != 0xC3) { fails++; printf("FAIL the spec of %X\n", k.vtable); }
    }
    // how a wheel meets the ground: a plain one, a roller's drum
    CHECK(slot(up_at::kModded, act_at::kContactSlot) == 0x1B2650 && slot(0x1D20B90, act_at::kContactSlot) == 0x377940);
    has(act_at::kTranslate, {0x56, 0x53, 0x48, 0x83, 0xEC, 0x48});
    has(0xB7387D, {0x41, 0x80, 0xBC, 0x24, 0xA4, 0x1B, 0, 0, 0});    // the net pass is the function we read
}
