// scene_things.cpp - the families of things that the port draws from the scene (scene_things.h): a line for each
#include "scene_things.h"
#include "scene.h"
#include "scene_drawing.h"
#include "scene_figures.h"
#include "scene_mesh_look.h"

namespace scene {

bool port_draws(const Thing& thing) { return thing.kind == KIND_UNIT && is_figure(thing.at); }

void add_things(const Scene& scene, Drawing& drawing) {
    forget_unseen_meshes();
    add_figures(scene, drawing);
}

}
