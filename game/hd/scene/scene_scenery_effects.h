// scene_scenery_effects.h - what the game draws at a thing of the scenery besides its model: the cloth on the pole of a base's
// flag, the ice around what stands frozen, the light that rises from a charger
#pragma once
#include "scene_drawing.h"
#include "scene_model.h"
#include <vector>

namespace scene {

// one: a thing of the scenery; parts: those of its model
void add_scenery_effects(u32 one, const std::vector<PlacedPart>& parts, Drawing& drawing);

}
