// What a mod of ours costs: it times its own tick, its own frame and its own work in hooks, and shows the sums to who asks. Better Optimizer reads them for its
// list "What takes time". Nobody needs Better Optimizer, and it needs none of the others: a mod without this file is only not listed by name.
//
// A mod says "I am here" by exporting one function, T7CostTable. Better Optimizer finds our mods through t7keys::Everyone() and asks each for that function.
// No files, no messages, no threads, no memory: a table in the DLL, two looks at the clock for each call (together about 0.05 us).
//
// In a mod, in the one .cpp with DllMain (three lines):
//     #include "../../shared/t7_cost.h"                                          // the path from the mod's game folder
//     T7_COST("grade_sticks_plus")                                               // outside of any namespace. The mod's id, as MOD
//     ml->Subscribe(MOD, ML_TICK, (void*)&t7cost::Tick<&OnTick>);                // was (void*)&OnTick
//     ml->Subscribe(MOD, ML_FRAME, (void*)&t7cost::Frame<&OnFrame>);             // was (void*)&OnFrame
// Work in a hook, only where it does more than look at a few numbers. The game's own function that the hook calls stays outside:
//     const long long t = t7cost::Start(); ...our work...; t7cost::Stop(t);
// Never inside the tick or the frame of the mod: that time would count twice.
//
// Frozen: other DLLs hold Table. New fields go at its end and are read only when size says that they are there.
#pragma once
#include <windows.h>
#include <cstddef>
#include <cstdint>

namespace t7cost {
enum Kind : int { kTick, kFrame, kHook, kKinds };
struct Sum { volatile long long ticks, calls, longest; };        // of the clock (QueryPerformanceCounter). longest: one call, since somebody set it to 0
struct Table {
    uint32_t size, version;                                      // sizeof(Table); 1
    const char* id;                                              // the mod's folder name
    Sum sum[kKinds];
};
using TableFn = Table* (*)();
inline Table g_table = {sizeof(Table), 1, "", {}};
inline bool g_off;                                               // the player turned this mod off (t7_keys.h sets it): it has no table then, as if it were not installed
inline long long Start() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
inline void Add(Sum& s, long long took) { s.ticks = s.ticks + took; s.calls = s.calls + 1; if (took > s.longest) s.longest = took; }      // the game's main thread only
inline void Stop(long long from) {                               // hooks can run on any thread
    Sum& s = g_table.sum[kHook]; const long long took = Start() - from;
    InterlockedExchangeAdd64(&s.ticks, took); InterlockedIncrement64(&s.calls); if (took > s.longest) s.longest = took;
}
template <auto F> void Tick(uintptr_t site) { const long long t = Start(); F(site); Add(g_table.sum[kTick], Start() - t); }
template <auto F> void Frame(uintptr_t site) { const long long t = Start(); F(site); Add(g_table.sum[kFrame], Start() - t); }
}  // namespace t7cost
#define T7_COST(mod_id) extern "C" __declspec(dllexport) t7cost::Table* T7CostTable() { t7cost::g_table.id = mod_id; return t7cost::g_off ? nullptr : &t7cost::g_table; }
