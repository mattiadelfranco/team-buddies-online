// scene_things.cpp - see scene_things.h. A line for each family of things
#include "scene_things.h"
#include "scene_effects.h"

namespace scene {

void add_things(const Scene& scene, Drawing& drawing) {
    add_effects(scene, drawing);
}

}
