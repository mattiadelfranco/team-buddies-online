// scene_port_model.h - the port's own drawing in place of a part of one of the disc's models: weapons, boots, power-ups...
#pragma once
#include "scene_drawing.h"
#include "scene_model.h"

namespace scene {

// a_unit: who holds or wears it, 0 nobody: a set of weapons may bring a look of its own for it. None: the port has no drawing for it
std::optional<PortModel> port_model_of(const PlacedPart& part, u32 a_unit);

}
