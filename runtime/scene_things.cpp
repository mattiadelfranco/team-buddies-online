// scene_things.cpp - the families of things that the port draws from the scene (scene_things.h): a line for each
#include "scene_things.h"
#include "scene.h"
#include "scene_buddies.h"
#include "scene_drawing.h"

namespace scene {

void add_things(const Scene& scene, Drawing& drawing) {
    add_buddies(scene, drawing);
}

std::unordered_set<u32> things_added(const Scene& scene) {
    std::unordered_set<u32> added;
    for (const Thing& thing : scene.things)
        if (thing.kind == KIND_UNIT && is_buddy(thing.at)) added.insert(thing.at);
    return added;
}

}
