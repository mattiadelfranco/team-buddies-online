// scene_things.h - who draws what of a battle's view. The one place where each family of things puts its own in the view's drawing.
#pragma once
#include "scene.h"
#include <unordered_set>

namespace scene {

class Drawing;

// A view begins: the battle's memory is its own, and scene says what it shows. The drawing goes out with the view's list, up to a
// picture later: a model given to it has to last until then.
void add_things(const Scene& scene, Drawing& drawing);
// Those of its things that are in the drawing: what the disc's own drawing makes of them is left out
std::unordered_set<u32> things_added(const Scene& scene);

}
