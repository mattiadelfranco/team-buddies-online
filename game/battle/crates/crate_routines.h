// crate_routines.h - what the crates do, the zones they drop on and the special ones.
#pragma once
#include "game/recompiled/rec.h"

// a custom level's own crate zones drop as often as they are set to (crate_zones.cpp); on other levels these give back
// the last argument. zone: the game's record of it; stream: 0 the red crates, 1 the blue ones
void zones_own(bool own);                                     // this battle's level has them (zones_levels)
u32 zone_budget(u32 budget);                          // the most crates a stream drops
u32 zone_wait(u32 zone, u32 stream, u32 ticks);       // ticks to its next crate, 0 now

// crates: what the crates do (crates.h)
u32 crate_order_box(CPU* c);
u32 crate_zone_nearest(CPU* c);
u32 crate_count_loose(CPU* c);
void crate_pad_leave(CPU* c);
void crate_pad_fill(CPU* c);
void crate_size(CPU* c);
u32 crate_pad_of(CPU* c);
u32 crate_first_ahead(CPU* c);
void crate_square_middle(CPU* c);
u32 crate_on_square(CPU* c);
u32 crate_top(CPU* c);
u32 crate_blue_on_pad(CPU* c);
u32 crate_squares_taken(CPU* c);
u32 crate_zone_open(CPU* c);
u32 crate_toy(CPU* c);
u32 crate_toy_place(CPU* c);
u32 crate_begin(CPU* c);
void crate_end(CPU* c);
void crate_leave_all(CPU* c);
void crate_set_holder(CPU* c);
void crate_picked_up(CPU* c);
void crate_into_vehicle(CPU* c);
void crate_out_of_vehicle(CPU* c);
void crate_make_black(CPU* c);
void crate_zone_begin(CPU* c);
void crate_zone_drop(CPU* c);
void crate_zone_step(CPU* c);
u32 crate_put_on_pad(CPU* c);
u32 crate_join_neighbours(CPU* c);
u32 crate_join_two(CPU* c);
void crate_scatter_above(CPU* c);
void crate_pad_destroyed(CPU* c);
u32 crate_put_down(CPU* c);
void crate_open(CPU* c);
void crate_throw(CPU* c);
void crate_hit(CPU* c);
void crate_break_up(CPU* c);
void crate_follow_vehicle(CPU* c);
void crate_come_to_rest(CPU* c);
void crate_swing_down(CPU* c);
void crate_move(CPU* c);
void crate_stop_at(CPU* c);
void crate_list_begin(CPU* c);
void crate_sky_begin(CPU* c);
u32 crate_take_place(CPU* c);
void crate_give_back_place(CPU* c);
void crate_step_all(CPU* c);
void crate_remove_all(CPU* c);
void crate_step_sky(CPU* c);
u32 crate_nearest(CPU* c);
u32 crate_black_opened(CPU* c);
u32 crate_drop_pile(CPU* c);
void crate_records(CPU* c);
void crate_pads_begin(CPU* c);
void crate_pad_records(CPU* c);
u32 crate_record_begin(CPU* c);
u32 crate_kind(CPU* c);
u32 crate_sort(CPU* c);
void crate_thing_gone(CPU* c);
u32 crate_says_no(CPU* c);
u32 crate_pad_record_begin(CPU* c);
void crate_pad_end(CPU* c);
u32 crate_pad_kind(CPU* c);
u32 crate_pad_sort(CPU* c);
u32 crate_pad_says_no(CPU* c);
void crate_zone_end(CPU* c);
void crate_zone_lost_one(CPU* c);
void crate_toys_begin(CPU* c);
u32 crate_any_toy(CPU* c);
void crate_make_blue(CPU* c);

u32 special_crate_record(CPU* c);           // special_crates.cpp, and the rest of these
void special_crates_begin(CPU* c);
void special_crates_wait(CPU* c);
u32 special_crate_first(CPU* c);
u32 special_crate_time(CPU* c);
u32 special_crate_team(CPU* c);
u32 special_crate_take(CPU* c);
void special_crate_free(CPU* c);
u32 special_crate_begin(CPU* c);
void special_crate_end(CPU* c);
void special_crate_put(CPU* c);
void special_crate_throw(CPU* c);
void special_crate_set_holder(CPU* c);
u32 special_crate_step(CPU* c);
void special_crate_tell_minds(CPU* c);
