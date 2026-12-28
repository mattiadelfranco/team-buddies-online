// scene_crates.h - what a view draws of the crates, the piles they make, the parachutes they come down with and the things
// that lie on the ground, from the battle's memory
#pragma once
#include "scene_camera.h"
#include "scene_model.h"

namespace scene {

std::vector<PlacedMesh> meshes_of_crate(u32 the_crate);    // -> crate: the crate or the pile, the Bomb Ball, the parachute over it
// -> item: none when it has no model, but a picture (hd_items.cpp)
std::vector<PlacedPart> parts_of_item(u32 the_item, const SceneCamera& camera);

}
