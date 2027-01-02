// What Road Manager, Mini Map and Live Feed have for one another. Each works alone. When two or three of them are loaded, one of them reads the
// map and the vehicles, each does what it is for, and the others ask it: nothing is worked out twice and nothing is shown twice.
// They find each other through the chain of t7_keys.h (Everyone), and each hands over a struct of this file in Mod::offers.
//
// Frozen, as in t7_keys.h: other DLLs hold these structs, and players update one mod and not the other. Never change, reorder or remove a field. New ones
// go at the end of their struct, and are read only when its size says that they are there: T7_HAS. All of it only on the game's main thread. Where it says
// "in the frame" only while Dear ImGui makes one (ML_FRAME). Whoever calls into another DLL does it guarded: see t7_links.h.
#pragma once
#include <cstddef>
#include <cstdint>
#include <type_traits>

#define T7_HAS(p, field) ((p) && (p)->size >= offsetof(std::remove_cv_t<std::remove_reference_t<decltype(*(p))>>, field) + sizeof((p)->field))

namespace t7offers {
struct PinSpot { uint32_t size; uint64_t id; double x, z; int resource; char text[128]; };      // resource: 1, a waypoint: 0
// The map: Road Manager, or Mini Map alone. What frame() and cars() give are C++ objects of that DLL, to read and not to keep: they are good until the
// caller returns. Only who was built with the same layout (rm::kLayout in mods/shared/map/game/mapdraw.h) may look into them
struct MapOffer {
    uint32_t size, layout;
    const void* (*frame)(uintptr_t site);                    // in the frame: rm::MapFrame, the map as it is now. Asking keeps it up to date. null: nothing to show now
    const void* (*cars)(uintptr_t site);                     // std::vector<rm::Vehicle>, following every step while someone asks. null: not known
    bool (*pin)(uint64_t id, PinSpot* out);                  // a waypoint or resource by any number it ever had. false: gone
    bool (*open)(bool settings);                             // opens its window, or the page with its settings. false: it has none
    const void* (*soft)(uintptr_t site);                     // in the frame: rm::Soft (mods/shared/map/core/soft.h), where the ground is soft mud. Its first field says by which layout it was made. null: nothing to show. Asking keeps it up to date
};
// Watching: Live Feed. kind: 0 a vehicle (key), 1 a player (player), 2 a waypoint or resource (key). The texts are for the player, and stay
struct Target { int kind; uint64_t key; int player; };
struct SeenFrom { double x, y, z; float turn, tilt, lens; };
enum : int { kStop = 0, kLetGo = 1 };                        // back as with Esc; at once
struct LiveOffer {
    uint32_t size;
    bool (*on)();                                            // it can watch
    const char* (*watch)(const Target*);                     // null: on its way there. Else why not
    bool (*watching)();
    void (*stop)(int how);
    bool (*view)(SeenFrom*);                                 // where the picture is seen from. false: the player's own view
    const char* (*mini)(const Target*);                      // null: there is a mini window. Else why not
    int (*mini_count)();
    int (*mini_name)(int i, char* out, int n);               // 0: that one is not open
    bool (*mini_has)(const Target*);
    void (*mini_flash)(const Target*);
    void (*mini_close)(int i);                               // -1: all
    bool (*arranging)(int set);                              // 1, 0: start and end it. -1: only asked
    void (*ways)(int* rate, int* fast, bool write);          // pictures a second, drawn fast or in detail; read, or set and kept
    // Road Manager's window and Live Feed's pictures in the right order: begin() before anything is drawn, end() after all of it, in every frame. Live Feed then
    // leaves the mouse and the keys of the map to the caller. end: bit 0 a mini window became the full picture, bit 1 arranging has ended
    void (*begin)(uintptr_t site);
    int (*end)(uintptr_t site, bool front);
};
// The small map: Mini Map
struct SmallMap { uint32_t size; int on, at, big, far_; };    // at: 0 top left, 1 top right, 2 low left, 3 low right; big: 0 to 2; far_: 0 near to 2 far
struct SmallOffer {
    uint32_t size;
    bool (*get)(SmallMap*);
    void (*set)(const SmallMap*);                            // and it is kept
};
// How a vehicle is driven: Diff Lock and 4x4. mode: 0 2WD, 1 4x4, 2 4x4 LOW, 3 DIFF LOCK. One bit for each pair of wheels, in the order of its wheels
// air: how much of their usual pressure its tires have, 1 to 0.5; 0: nothing said. It is told also where get() says false
struct Driven { uint32_t size; int mode; uint32_t driven, locked; int held_gear; float air; };           // held_gear: 0 none
struct DriveOffer {
    uint32_t size;
    bool (*get)(uintptr_t machine, Driven*);                 // false: as it comes, nothing chosen for it, or worked out on another PC
};
// Soft ground: Mud Town. soft: 0 firm to 1 the worst mud; the rest in m. All of it as it is on this PC now, nothing to keep
struct MudSpot { uint32_t size; float soft, deep, rut; };    // deep: how far down the mud goes from the untouched ground; rut: how far this place is below that
struct MudMachine {
    uint32_t size;
    float soft, deep, rut;                                   // of its worst wheel
    int stuck;                                               // 1 while it is
    float coat;                                              // mud on it, 0 clean to 1 all over
    // since this map was loaded, for machines that this PC works out
    float in_mud, spinning, stuck_for;                       // seconds driven in mud, with wheels spinning in mud, stuck
    int times_stuck;
};
struct MudOffer {
    uint32_t size;
    int (*level)();                                          // what counts here now: 0 off, 1 light, 2 real, 3 extreme
    bool (*spot)(double x, double z, MudSpot*);              // the ground there, m in the world. false: not known, or no map
    bool (*machine)(uintptr_t machine, MudMachine*);         // false: it was never in mud
    void (*clean)(uintptr_t machine, float part);            // takes this much of the mud off, 0 to 1. Only for a machine that this PC works out
};
// Protected gravel roads: Quality of Life, later Mud Town too (mods/shared/gravel, DESIGN.md there). Exactly one protects them at any time: who wants to and has the highest rank
struct RoadOffer {
    uint32_t size;
    int version;                                             // of the agreement: 1. Another number is still asked, these fields never change
    int rank;                                                // Packed Gravel Protection counts as 30 and has no offer, Quality of Life 20, Mud Town 10
    bool (*wants)();                                         // switched on, its option on, and its places in the game taken. Says nothing about who is in charge
    void (*limits)(float* packed, float* thick, bool* tools);   // 0.97, 0.05 m, true: what this one goes by while it is in charge
    bool (*is)(uintptr_t site, int cell, float* top);        // a protected road by these limits, also below loose soil. top: how high the road itself goes, m. Not asked unless it is in charge
};
struct Offers { uint32_t size; const MapOffer* map; const LiveOffer* live; const SmallOffer* corner; const DriveOffer* drive; const MudOffer* mud; };
}  // namespace t7offers
