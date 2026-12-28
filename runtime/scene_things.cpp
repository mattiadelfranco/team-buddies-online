// scene_things.cpp - the families of things that the port draws from the scene (scene_things.h): a line for each
#include "scene_things.h"
#include "scene.h"
#include "scene_buddies.h"
#include "scene_crates.h"
#include "scene_drawing.h"
#include "scene_dust.h"
#include "scene_effects.h"
#include "scene_figures.h"
#include "scene_items.h"
#include "scene_mesh_look.h"
#include "scene_next_crate.h"
#include "scene_shots.h"

namespace scene {

PortDraws port_draws(const Thing& thing) {
    if (thing.kind == KIND_UNIT) return is_buddy(thing.at) || is_figure(thing.at) ? ITS_MODEL : NOTHING;
    return thing.kind == KIND_CRATE || thing.kind == KIND_TOY || thing.kind == KIND_SHOT ? ALL_OF_IT : NOTHING;
}

bool port_draws_shadow(const Thing& thing) {
    return port_draws(thing) == ALL_OF_IT || (thing.kind == KIND_UNIT && is_buddy(thing.at));
}

void add_things(const Scene& scene, Drawing& drawing) {
    forget_unseen_meshes();
    add_buddies(scene, drawing);
    add_figures(scene, drawing);
    add_crates(scene, drawing);
    add_dust(scene, drawing);
    add_items(scene, drawing);
    add_shots(scene, drawing);
    add_next_crates(scene, drawing);
    add_effects(scene, drawing);
}

}
