// scene_things.cpp - the families of things that the port draws from the scene (scene_things.h): a line for each
#include "scene_things.h"
#include "scene.h"
#include "scene_drawing.h"
#include "scene_effects.h"
#include "scene_mesh_look.h"
#include "scene_scenery.h"
#include "scene_vehicles.h"

namespace scene {

void add_things(const Scene& scene, Drawing& drawing) {
    forget_unseen_meshes();
    add_scenery(scene, drawing);
    add_vehicles(scene, drawing);
    add_effects(scene, drawing);
}

}
