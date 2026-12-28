// scene_effects.h - what a view shows of the effects of a battle (Scene::effects, Scene::small_effects), drawn by the port:
// scene_effects.cpp reads each record and says what it is drawn as, effect_drawings.h has how that looks.
#pragma once
#include "scene.h"
#include "scene_drawing.h"

namespace scene {

// Reads the battle's memory, so it is asked while that is the view's own. It changes nothing there
void add_effects(const Scene& scene, Drawing& drawing);

// Not drawn here but by hd_over.cpp, over the picture: the mark over a seat, the item a pad makes, a player's order, what a
// buddy says
bool is_mark_over_a_thing(u32 effect);

}
