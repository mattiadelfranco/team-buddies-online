// scene_figures.h - the units that have no Buddy's body, animals and the few with a shape of their own: what is drawn of them
#pragma once
#include "scene.h"
#include "scene_drawing.h"
#include "scene_model.h"

namespace scene {

bool is_figure(u32 one);                       // of a unit: it is one of these
// Each part of its model as the battle's memory has it now: where it is (scene_pose.h) and in which colours
std::vector<PlacedPart> parts_of_figure(u32 one);
void add_figures(const Scene& scene, Drawing& drawing);   // adds all there are in it to what is drawn

}
