// scene_port_model.cpp - finds the port's own drawing of a part of a model (scene_port_model.h)
#include "scene_port_model.h"
#include "hd_world.h"

namespace scene {

bool add_port_model(Drawing& drawing, const PlacedPart& part, u32 a_unit) {
    constexpr int NO_SHOT = -1;                  // it was not fired by any weapon
    const u32 hash = hd_mesh_hash(part.polygons);
    const int number = hd_arm_painted(hd_arm_of(hash, part.polygons), part.polygons, a_unit, hash, NO_SHOT);
    if (number < 0) return false;
    Tint tint;
    hd_team_in_palette(part.look.picture_palette, tint.cloth, tint.band);
    drawing.port_model(part.who, part.place, number, tint);
    return true;
}

} // namespace scene
