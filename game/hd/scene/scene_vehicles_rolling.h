// scene_vehicles_rolling.h - what goes round on a vehicle that moves: its wheels and its tracks. The game's own drawing never turned a
// wheel, it only steered it: this is for the port's models, which show it, and nothing of it is in the game's memory.
#pragma once
#include "scene_model.h"

namespace scene {

// A part of a vehicle, turned as far as it has rolled if it is a wheel
Place rolled(const PlacedPart& part);
// How far a part of a vehicle has run round if it is a track, in the game's units; else 0. Slower than the ground, as the game's own
double track_gone(const PlacedPart& part);

}
