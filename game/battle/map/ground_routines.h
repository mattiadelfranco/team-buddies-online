// ground_routines.h - the ground: how it leans, of what kind it is, what explosions do to it and its animations.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

namespace terrain {
REC_API void forget_animations(CPU* c);
REC_API void lay_out_animations(CPU* c);
REC_API u32 make_room_for_animations(CPU* c);
REC_API u32 new_animation(CPU* c);
REC_API u32 empty_animation(CPU* c);
REC_API void read_animation(CPU* c);
REC_API u32 start_animation(CPU* c);
}
// OURS_GROUND: the ground, a net of squares: how it leans, of what kind it is, what explosions do to it and what moves on it, and
// the sums with angles that all the battle uses. Its routines (recomp/ground.inc, game/battle/map/ground_*.cpp):
namespace terrain {
REC_API void direction_at(CPU* c);
REC_API u32 is_too_steep(CPU* c);
REC_API u32 kind_of_ground(CPU* c);
REC_API void keep_on_map(CPU* c);
REC_API void set_part_in_use(CPU* c);
REC_API void place_beside(CPU* c);
REC_API u32 part_of_level_at(CPU* c);
REC_API u32 nearest_scenery(CPU* c);
REC_API void keep_square(CPU* c);
REC_API void make_crater(CPU* c);
REC_API void step_moving_squares(CPU* c);
REC_API void colour_pad(CPU* c);
REC_API void step_lava(CPU* c);
REC_API void drop_gravestone(CPU* c);
REC_API u32 matrix_of_angles(CPU* c);
REC_API u32 matrix_of_angles_y_last(CPU* c);
REC_API u32 matrix_of_angles_z_last(CPU* c);
REC_API void unpack_bone(CPU* c);
REC_API void stretch_matrix(CPU* c);
REC_API void take_away_along(CPU* c);
REC_API void read_level(CPU* c);
REC_API void read_terrain(CPU* c);
REC_API void read_kinds(CPU* c);
REC_API void measure_blocks(CPU* c);
REC_API void fold_squares(CPU* c);
REC_API void direct_squares(CPU* c);
REC_API void light_corners(CPU* c);
REC_API u32 area_between(CPU* c);
}
