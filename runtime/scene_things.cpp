// scene_things.cpp - all that the port draws of a view (scene_things.h)
#include "scene_things.h"
#include "scene_mesh_look.h"
#include "scene_scenery.h"

namespace scene {

void add_things(const Scene& scene, Drawing& drawing) {
    forget_unseen_meshes();
    add_scenery(scene, drawing);
}

}
