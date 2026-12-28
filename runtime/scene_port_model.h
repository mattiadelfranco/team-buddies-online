// scene_port_model.h - the port's own drawing in place of a part of one of the disc's models: weapons, boots, power-ups...
#pragma once
#include "scene_drawing.h"

namespace scene {

// part: -> mesh_part. a_unit: who holds or wears it, 0 nobody: a set of weapons may bring a look of its own for it.
// False: the port has no drawing for this one, and nothing was added.
bool add_port_model(Drawing& drawing, const Who& who, u32 part, const Place& place, u32 a_unit);

}
