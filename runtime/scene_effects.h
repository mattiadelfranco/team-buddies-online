// scene_effects.h - what a view shows of the effects of a battle (Scene::effects, Scene::small_effects), drawn by the port:
// scene_effects.cpp reads each record and says what it is drawn as, effect_drawings.h has how that looks.
// The marks over things (hd_over_has) are not among them.
#pragma once
#include "scene.h"
#include "scene_drawing.h"

namespace scene {

// Reads the battle's memory, so it is asked while that is the view's own. It changes nothing there
void add_effects(const Scene& scene, Drawing& drawing);

}
