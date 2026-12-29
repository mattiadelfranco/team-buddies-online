// scene_items.h - what a view shows of the things that lie on the ground to be picked up, from the battle's memory
#pragma once
#include "scene.h"
#include "scene_drawing.h"
#include "scene_model.h"

namespace scene {

// -> item: none when it has no model, but a picture (hd_items.cpp)
std::vector<PlacedPart> parts_of_item(u32 the_item, const SceneCamera& camera);
void add_items(const Scene& scene, Drawing& drawing);

}
