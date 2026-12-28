// scene_scenery.h - the scenery of a view: houses, trees, fences, the teams' bases and their signs
#pragma once
#include "scene.h"
#include "scene_drawing.h"
#include "scene_model.h"

namespace scene {

// The parts of the models of all the scenery there is in it. To be asked while the battle's memory is the view's own
std::vector<PlacedPart> scenery_of(const Scene& scene);
void add_scenery(const Scene& scene, Drawing& drawing);   // adds them to what is drawn, or the level's own models in their place

}
