// unit_routines.h - how a unit on foot moves, aims, is hurt and dies.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// units: how a unit on foot moves (units.cpp, unit_*.cpp, recomp/units.inc)
REC_API u32 unit_carries(CPU* c);
REC_API u32 unit_top_speed(CPU* c);
REC_API void unit_footing_on_ground(CPU* c);
REC_API void unit_footing_in_air(CPU* c);
REC_API void unit_no_push(CPU* c);
REC_API u32 unit_jump(CPU* c);
REC_API u32 unit_warmth_kept(CPU* c);
REC_API u32 unit_type_push(CPU* c);
REC_API void unit_steer(CPU* c);
REC_API void unit_sidestep(CPU* c);
REC_API void unit_step(CPU* c);
REC_API u32 unit_pick_target(CPU* c);
REC_API u32 unit_best_target(CPU* c);
REC_API u32 unit_take_target(CPU* c);
REC_API u32 unit_face_target(CPU* c);
REC_API void unit_aim(CPU* c);
REC_API void unit_look_for_seat(CPU* c);
REC_API void unit_get_in(CPU* c);
REC_API void unit_get_out(CPU* c);
REC_API void unit_equip(CPU* c);
REC_API void unit_press_fire(CPU* c);
REC_API void unit_set_control(CPU* c);
REC_API u32 unit_find_clip(CPU* c);
REC_API u32 unit_find_gait(CPU* c);
REC_API void unit_choose_move(CPU* c);
REC_API void unit_animate(CPU* c);
REC_API void unit_ask_moves(CPU* c);
REC_API void unit_hands_overhead(CPU* c);
REC_API void unit_set_holder(CPU* c);
REC_API void unit_grab(CPU* c);
REC_API u32 unit_take_harm(CPU* c);
REC_API void unit_dizzy_step(CPU* c);
REC_API void unit_hold_step(CPU* c);
REC_API void unit_life_step(CPU* c);
REC_API void unit_throw(CPU* c);
REC_API void unit_thrown_step(CPU* c);
REC_API void unit_mark_thrown(CPU* c);
REC_API void unit_struck(CPU* c);
REC_API u32 unit_strike(CPU* c);
REC_API void unit_die(CPU* c);
REC_API void unit_hit(CPU* c);
REC_API void unit_let_go_when_dizzy(CPU* c);
REC_API void unit_stand_idle(CPU* c);
REC_API void unit_look_about(CPU* c);
REC_API void unit_look_while_waiting(CPU* c);
REC_API void unit_sound_steps(CPU* c);
REC_API void unit_feel_ground(CPU* c);
REC_API void unit_place_load(CPU* c);
REC_API u32 unit_is_at_square(CPU* c);
REC_API void unit_round(CPU* c);
REC_API u32 unit_begin(CPU* c);
REC_API void unit_find_bones(CPU* c);
REC_API void unit_dying_step(CPU* c);
REC_API void unit_turn(CPU* c);
REC_API void unit_swollen_step(CPU* c);
REC_API void unit_type_from_disc(CPU* c);
REC_API void unit_set_team(CPU* c);
REC_API void unit_end_as_walker(CPU* c);
REC_API void unit_pain_step(CPU* c);
REC_API u32 unit_is_on_foot(CPU* c);
REC_API u32 unit_give_order(CPU* c);
REC_API u32 unit_take_order(CPU* c);
REC_API void unit_forget_as_walker(CPU* c);
REC_API void unit_new_picture(CPU* c);
REC_API void unit_idle_move(CPU* c);
REC_API u32 unit_hidden_from(CPU* c);
REC_API u32 unit_say(CPU* c);
REC_API u32 unit_tunnel_ahead(CPU* c);
REC_API void unit_nearest_stop(CPU* c);
REC_API void unit_next_stop(CPU* c);
REC_API void unit_come_back(CPU* c);
REC_API u32 unit_make_bare(CPU* c);
REC_API void unit_end(CPU* c);
REC_API u32 unit_kind(CPU* c);
REC_API u32 unit_sort(CPU* c);
REC_API void unit_leave(CPU* c);
REC_API void unit_forget(CPU* c);
REC_API void unit_end_common(CPU* c);
REC_API u32 unit_lift_crate(CPU* c);
REC_API u32 unit_put_down(CPU* c);
REC_API void unit_place_to_put_down(CPU* c);   // unit_carry.cpp
REC_API u32 unit_open_crate(CPU* c);
REC_API u32 unit_strike_in_turn(CPU* c);
REC_API void unit_hold_up(CPU* c);
REC_API u32 unit_hop(CPU* c);
REC_API void unit_begin_robbery(CPU* c);
REC_API void unit_rob(CPU* c);
REC_API void unit_robbery_step(CPU* c);
REC_API void unit_taunt(CPU* c);
REC_API void unit_boast(CPU* c);
REC_API void unit_boast_of_death(CPU* c);
REC_API u32 unit_take_powerup(CPU* c);
REC_API void unit_begin_powerup(CPU* c);
REC_API void unit_end_powerup(CPU* c);
REC_API u32 unit_arrive(CPU* c);
REC_API void unit_show_outcome(CPU* c);
REC_API void unit_burst(CPU* c);
REC_API void unit_fall_step(CPU* c);
REC_API void unit_pull(CPU* c);
REC_API void unit_first_stop(CPU* c);
REC_API void unit_any_stop(CPU* c);
REC_API u32 units_colour_tables(CPU* c);
REC_API void units_round(CPU* c);

REC_API void unit_types_make(CPU* c);
REC_API void unit_types_choose_models(CPU* c);
REC_API void unit_type_measure(CPU* c);

// the animations of a Buddy pack that count in the rules (buddy_rules.cpp): their frames, then copies of the records of the moves
const u32 BUDDY_RULES_STATE = PORT_RAM + 0xDA000, BUDDY_RULES_STATE_BYTES = 0x10000;
REC_API void buddy_rules_battle();        // ENG 800A4568, a battle has been laid out
