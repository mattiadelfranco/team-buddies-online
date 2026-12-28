// scene_figures.h - the units that have no Buddy's body, animals and the few with a shape of their own: what is drawn of them
#pragma once
#include "scene_model.h"

namespace scene {

bool is_figure(u32 one);                       // of a unit: it is one of these
// Each part of its model as the battle's memory has it now: where it is (scene_pose.h) and in which colours
std::vector<PlacedPart> parts_of_figure(u32 one);

}
