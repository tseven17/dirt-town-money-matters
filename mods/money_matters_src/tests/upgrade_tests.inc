// Upgrades. In tests.cpp: #include "upgrade_tests.inc" above main, upgrade_rules(); next to the other groups, and
// upgrade_exe(g); at the end of exe().
#include "../core/upgrade_rules.cpp"
#include "../game/upgrades.h"

static void upgrade_rules() {
    for (int i = 0; i < kUps; i++) {
        const Up k = (Up)i;
        CHECK(up_factor(k, 0) == 1 && up_factor(k, -3) == 1 && up_factor(k, 99) == up_factor(k, kUpLevels) && up_effect(k, 0).empty());
        for (int l = 1; l <= kUpLevels; l++) {
            const double f = up_factor(k, l);
            CHECK(f >= 0.25 && f <= 1.5001 && (up_kind(k).less ? f < up_factor(k, l - 1) : f > up_factor(k, l - 1)));
            CHECK(l == 1 || up_kind(k).price[l - 1] > up_kind(k).price[l - 2]);
        }
    }
    CHECK(up_effect(Up::Engine, 2) == "+10% engine power" && up_effect(Up::Starter, 1) == "-8% engine starting time");

    // the record, and a purchase the game never saved
    UpRecord r, q;
    CHECK(read_ups("", r) && !read_ups("something else\nlevel\tengine\t3\n", q) && q.level[0] == 0);
    up_add(r, Up::Engine, 45000); up_add(r, Up::Engine, 90000); up_add(r, Up::Brakes, 20000);
    CHECK(read_ups(write_ups(r), q) && q.level[0] == 2 && q.level[3] == 1 && q.unsaved.size() == 3 && near_(q.unsaved[1].price, 90000) && write_ups(q) == write_ups(r));
    { UpRecord s = q; CHECK(up_confirm(s) && !up_confirm(s) && s.level[0] == 2 && s.level[3] == 1 && up_drop_unsaved(s).empty()); }      // the game has written the account
    {   // the record still waits, but the note beside it says what was paid; an old note adds and takes away nothing
        UpRecord s = q, paid; paid.level[0] = 1; CHECK(up_paid(s, paid) && s.level[0] == 2 && s.unsaved.size() == 2 && !up_paid(s, paid) && up_drop_unsaved(s).size() == 2 && s.level[0] == 1 && s.level[3] == 0);
        paid.level[3] = 1; CHECK(up_paid(s, paid) && s.level[3] == 1);
    }
    CHECK(up_drop_unsaved(q).size() == 3 && q.level[0] == 0 && q.level[3] == 0 && q.unsaved.empty() && up_drop_unsaved(q).empty());
    up_undo(r, Up::Engine);
    CHECK(r.level[0] == 1 && r.unsaved.size() == 2);
    up_undo(r, Up::Speed);
    CHECK(r.level[2] == 0 && r.unsaved.size() == 2);
    for (int i = 0; i < 9; i++) up_add(r, Up::Pull, 1);
    CHECK(r.level[1] == 9 && (up_add(r, Up::Pull, 1), up_add(r, Up::Pull, 1), r.level[1] == kUpLevels) && read_ups(write_ups(r) + "level\tengine\t900\r\nlevel\tnobody\t2\nunsaved\tengine\nlevel\n\n\t\t", q) && q.level[0] == kUpLevels);
    // what 1.0 wrote: every level becomes one that does at least as much, and one that waited for the game to save is paid for by now
    CHECK(read_ups("MoneyMatters upgrades 1\nlevel\tengine\t2\nlevel\tpull\t3\nlevel\tresponse\t3\nlevel\tstarter\t1\nunsaved\tstarter\t1\t8000.00\t5\n", q) && q.level[0] == 2 && q.level[1] == 3 && q.level[4] == 5 && q.level[5] == 2);
    CHECK(read_ups(write_ups(q), r) && r.level[4] == 5 && up_drop_unsaved(q).empty() && q.level[5] == 2);

    // who may buy
    UpAsk a{kUpLevels, 0, true, true, false, 40000};
    CHECK(up_refusal(Up::Engine, a).empty());
    UpAsk b = a; b.account = 39999.99; CHECK(up_refusal(Up::Engine, b) == "$40,000 needed");
    b = a; b.account = NAN; CHECK(!up_refusal(Up::Engine, b).empty());
    b = a; b.host = 0; CHECK(!up_refusal(Up::Engine, b).empty());
    b = a; b.host = 1; b.level = 1; b.account = 1e9; CHECK(up_refusal(Up::Engine, b) == "The host allows up to level 1");
    b = a; b.level = kUpLevels; b.account = 1e9; CHECK(up_refusal(Up::Engine, b) == "Fully upgraded");
    b = a; b.known = false; CHECK(!up_refusal(Up::Engine, b).empty());
    b = a; b.real = false; CHECK(!up_refusal(Up::Engine, b).empty());
    b = a; b.busy = true; CHECK(!up_refusal(Up::Engine, b).empty());

    // numbers in memory: lent for a step, and exactly what they were after it
    float v[4] = {150000, 390000, 0, NAN};
    UpLoan t;
    bool there = true;
    auto lend = [&](double f) { t.lend(1, {{&v[0], f}, {&v[0], f}, {&v[1], 1}, {&v[2], f}, {&v[3], f}}); };
    auto back = [&] { t.give_back([&](uintptr_t) { return there; }); };
    for (int i = 0; i < 1000; i++) { lend(1.1); CHECK(near_(v[0], 165000)); back(); CHECK(v[0] == 150000); }
    CHECK(v[1] == 390000 && v[2] == 0 && std::isnan(v[3]) && !t.out());
    v[0] = 300000; lend(1.5); CHECK(near_(v[0], 450000)); back(); CHECK(v[0] == 300000);       // another mod's number is the base
    lend(1.5); v[0] = 7; back(); CHECK(v[0] == 7 && !t.out());                                  // set during the step: it stays
    v[0] = 100; lend(1.5); there = false; back(); CHECK(v[0] == 150 && t.out() == 1); lend(1.5); CHECK(v[0] == 150);   // the machine is gone: not touched, not twice
    there = true; back(); CHECK(v[0] == 100 && !t.out());
}

static void upgrade_exe(const uint8_t* g) {
    using namespace up_at;
    auto has = [&](uint32_t at, std::initializer_list<int> want) {
        int i = 0;
        for (int c : want) if (g[at + i++] != (uint8_t)c) { fails++; printf("FAIL upgrade bytes at %X\n", at); return; }
    };
    auto u32 = [&](uint32_t at) { uint32_t v; memcpy(&v, g + at, 4); return v; };
    // an instruction of n bytes that ends in this offset
    auto ends = [&](uint32_t at, int n, uint32_t off) { if (u32(at + n - 4) != off) { fails++; printf("FAIL upgrade offset at %X\n", at); } };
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
    // each kind's spec: mov rax, [rcx + holder]; add rax, spec; ret
    const auto nt = (const IMAGE_NT_HEADERS*)(g + ((const IMAGE_DOS_HEADER*)g)->e_lfanew);
    for (const Model& k : kModels) {
        uint64_t f; memcpy(&f, g + k.vtable + kSpecSlot, 8);
        const uint64_t rva = f - (uint64_t)g < 0x2000000 ? f - (uint64_t)g : f - 0x140000000;
        const uint8_t* c = rva < nt->OptionalHeader.SizeOfImage ? g + rva : nullptr;
        uint32_t spec = 0, n = 7;
        if (c && c[7] == 0x48 && c[8] == 0x83 && c[9] == 0xC0) { spec = c[10]; n = 11; }
        else if (c && c[7] == 0x48 && c[8] == 0x05) { memcpy(&spec, c + 9, 4); n = 13; }
        uint32_t holder = 0; if (c) memcpy(&holder, c + 3, 4);
        if (!c || c[0] != 0x48 || c[1] != 0x8B || c[2] != 0x81 || holder != k.holder || spec != k.spec || c[n] != 0xC3) { fails++; printf("FAIL the spec of %X\n", k.vtable); }
    }
    // the drives read it each tick
    has(0x3EACC6, {0xC5, 0xFA, 0x10, 0x40, kPower}); has(0x3EACD7, {0xC5, 0xFA, 0x10, 0x50, kRimpull}); has(0x3EAE73, {0xC5, 0xFA, 0x10, 0x40, kTopSpeed});
    has(0x373884, {0xC4, 0x41, 0x7A, 0x10, 0x51, kPower});
    has(0x3737F1, {0xC4, 0xC1, 0x52, 0x59, 0x69, kRimpull}); has(0x373803, {0xC4, 0xC1, 0x7A, 0x59, 0x41, kTopSpeed});
    has(0x3D8575, {0xC5, 0xDA, 0x59, 0x62, kTorque}); ends(0x3D8372, 8, kDiff);
    ends(0x3741BC, 8, kStroke); has(0x3EB4C9, {0xC5, 0xFA, 0x10, 0x50, kRise}); ends(0x11C0F78, 8, kStart);
    // the trucks' road block
    has(0x3D81C6, {0x48, 0x8B, 0x9C, 0x24, 0x50, 1, 0, 0}); has(0x3D8272, {0xC5, 0xFA, 0x10, 0x43, kMaxSpeed}); has(0x3D8632, {0xC5, 0xFA, 0x10, 0x43, kBrake});
    for (auto [at, kind] : {std::pair{0x5DD56Cu, 2}, {0x36BD35u, 7}}) { has(at, {0x48, 0x05}); ends(at, 6, kModels[kind].road); }
    ends(0x1E7885, 7, kModels[0].road);
    ends(0x21215A, 8, kHasRoad);                         // the machine's step picks the road drive by it
    ends(0x1BCF889, 8, kModels[0].road + kMaxSpeed);
    // the step, the rams and the seat's hydraulic speed
    for (auto [site, to] : {std::pair{rva::kStepCalls[0], rva::kStep}, {rva::kStepCalls[1], rva::kStep}, {rva::kSeatCall, rva::kSeatSettings}})
        if (g[site] != 0xE8 || rel(g, site) != to) { fails++; printf("FAIL call %X\n", site); }
    has(0x977BA1, {0x4C, 0x89, 0xF1}); has(0x11C46E3, {0x49, 0x89, 0xCD});                  // the site goes in as the first argument
    has(0x97236B, {0xC5, 0xFA, 0x11, 0xA4, 0x24}); ends(0x97236B, 9, kSeatUsual);
    has(0x972379, {0xC5, 0xFA, 0x10, 0x84, 0xB8}); ends(0x972379, 9, kSeatFirst); has(0xB82E19, {0x48, 0x83, 0xFF, kSeatKinds});
    has(0x1EE74D, {0xC5, 0xFA, 0x10, 0x43, kRamRate}); has(0x1EEB78, {0xC5, 0xFA, 0x10, 0x5B, kRamForce});
    has(0xF57290, {0x8B, 0x03}); has(0xF57292, {0xC5, 0xFB, 0x10, 0x43, 8});                 // a sale's line: the material is 32 bits wide
}
