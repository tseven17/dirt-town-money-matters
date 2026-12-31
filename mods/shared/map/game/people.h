// people.cpp: where every player is, on foot or in a vehicle, for the map and for watching. Read on the step
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace rm {
struct Walker {                                          // another player
    int player = -1;
    std::string name;
    double x = 0, z = 0;                                 // in the world
    float yaw = 0;                                       // as a vehicle's
    bool rides = false;                                  // in a vehicle, and then the place is the vehicle's
};
void people_tick(uintptr_t site);
void people_drop();
const std::vector<Walker>& walkers();                    // of the last step
// straight from the site, on the step
bool player_place(uintptr_t site, double* xyz);          // where this player is, in a vehicle or on foot. false: not known. In a frame too, while it is the site of the last step
bool player_spot(uintptr_t site, int player, double* x, double* z);     // where any player is
bool player_at(uintptr_t site, int player, double* xyz, bool* inside);  // the same with the height, and whether they are in a vehicle
bool player_inside(uintptr_t site);                      // this player is in a vehicle, as a passenger too
bool player_drives(uintptr_t site);                      // this player has the controls of a vehicle
}  // namespace rm
