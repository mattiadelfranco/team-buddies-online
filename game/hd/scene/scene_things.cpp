// scene_things.cpp - the families of things that the port draws from the scene (scene_things.h): a line for each
#include "scene_things.h"
#include "scene.h"
#include "scene_aim.h"
#include "scene_buddies.h"
#include "scene_crates.h"
#include "scene_drawing.h"
#include "scene_dust.h"
#include "scene_effects.h"
#include "scene_figures.h"
#include "scene_items.h"
#include "scene_mesh_look.h"
#include "scene_next_crate.h"
#include "scene_rim.h"
#include "scene_scenery.h"
#include "scene_shots.h"
#include "scene_vehicles.h"

namespace scene {

PortDraws port_draws(const Thing& thing) {
    switch (thing.kind) {
    case KIND_SCENERY: return PortDraws::ITS_MODEL;
    case KIND_CRATE: case KIND_TOY: case KIND_SHOT: case KIND_VEHICLE: return PortDraws::ALL_OF_IT;
    case KIND_UNIT: return is_figure(thing.at) ? PortDraws::ITS_MODEL : PortDraws::ALL_OF_IT;
    default: return PortDraws::NOTHING;
    }
}

void add_things(const Scene& scene, Drawing& drawing) {
    forget_unseen_meshes();
    add_earth_under_rim(drawing);
    add_scenery(scene, drawing);
    add_buddies(scene, drawing);
    add_figures(scene, drawing);
    add_vehicles(scene, drawing);
    add_crates(scene, drawing);
    add_dust(scene, drawing);
    add_items(scene, drawing);
    add_shots(scene, drawing);
    add_next_crates(scene, drawing);
    add_effects(scene, drawing);
    add_aim(scene, drawing);
}

}
