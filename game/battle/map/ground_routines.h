// ground_routines.h - the ground: how it leans, of what kind it is, what explosions do to it and its animations.
#pragma once
#include "game/recompiled/rec.h"

namespace terrain {
void forget_animations(CPU* c);
void lay_out_animations(CPU* c);
u32 make_room_for_animations(CPU* c);
u32 new_animation(CPU* c);
u32 empty_animation(CPU* c);
void read_animation(CPU* c);
u32 start_animation(CPU* c);
}
// The ground, a net of squares: how it leans, of what kind it is, what explosions do to it and what moves on it, and
// the sums with angles that all the battle uses. Its routines (game/battle/map/ground_*.cpp):
namespace terrain {
void direction_at(CPU* c);
u32 is_too_steep(CPU* c);
u32 kind_of_ground(CPU* c);
void keep_on_map(CPU* c);
void set_part_in_use(CPU* c);
void place_beside(CPU* c);
u32 part_of_level_at(CPU* c);
u32 nearest_scenery(CPU* c);
void keep_square(CPU* c);
void make_crater(CPU* c);
void step_moving_squares(CPU* c);
void colour_pad(CPU* c);
void step_lava(CPU* c);
void drop_gravestone(CPU* c);
u32 matrix_of_angles(CPU* c);
u32 matrix_of_angles_y_last(CPU* c);
u32 matrix_of_angles_z_last(CPU* c);
void unpack_bone(CPU* c);
void stretch_matrix(CPU* c);
void take_away_along(CPU* c);
void read_level(CPU* c);
void read_terrain(CPU* c);
void read_kinds(CPU* c);
void measure_blocks(CPU* c);
void fold_squares(CPU* c);
void direct_squares(CPU* c);
void light_corners(CPU* c);
u32 area_between(CPU* c);
}
