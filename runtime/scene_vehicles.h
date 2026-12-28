// scene_vehicles.h - what is drawn of the vehicles and turrets of a scene (scene.h): the parts of their models where they are in
// the world, their propellers and their shadows. All of it is read from the battle's memory.
#pragma once
#include "scene_model.h"

namespace scene {

struct Scene;
class Drawing;

// All that is drawn of them, for scene_things.cpp
void add_vehicles(const Scene& scene, Drawing& drawing);

// The parts of a vehicle's model, and the head of who rides it where the vehicle itself shows that: on a walker
std::vector<PlacedPart> parts_of_vehicle(u32 one);

// A propeller: a flat round picture, whose middle is where its place is and which lies in the plane of its x and y
struct Propeller {
    u32 vehicle = 0;                           // -> its record, 0: the vehicle has none
    Place place;
    double reach = 0;                          // from its middle to the tip of a blade, in the game's units
    bool is_fast = false;                      // its blades are no more than a smear
};
Propeller propeller_of(u32 one);

// The darkness of the shadow under a vehicle: 1 is a whole one's, 0 is none, which it has near the ground and high above it
float shadow_of_vehicle(u32 one);

}
