// scene_aim.h - what a view shows of whom its player aims at, looks at through binoculars or can heal, and the black bands while
// its camera shows something else
#pragma once
#include "scene.h"
#include "scene_drawing.h"

namespace scene {

// After everything else of the view: its marks lie over the picture
void add_aim(const Scene& scene, Drawing& drawing);

}
