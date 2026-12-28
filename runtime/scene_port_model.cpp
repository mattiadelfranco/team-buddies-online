// scene_port_model.cpp - finds the port's own drawing of a part of a model (scene_port_model.h)
#include "scene_port_model.h"
#include "game_records.h"
#include "hd_world.h"

namespace scene {

bool add_port_model(Drawing& drawing, const Who& who, u32 part, const Place& place, u32 a_unit) {
    constexpr int NO_SHOT = -1;                  // it was not fired by any weapon
    const u32 polygons = mesh_part::polygons(part), hash = hd_mesh_hash(polygons);
    const int number = hd_arm_painted(hd_arm_of(hash, polygons), polygons, a_unit, hash, NO_SHOT);
    if (number < 0) return false;
    Tint tint;
    hd_team_in_palette(mesh_part::picture_palette(part), tint.cloth, tint.band);
    drawing.port_model(who, place, number, tint);
    return true;
}

} // namespace scene
