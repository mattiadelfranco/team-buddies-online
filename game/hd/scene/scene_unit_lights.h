// scene_unit_lights.h - the lights that a Buddy has round it: a shield, the light of a mighty one, and those of two power-ups
#pragma once
#include "game/hd/effects/effect_shapes.h"
#include "scene_buddies.h"

namespace scene {

// All of them, for one that is seen
void add_lights_of_buddy(u32 buddy, const std::vector<BuddyPiece>& pieces, const effect_shapes::Watcher& watcher, Drawing& drawing);
// Those of its body alone, where that is
void add_lights_of_body(u32 buddy, const Place& body, const effect_shapes::Watcher& watcher, Drawing& drawing);

}
