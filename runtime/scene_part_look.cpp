// scene_part_look.cpp - which drawing a part of a model gets (scene_part_look.h)
#include "scene_part_look.h"
#include "hd_world.h"
#include <algorithm>
#include <iterator>

namespace scene {
namespace {

// The number of the drawing for this part (Drawing::port_model), below 0: there is none
int drawing_of(const PlacedPart& part) {
    constexpr int BY_NO_WEAPON = -1;             // it is no shot in flight
    const u32 name = hd_mesh_hash(part.polygons);
    const int of_a_set = hd_arm_of_vehicle(name, part.who.at);
    if (of_a_set >= 0) return of_a_set;
    return hd_arm_painted(hd_arm_of(name, part.polygons), part.polygons, part.who.at, name, BY_NO_WEAPON);
}

Tint tint_of(const Look& look) {
    const HdPaletteTint in_palette = hd_palette_tint(look.picture_palette);
    Tint tint;
    std::copy(std::begin(in_palette.cloth), std::end(in_palette.cloth), tint.cloth);
    std::copy(std::begin(in_palette.band), std::end(in_palette.band), tint.band);
    tint.is_white = in_palette.is_white;
    return tint;
}

} // namespace

void add_part(Drawing& drawing, const PlacedPart& part, const MeshStyle& style) {
    const int number = part.look.is_see_through ? -1 : drawing_of(part);
    if (number >= 0) drawing.port_model(part.who, part.place, number, tint_of(part.look));
    else add_mesh(drawing, part, style);
}

} // namespace scene
