// physics_routines.h - what moves and hits what, and how it bounces.
#pragma once
#include "game/recompiled/rec.h"

// What moves and hits what, and how it bounces
// its routines (game/battle/physics/physics_*.cpp):
namespace physics {
u32 body_begin(CPU* c);
void direction(CPU* c);
u32 body_holds(CPU* c);
void body_move(CPU* c);
void body_set_offset(CPU* c);
u32 body_edge_at(CPU* c);
u32 body_has_shape(CPU* c);
void body_set_box(CPU* c);
void body_set_line(CPU* c);
void body_turn(CPU* c);
u32 body_radius(CPU* c);
void body_make_single(CPU* c);
void bodies_follow(CPU* c);
void bodies_follow_turned(CPU* c);
u32 level_bodies_begin(CPU* c);
void level_bodies_shrink(CPU* c);
u32 body_of_level(CPU* c);
void body_end(CPU* c);
u32 body_of_mesh(CPU* c);
u32 ball_and_ball(CPU* c);
u32 ball_and_pillar(CPU* c);
u32 ball_and_box(CPU* c);
u32 ball_and_line(CPU* c);
u32 pillar_and_pillar(CPU* c);
u32 pillar_and_box(CPU* c);
u32 pillar_and_line(CPU* c);
u32 line_and_box(CPU* c);
u32 box_and_box(CPU* c);
u32 line_meets_body(CPU* c);
void sectors_begin(CPU* c);
u32 sector_of_place(CPU* c);
u32 sector_nearest(CPU* c);
u32 crate_at_place(CPU* c);
u32 item_at_place(CPU* c);
u32 sector_list_around(CPU* c);
void sector_ahead(CPU* c);
u32 sector_list_within(CPU* c);
u32 scenery_around(CPU* c);
void sector_add_line(CPU* c);
void sector_add(CPU* c);
void sector_remove(CPU* c);
u32 sector_count(CPU* c);
u32 nearest_in_sector(CPU* c);
u32 nearest_scenery_in_sector(CPU* c);
void thing_change_sector(CPU* c);
void thing_change_to_nearest_sector(CPU* c);
u32 things_touched(CPU* c);
u32 bodies_touched(CPU* c);
u32 pairs_touched(CPU* c);
u32 things_at_place(CPU* c);
u32 thing_on_line(CPU* c);
u32 first_on_way(CPU* c);
void ground_ends_on_way(CPU* c);
u32 thing_in_sight(CPU* c);
}
