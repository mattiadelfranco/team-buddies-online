// scene_things.cpp - the families of things that the port draws from the scene (scene_things.h): a line for each
#include "scene_things.h"
#include "scene_effects.h"

namespace scene {

void add_things(const Scene& scene, Drawing& drawing) {
    add_effects(scene, drawing);
}

}
