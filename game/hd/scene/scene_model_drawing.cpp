// scene_model_drawing.cpp - puts the parts of a thing's model in what is drawn of a view (scene_model_drawing.h)
#include "scene_model_drawing.h"
#include "game/hd/ground/hd_world.h"
#include "scene_mesh_look.h"

namespace scene {

PortModel port_model_of(const PlacedPart& part, int fired_by) {
    const u32 its_shape = hd_mesh_hash(part.polygons);
    const int ports = hd_arm_of(its_shape, part.polygons);
    const int in_its_colours = hd_arm_painted(ports, part.polygons, part.who.at, its_shape, fired_by);
    return {in_its_colours, in_its_colours != ports};
}

bool add_port_model(const PlacedPart& part, int fired_by, const Tint& tint, Drawing& drawing, double gone) {
    const PortModel model = port_model_of(part, fired_by);
    if (model.number == PortModel::NONE) return false;
    drawing.port_model(part.who, part.place, model.number, tint, gone);
    return true;
}

void add_part(const PlacedPart& part, int fired_by, Drawing& drawing) {
    if (!add_port_model(part, fired_by, {}, drawing)) add_mesh(drawing, part, {});
}

} // namespace scene
