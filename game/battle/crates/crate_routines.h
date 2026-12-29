// crate_routines.h - what the crates do, the zones they drop on and the special ones.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// a custom level's own crate zones drop as often as they are set to (crate_zones.cpp); on other levels these give back
// the last argument. zone: the game's record of it; stream: 0 the red crates, 1 the blue ones
void zones_own(bool own);                                     // this battle's level has them (zones_levels)
REC_API u32 zone_budget(u32 budget);                          // the most crates a stream drops
REC_API u32 zone_wait(u32 zone, u32 stream, u32 ticks);       // ticks to its next crate, 0 now

// crates: what the crates do (crates.h, recomp/crates.inc)
REC_API void crate_order_box(CPU* c);
REC_API void crate_zone_nearest(CPU* c);
REC_API void crate_count_loose(CPU* c);
REC_API void crate_pad_leave(CPU* c);
REC_API void crate_pad_fill(CPU* c);
REC_API void crate_size(CPU* c);
REC_API void crate_pad_of(CPU* c);
REC_API void crate_first_ahead(CPU* c);
REC_API void crate_square_middle(CPU* c);
REC_API void crate_on_square(CPU* c);
REC_API void crate_top(CPU* c);
REC_API void crate_blue_on_pad(CPU* c);
REC_API void crate_squares_taken(CPU* c);
REC_API void crate_zone_open(CPU* c);
REC_API void crate_toy(CPU* c);
REC_API void crate_toy_place(CPU* c);
REC_API void crate_begin(CPU* c);
REC_API void crate_end(CPU* c);
REC_API void crate_leave_all(CPU* c);
REC_API void crate_set_holder(CPU* c);
REC_API void crate_picked_up(CPU* c);
REC_API void crate_into_vehicle(CPU* c);
REC_API void crate_out_of_vehicle(CPU* c);
REC_API void crate_make_black(CPU* c);
REC_API void crate_zone_begin(CPU* c);
REC_API void crate_zone_drop(CPU* c);
REC_API void crate_zone_step(CPU* c);
REC_API void crate_put_on_pad(CPU* c);
REC_API void crate_join_neighbours(CPU* c);
REC_API void crate_join_two(CPU* c);
REC_API void crate_scatter_above(CPU* c);
REC_API void crate_pad_destroyed(CPU* c);
REC_API void crate_put_down(CPU* c);
REC_API void crate_open(CPU* c);
REC_API void crate_throw(CPU* c);
REC_API void crate_hit(CPU* c);
REC_API void crate_break_up(CPU* c);
REC_API void crate_follow_vehicle(CPU* c);
REC_API void crate_come_to_rest(CPU* c);
REC_API void crate_swing_down(CPU* c);
REC_API void crate_move(CPU* c);
REC_API void crate_stop_at(CPU* c);
REC_API void crate_list_begin(CPU* c);
REC_API void crate_sky_begin(CPU* c);
REC_API void crate_take_place(CPU* c);
REC_API void crate_give_back_place(CPU* c);
REC_API void crate_step_all(CPU* c);
REC_API void crate_remove_all(CPU* c);
REC_API void crate_step_sky(CPU* c);
REC_API void crate_nearest(CPU* c);
REC_API void crate_black_opened(CPU* c);
REC_API void crate_drop_pile(CPU* c);
REC_API void crate_records(CPU* c);
REC_API void crate_pads_begin(CPU* c);
REC_API void crate_pad_records(CPU* c);
REC_API void crate_record_begin(CPU* c);
REC_API void crate_kind(CPU* c);
REC_API void crate_sort(CPU* c);
REC_API void crate_thing_gone(CPU* c);
REC_API void crate_says_no(CPU* c);
REC_API void crate_pad_record_begin(CPU* c);
REC_API void crate_pad_end(CPU* c);
REC_API void crate_pad_follows_order(CPU* c);
REC_API void crate_pad_kind(CPU* c);
REC_API void crate_pad_sort(CPU* c);
REC_API void crate_pad_says_no(CPU* c);
REC_API void crate_zone_end(CPU* c);
REC_API void crate_zone_lost_one(CPU* c);
REC_API void crate_toys_begin(CPU* c);
REC_API void crate_any_toy(CPU* c);
REC_API void crate_make_blue(CPU* c);

REC_API void special_crate_record(CPU* c);           // special_crates.cpp, and the rest of these
REC_API void special_crates_begin(CPU* c);
REC_API void special_crates_wait(CPU* c);
REC_API void special_crate_first(CPU* c);
REC_API void special_crate_time(CPU* c);
REC_API void special_crate_team(CPU* c);
REC_API void special_crate_take(CPU* c);
REC_API void special_crate_free(CPU* c);
REC_API void special_crate_begin(CPU* c);
REC_API void special_crate_end(CPU* c);
REC_API void special_crate_put(CPU* c);
REC_API void special_crate_throw(CPU* c);
REC_API void special_crate_set_holder(CPU* c);
REC_API void special_crate_step(CPU* c);
REC_API void special_crate_tell_minds(CPU* c);
