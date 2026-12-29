// scene_model_drawing.cpp - puts the parts of a thing's model in what is drawn of a view (scene_model_drawing.h)
#include "scene_model_drawing.h"
#include "game/hd/ground/hd_world.h"
#include "scene_mesh_look.h"

namespace scene {

PortModel port_model_of(const PlacedPart& part, int of_weapon) {
    const u32 its_shape = hd_mesh_hash(part.polygons);
    const int ports = hd_arm_of(its_shape, part.polygons);
    const int in_its_colours = hd_arm_painted(ports, part.polygons, part.who.at, its_shape, of_weapon);
    const bool is_of_set = in_its_colours != ports;
    if (!is_of_set && ports != PortModel::NONE && shows_pictures_of_level(part)) return {PortModel::NONE, false};
    return {in_its_colours, is_of_set};
}

bool add_port_model(const PlacedPart& part, int of_weapon, const Tint& tint, Drawing& drawing) {
    const PortModel model = port_model_of(part, of_weapon);
    if (model.number == PortModel::NONE) return false;
    drawing.port_model(part.who, part.place, model.number, tint);
    return true;
}

void add_part(const PlacedPart& part, int of_weapon, Drawing& drawing, const Tint& tint) {
    if (!add_port_model(part, of_weapon, tint, drawing)) add_mesh(drawing, part, {});
}

} // namespace scene
