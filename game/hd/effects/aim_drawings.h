// aim_drawings.h - how the marks look that show whom a player aims at: the ring round a target, the pointer over one that is
// locked on, the corners that binoculars have, the life of the one a healer is at. When they are drawn is told in scene_aim.cpp
#pragma once
#include "effect_shapes.h"
#include "mark_drawings.h"

namespace aim_drawings {

using effect_shapes::Rgb, effect_shapes::Shapes, effect_shapes::V3, effect_shapes::Watcher;

enum class Side { NOTHING, OTHERS, OWN, NOBODYS };  // whose the target is; NOTHING: there is none

// ---- the ring: four pieces and four arrows. It turns while the target is locked on
struct Ring { float size; Side side; bool is_locked; };   // size: from its middle to its outer edge
void add_ring_on_ground(Shapes& ground, V3 at, const Ring& ring);
// The same facing the screen, for a target that would hide the other: `size` is in the picture's dots down
std::vector<scene::PictureCorner> ring_on_picture(float x, float y, const Ring& ring, const Watcher& watcher);
// A drop that hangs over a locked target whose highest place is `top`, for a ring of that size
void add_pointer(Shapes& shapes, V3 top, const Ring& ring);

// ---- marks on the picture
const mark_drawings::Strips& corners(Side side);
constexpr int NO_TEAM = 9;
const mark_drawings::Strips& life_bar(float full, int colour);   // full: 0 to 1; colour: of a team, or NO_TEAM

} // namespace aim_drawings
