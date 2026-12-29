// unit_sight.h - how a search for a target looks: along the seeker's facing, from a little behind it (unit_target.cpp). It only reads
#pragma once
#include "game/console/psx.h"

namespace unit_sight {

struct Sight {
    s32 from_x, from_z;
    s32 way_x, way_z;                          // the direction, with a length of 4096
    s32 begins;                                // so far ahead of there
    s32 side_for_ahead;                        // how far to the side a target may be for each step ahead, 4096 = 1
    u32 most_squared, near_squared;
};
// most, near: how far it looks; and so near, the direction does not matter. half_angle: how far to each side of its facing
Sight sight_of(u32 seeker, s32 its_radius, u32 most, u32 near, s32 half_angle);
// How far off a thing is, the less the better: the way ahead to it, and the way to its side twice. 4096 to a map unit
s32 distance_to(const Sight& sight, u32 one);
constexpr s32 OUT_OF_SIGHT = 0x7FFFFFFF;       // of distance_to

}
