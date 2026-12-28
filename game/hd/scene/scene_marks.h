// scene_marks.h - the marks that float over things in a view: what a talking buddy says, the button over a seat, the order just
// given, what a pad makes. In the game they are among the effects (effects.h)
#pragma once
#include "game/hd/effects/effect_shapes.h"
#include "scene_drawing.h"

namespace scene {

// Draws that effect, if it is such a mark and the port has a drawing of it. Reads the battle's memory
bool add_mark(u32 effect, const effect_shapes::Watcher& watcher, Drawing& drawing);

}
