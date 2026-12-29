// physics_routines.h - what moves and hits what, and how it bounces.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// OURS_PHYSICS: what moves and hits what, and how it bounces
// its routines (recomp/physics.inc, game/battle/physics/physics_*.cpp):
namespace physics {
REC_API u32 body_begin(CPU* c);
REC_API void direction(CPU* c);
REC_API u32 body_holds(CPU* c);
REC_API void body_move(CPU* c);
REC_API void body_set_offset(CPU* c);
REC_API u32 body_edge_at(CPU* c);
REC_API u32 body_has_shape(CPU* c);
REC_API void body_set_box(CPU* c);
REC_API void body_set_line(CPU* c);
REC_API void body_turn(CPU* c);
REC_API u32 body_radius(CPU* c);
REC_API void body_make_single(CPU* c);
REC_API void bodies_follow(CPU* c);
REC_API void bodies_follow_turned(CPU* c);
REC_API u32 level_bodies_begin(CPU* c);
REC_API void level_bodies_shrink(CPU* c);
REC_API u32 body_of_level(CPU* c);
REC_API void body_end(CPU* c);
REC_API u32 name_within(CPU* c);
REC_API u32 body_of_mesh(CPU* c);
REC_API u32 ball_and_ball(CPU* c);
REC_API u32 ball_and_pillar(CPU* c);
REC_API u32 ball_and_box(CPU* c);
REC_API u32 ball_and_line(CPU* c);
REC_API u32 pillar_and_pillar(CPU* c);
REC_API u32 pillar_and_box(CPU* c);
REC_API u32 pillar_and_line(CPU* c);
REC_API u32 line_and_box(CPU* c);
REC_API u32 box_and_box(CPU* c);
REC_API u32 line_meets_body(CPU* c);
REC_API void sectors_begin(CPU* c);
REC_API u32 sector_of_place(CPU* c);
REC_API u32 sector_nearest(CPU* c);
REC_API u32 crate_at_place(CPU* c);
REC_API u32 item_at_place(CPU* c);
REC_API u32 sector_list_around(CPU* c);
REC_API void sector_ahead(CPU* c);
REC_API u32 sector_list_within(CPU* c);
REC_API u32 scenery_around(CPU* c);
REC_API void sector_add_line(CPU* c);
REC_API void sector_add(CPU* c);
REC_API void sector_remove(CPU* c);
REC_API u32 sector_count(CPU* c);
REC_API u32 nearest_in_sector(CPU* c);
REC_API u32 nearest_scenery_in_sector(CPU* c);
REC_API void thing_change_sector(CPU* c);
REC_API void thing_change_to_nearest_sector(CPU* c);
REC_API u32 things_touched(CPU* c);
REC_API u32 bodies_touched(CPU* c);
REC_API u32 pairs_touched(CPU* c);
REC_API u32 things_at_place(CPU* c);
REC_API u32 thing_on_line(CPU* c);
REC_API u32 first_on_way(CPU* c);
REC_API void ground_ends_on_way(CPU* c);
REC_API u32 thing_in_sight(CPU* c);
}
