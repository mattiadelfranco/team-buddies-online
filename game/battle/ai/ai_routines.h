// ai_routines.h - how the computer's Buddies think, what they are told to do and how they get round what is in their way.
#pragma once
#include "game/battle/maths/calculations.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/rec.h"

// How the computer's Buddies think and what they are told to do (game/battle/ai/ai_*.cpp)
// its routines:
u32 ai_sense_vote(CPU* c);
u32 ai_sense_most(CPU* c);
void ai_senses_ready(CPU* c);
u32 ai_mind_construct_fresh(CPU* c);
void ai_mind_start(CPU* c);
void ai_mind_think(CPU* c);
u32 ai_mind_choose(CPU* c);
void ai_mind_enter_state(CPU* c);
void ai_mind_give_order(CPU* c);
void ai_mind_give_order_about(CPU* c);
void ai_mind_drop_order(CPU* c);
u32 ai_mind_construct(CPU* c);
void ai_mind_destroy(CPU* c);
void ai_mind_attach(CPU* c);
void ai_mind_forget_all(CPU* c);
void ai_mind_forget_thing(CPU* c);
void ai_mind_release_pad(CPU* c);
u32 ai_mind_reach(CPU* c);
u32 ai_mind_blast_radius(CPU* c);
u32 ai_mind_path_next(CPU* c);
u32 ai_mind_path_take(CPU* c);
u32 ai_mind_path_add(CPU* c);
void ai_mind_path_clear(CPU* c);
u32 ai_mind_path_goes_through(CPU* c);
u32 ai_mind_pain_now(CPU* c);
void ai_mind_feel_pain(CPU* c);
void ai_mind_set_point(CPU* c);
u32 ai_mind_weapon_word_184(CPU* c);
enum : u32 { // the things a mind watches, by where their link is in its record (mind, game_records.h)
    AI_WATCH_FRIEND = 200, AI_WATCH_CRATE = 204, AI_WATCH_ENEMY = 208, AI_WATCH_ITEM = 220, AI_WATCH_ATTACKER = 224,
    AI_WATCH_VEHICLE = 228, AI_WATCH_OTHER_CRATE = 232, AI_WATCH_THING_244 = 244, AI_WATCH_THING_248 = 248
};
void ai_mind_watch(CPU* c, u32 link);
template <u32 link> static inline void ai_mind_watch(CPU* c) { ai_mind_watch(c, link); }
u32 ai_goals_make_list(CPU* c);
u32 ai_goals_take_battle_memory(CPU* c);
void ai_goals_clear_list(CPU* c);
u32 ai_goal_take_memory(CPU* c);
void ai_goal_begin(CPU* c);
u32 ai_goal_construct(CPU* c);
u32 ai_goal_construct_and_begin(CPU* c);
void ai_goal_destroy(CPU* c);
u32 ai_goal_says_no(CPU* c);
u32 ai_goal_says_yes(CPU* c);
u32 ai_goal_begin_to_act(CPU* c);
u32 ai_goal_root_begin_to_act(CPU* c);
u32 ai_goal_start(CPU* c);
u32 ai_goal_step(CPU* c);
u32 ai_goal_make_parts(CPU* c);
u32 ai_goal_get_free(CPU* c);
u32 ai_goal_to_start(CPU* c);
u32 ai_goal_acting(CPU* c);
u32 ai_goal_finish(CPU* c);
u32 ai_goal_note_the_time(CPU* c);
u32 ai_goal_make_about(CPU* c);
u32 ai_goal_make_on_the_way(CPU* c);
u32 ai_goal_make(CPU* c);
void ai_walk_ahead(CPU* c);
u32 ai_faces_thing(CPU* c);
u32 ai_faces_place(CPU* c);
void ai_walk_to(CPU* c);
void ai_walk_to_pad_square(CPU* c);
void ai_walk_along(CPU* c);
void ai_facing_of(CPU* c);
u32 ai_stand_beside(CPU* c);
u32 ai_nearest_thing(CPU* c);
u32 ai_first_in_line(CPU* c);
u32 ai_thing_at(CPU* c);
void ai_pad_square_middle(CPU* c);
u32 ai_places_within(CPU* c);
u32 ai_unit_within(CPU* c);
u32 ai_next_step_within(CPU* c);
void ai_step_away_from(CPU* c);
u32 ai_time_to_place(CPU* c);
u32 ai_time_to_next_step(CPU* c);
u32 ai_share_aside(CPU* c);
u32 ai_share_ahead(CPU* c);
u32 ai_would_touch_body(CPU* c);
void ai_choose_firing(CPU* c);
void ai_press_to_fire(CPU* c);
u32 ai_hits_from(CPU* c);
u32 ai_can_hit(CPU* c);
u32 ai_route_join_round(CPU* c);
u32 ai_route_join_along(CPU* c);
u32 ai_route_step_round(CPU* c);
u32 ai_route_follow(CPU* c);
u32 ai_route_shorter_way(CPU* c);
u32 ai_route_place_of_point(CPU* c);
u32 ai_route_next_of_round(CPU* c);
u32 ai_way_find(CPU* c);
u32 ai_way_order_beside(CPU* c);
u32 ai_way_order_along(CPU* c);
u32 ai_way_go_straight(CPU* c);
u32 ai_way_free_side(CPU* c);
u32 ai_way_two_sides(CPU* c);
u32 ai_go_make(CPU* c);
u32 ai_go_make_to_place(CPU* c);
u32 ai_go_begin_to_act(CPU* c);
u32 ai_go_act(CPU* c);
u32 ai_go_is_done(CPU* c);
u32 ai_go_is_possible(CPU* c);
u32 ai_go_finish(CPU* c);
void ai_go_destroy(CPU* c);
void ai_carry_begin(CPU* c);
u32 ai_carry_begin_to_act(CPU* c);
u32 ai_carry_act(CPU* c);
u32 ai_carry_is_done(CPU* c);
u32 ai_carry_is_possible(CPU* c);
u32 ai_carry_is_stuck(CPU* c);
u32 ai_carry_get_free(CPU* c);
u32 ai_build_act(CPU* c);
u32 ai_crate_act(CPU* c);
u32 ai_crate_is_possible(CPU* c);
void ai_step_begin(CPU* c);
u32 ai_step_make_to_place(CPU* c);
u32 ai_step_begin_to_act(CPU* c);
u32 ai_step_act(CPU* c);
u32 ai_step_is_done(CPU* c);
u32 ai_step_is_possible(CPU* c);
u32 ai_step_is_stuck(CPU* c);
void ai_turn_begin(CPU* c);
u32 ai_turn_act(CPU* c);
u32 ai_turn_is_done(CPU* c);
u32 ai_turn_is_possible(CPU* c);
u32 ai_turn_is_stuck(CPU* c);
u32 ai_turn_get_free(CPU* c);
void ai_take_over_begin(CPU* c);
u32 ai_take_over_is_possible(CPU* c);
u32 ai_take_over_act(CPU* c);
void ai_skill_begin(CPU* c);
u32 ai_skill_begin_to_act(CPU* c);
u32 ai_skill_is_possible(CPU* c);
u32 ai_skill_is_done(CPU* c);
u32 ai_skill_act(CPU* c);
void ai_fight_begin(CPU* c);
u32 ai_fight_act(CPU* c);
u32 ai_fight_is_done(CPU* c);
u32 ai_fight_is_possible(CPU* c);
u32 ai_fight_is_stuck(CPU* c);
u32 ai_fight_get_free(CPU* c);
u32 ai_state_act(CPU* c);
u32 ai_say_act(CPU* c);
u32 ai_goal_act_nothing(CPU* c);
u32 ai_free_member_act(CPU* c);
// who of a Buddy's team goes with an order given with the pointer (ai_team_orders.cpp), 0 no one. with_weapon: of those that can fire
u32 ai_member_for_pointer(u32 buddy, pointer_order::Whom whom, u32 member, u32 about, const maths::Vector& place, bool with_weapon);
// an order of that Buddy's about a thing is to attack what only a weapon hurts: scenery, or a base or a vehicle of its enemies
bool ai_order_takes_weapon(u32 buddy, ThingKind kind, u32 about);
// a unit has a weapon worth something at hand, and a shot in it (ai_questions.cpp)
bool ai_unit_has_a_shot(u32 buddy);
u32 ai_order_friend_act(CPU* c);
u32 ai_order_team_act(CPU* c);
u32 ai_keep_attitude_act(CPU* c);
u32 ai_drop_attitude_act(CPU* c);
void ai_vehicle_begin(CPU* c);
u32 ai_vehicle_make_to_place(CPU* c);
void ai_vehicle_destroy(CPU* c);
u32 ai_vehicle_begin_to_act(CPU* c);
u32 ai_vehicle_act(CPU* c);
u32 ai_vehicle_is_done(CPU* c);
u32 ai_vehicle_is_possible(CPU* c);
u32 ai_vehicle_is_stuck(CPU* c);
u32 ai_vehicle_get_free(CPU* c);
u32 ai_vehicle_finish(CPU* c);
void ai_vehicle_turn_begin(CPU* c);
u32 ai_vehicle_turn_act(CPU* c);
u32 ai_vehicle_turn_is_done(CPU* c);
u32 ai_vehicle_turn_is_possible(CPU* c);
void ai_fly_begin(CPU* c);
u32 ai_fly_make_to_place(CPU* c);
u32 ai_fly_act(CPU* c);
u32 ai_fly_to_step_act(CPU* c);
u32 ai_fly_to_thing(CPU* c);
u32 ai_fly_turn_to_angle(CPU* c);
u32 ai_fly_is_done(CPU* c);
u32 ai_fly_is_possible(CPU* c);
u32 ai_sign_act(CPU* c);
u32 ai_look_act(CPU* c);
u32 ai_tell_friend_act(CPU* c);
u32 ai_others_take_enemy_act(CPU* c);
u32 ai_others_take_crate_act(CPU* c);
u32 ai_others_take_item_act(CPU* c);
u32 ai_others_take_vehicle_act(CPU* c);
u32 ai_others_take_163_act(CPU* c);
u32 ai_others_take_thing_248_act(CPU* c);
void ai_forget_states(CPU* c);
void ai_load_states(CPU* c);
void ai_load_senses(CPU* c);
u32 ai_load_senses_of_time(CPU* c);
void ai_load_orders(CPU* c);
u32 ai_nearest_of_all(CPU* c);
u32 ai_nearest_of_teams(CPU* c);
u32 ai_nearest_of_row(CPU* c);
u32 ai_nearest_treasured(CPU* c);
u32 ai_empty_square(CPU* c);
void ai_choose_square(CPU* c);
void ai_build_next_item(CPU* c);
u32 ai_find_friend_act(CPU* c);
u32 ai_find_friend_is_possible(CPU* c);
u32 ai_find_enemy_act(CPU* c);
u32 ai_find_enemy_is_possible(CPU* c);
u32 ai_find_item_is_possible(CPU* c);
u32 ai_find_item_act(CPU* c);
u32 ai_find_thing_is_possible(CPU* c);
u32 ai_find_thing_act(CPU* c);
u32 ai_enemy_as_friend_act(CPU* c);
u32 ai_enemy_as_friend_is_possible(CPU* c);
u32 ai_enemy_as_item_act(CPU* c);
u32 ai_enemy_as_item_is_possible(CPU* c);
u32 ai_enemy_as_crate_act(CPU* c);
u32 ai_enemy_as_crate_is_possible(CPU* c);
u32 ai_enemy_as_vehicle_act(CPU* c);
u32 ai_enemy_as_vehicle_is_possible(CPU* c);
u32 ai_find_what_it_looks_at_act(CPU* c);
u32 ai_find_vehicle_is_possible(CPU* c);
u32 ai_find_vehicle_act(CPU* c);
u32 ai_place_is_possible(CPU* c);
u32 ai_place_act(CPU* c);
void ai_play_begin(CPU* c);
u32 ai_play_act(CPU* c);
u32 ai_play_is_possible(CPU* c);
u32 ai_play_is_done(CPU* c);
u32 ai_gait_act(CPU* c);
u32 ai_flags_act(CPU* c);
u32 ai_flags_is_possible(CPU* c);
u32 ai_mark_act(CPU* c);
void ai_make_whole(CPU* c);
void ai_plane_begin(CPU* c);
u32 ai_plane_begin_to_act(CPU* c);
u32 ai_plane_act(CPU* c);
u32 ai_plane_is_possible(CPU* c);
u32 ai_plane_is_done(CPU* c);

// the computer's buddies that got stuck, after WATCHED_PLACES: 32 bytes for each unit of the teams (ai_detour.cpp)
const u32 AI_STUCK = PORT_RAM + 0x60000;
void ai_detour_reset();      // a battle is being laid out
u32 ai_gave_up(u32 unit);    // GAME 800D0528: the steps aside did not free it. Always 0, the routine's answer
// GAME 800D6F00: it is walking, with that count of being stuck. The count it is to have: 54 and it gives up
u32 ai_walks(u32 unit, u32 count);
// GAME 800D36A4: unit walks from a point to another. The first place to go to round what is in the way is written at out
// (x, y, z), which is returned; 0: as the game does
u32 ai_detour(u32 unit, u32 from, u32 to, u32 out);
// how to walk to a place that is only passed: as to any other, not until a weapon reaches it
inline u32 ai_passes(u32 walk) { return walk == 128 || walk == 210 ? 122 : walk; }

// ... the computer's teams build on them (big_pad_ai.cpp)
u32 big_pad_order(u32 team, u32 order);
u32 big_pad_known(u32 order);
bool big_pad_sides(u32 order, u32& wide, u32& high, u32& deep);
bool big_pad_shape(CPU* c);
u32 big_pad_weapon(u32 weapon);
bool big_pad_red(u32 order);
u32 big_pad_break(u32 unit, u32 crate);
// ... which square is next, and where a Buddy puts its crate (ai_pad.cpp)
bool big_pad_missing_square(u32 team, u32& square);
bool big_pad_choose_square(u32 team, u32 unit, u32 of_mind);
