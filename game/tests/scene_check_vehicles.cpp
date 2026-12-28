// scene_check_vehicles.cpp - test harness: what the port has for a vehicle (scene_check_vehicles.h). The port draws a propeller as
// blades of its own, so that only here it is what the game makes of it: one face with a picture.
#include "scene_check_vehicles.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "game/hd/scene/scene_vehicles.h"

namespace {

const u32 PICTURE_TURNING_SLOWLY = ra(0x8011A3B8u);        // picture_place

scene::PlacedMesh picture_of(const scene::Propeller& propeller) {
    constexpr u8 PICTURE_END = 63;                         // the last of its 64 points
    const u32 picture = PICTURE_TURNING_SLOWLY;
    const s32 reach = (s32)propeller.reach;
    scene::MeshFace face = {};
    face.corner_count = 4;
    face.has_picture = true;
    scene::Mesh mesh;
    for (u32 which = 0; which < face.corner_count; which++) {
        const bool is_right = which & 1, is_low = which & 2;
        face.corners[which] = which;
        face.picture[which] = {is_right ? PICTURE_END : (u8)0, is_low ? PICTURE_END : (u8)0};
        mesh.corners.push_back({{is_right ? reach : -reach, is_low ? reach : -reach, 0}, {}});
    }
    mesh.faces.push_back(face);
    constexpr u16 MIXES_ADDING = 0x20;                     // how it would be mixed if it were seen through; the game always says it
    const scene::Look look = {(u16)(picture_place::page(picture) | MIXES_ADDING), picture_place::palette(picture), (u8)picture_place::x(picture), (u8)picture_place::y(picture), 0, false};
    return {{propeller.vehicle, 0}, propeller.place, mesh, look};
}

} // namespace

std::vector<scene::PlacedMesh> meshes_of_vehicle(u32 one) {
    std::vector<scene::PlacedMesh> meshes = scene::with_meshes(scene::parts_of_vehicle(one));
    const scene::Propeller propeller = scene::propeller_of(one);
    if (propeller.vehicle && !propeller.is_fast) meshes.push_back(picture_of(propeller));   // turning fast it is seen through
    return meshes;
}
