// scene_things.h - all that the port draws of a view from the battle's memory: a line for each family of things
#pragma once
#include "scene.h"
#include "scene_drawing.h"

namespace scene {

// To be asked while the battle's memory is the view's own
void add_things(const Scene& scene, Drawing& drawing);

}
