// scene_things.h - everything that the port draws of a view from the battle's memory, but for the ground
#pragma once
#include "scene.h"
#include "scene_drawing.h"

namespace scene {

// Asked for once the view is ready, while the battle's memory is that of the moment it shows. It changes nothing there
void add_things(const Scene& scene, Drawing& drawing);

}
