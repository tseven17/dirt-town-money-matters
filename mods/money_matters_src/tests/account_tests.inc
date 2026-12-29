// The bytes of the account and of a save on the real file.
static void account_exe(const uint8_t* g) {
    using namespace off;
    auto has = [&](uint32_t at, std::initializer_list<int> want) {
        int i = 0;
        for (int c : want) if (g[at + i++] != (uint8_t)c) { fails++; printf("FAIL account bytes at %X\n", at); return; }
    };
    auto u32 = [&](uint32_t at) { uint32_t v; memcpy(&v, g + at, 4); return v; };
    // an instruction of n bytes that ends in this offset
    auto ends = [&](uint32_t at, int n, uint32_t off) { if (u32(at + n - 4) != off) { fails++; printf("FAIL account offset at %X\n", at); } };
    // the account: the shop takes from it, the game writes it into owned.toml
    has(0xD55B38, {0xC5, 0xFB, 0x10}); ends(0xD55B38, 8, kAccount);
    has(0xD55B54, {0xC5, 0xFB, 0x5C, 0xC1, 0xC5, 0xFB, 0x11}); ends(0xD55B58, 8, kAccount);
    ends(0xD55861, 8, kAwaited);
    ends(0x97A20A, 9, kAccount); ends(0x97B7E6, 9, kAccount);
    for (int i = 0; i < 2; i++) {
        if (g[rva::kAccountCalls[i]] != 0xE8 || rel(g, rva::kAccountCalls[i]) != rva::kAccountWrite) { fails++; printf("FAIL the account is written %d\n", i); }
        if (g[rva::kSaveCalls[i]] != 0xE8 || rel(g, rva::kSaveCalls[i]) != rva::kSaves[i]) { fails++; printf("FAIL the game is saved %d\n", i); }
    }
    has(0x97A163, {0x4C, 0x89, 0xEA, 0x4C, 0x89, 0xF1}); has(0x97A16E, {0x84, 0xC0});        // (site, path), and its answer is al
    if (g[rva::kSaveEndCall] != 0xE8 || rel(g, rva::kSaveEndCall) != rva::kSaveEnd) { fails++; printf("FAIL the end of a save\n"); }
    has(0x96EF69, {0x45, 0x31, 0xC0, 0x48, 0x8D, 0x94, 0x24}); has(0x96EF74, {0x4C, 0x89, 0xF1}); has(0x96EF7C, {0x84, 0xC0});     // (site, whole, 0), and its answer is al
    has(0x96EFA8, {0x80, 0xBC, 0x24, 0x50, 0x35, 0, 0, 0}); { int32_t d; memcpy(&d, g + 0x96EFB9, 4); CHECK(!strcmp((const char*)g + 0x96EFBD + d, "saved")); }      // whole: the game says "saved"
    has(0x980C4F, {0x48, 0x89, 0xFA, 0x4C, 0x89, 0xF1});
    has(0x969EAC, {0x83, 0xF0, 1}); ends(0x969EAF, 7, kReal);            // not a test drive
    ends(0xD5AA08, 6, kEditor);                             // where a recovery costs nothing
    has(0xF57290, {0x8B, 0x03}); has(0xF57292, {0xC5, 0xFB, 0x10, 0x43, 8});                 // a sale's line: the material is 32 bits wide
}