// shot_routines.h - what flies out of a weapon.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// OURS_SHOTS (recomp/shots.inc, game/battle/weapons/shots_*.cpp): what flies out of a weapon
namespace shots {
REC_API u32 damage(CPU* c);
REC_API u32 burn_fuse(CPU* c);
REC_API u32 square_to_both(CPU* c);
REC_API void gain_speed(CPU* c);
REC_API void lose_speed(CPU* c);
REC_API void direction(CPU* c);
REC_API void follow_velocity(CPU* c);
REC_API void slow_by_drag(CPU* c);
REC_API void stop(CPU* c);
REC_API void angles_to_look_along(CPU* c);
REC_API void bend_path(CPU* c);
REC_API void send_off(CPU* c);
REC_API void add_push(CPU* c);
REC_API u32 take_place(CPU* c);
REC_API u32 make_and_launch(CPU* c);
REC_API void step_all(CPU* c);
REC_API void give_place_back(CPU* c);
REC_API u32 make(CPU* c);
REC_API u32 make_unused(CPU* c);
REC_API void end(CPU* c);
REC_API u32 tell_kind(CPU* c);
REC_API u32 tell_sort(CPU* c);
REC_API u32 is_no_blow(CPU* c);
REC_API u32 launch(CPU* c);
REC_API void forget(CPU* c);
REC_API void leave_battle(CPU* c);
REC_API void end_blow(CPU* c);
REC_API u32 make_blow(CPU* c);
REC_API void end_second_blow(CPU* c);
REC_API u32 make_second_blow(CPU* c);
REC_API void end_third_blow(CPU* c);
REC_API u32 make_third_blow(CPU* c);
REC_API void end_blast(CPU* c);
REC_API u32 make_blast(CPU* c);
REC_API void forget_striker(CPU* c);
REC_API u32 launch_blast(CPU* c);
REC_API void end_puddle(CPU* c);
REC_API u32 make_puddle(CPU* c);
REC_API u32 launch_puddle(CPU* c);
// shots_contact.cpp
REC_API u32 blow_damage(CPU* c);
REC_API void strike(CPU* c);
REC_API void first_place(CPU* c);
REC_API u32 step_blow(CPU* c);
REC_API void move_blow(CPU* c);
REC_API u32 sort_of_blow(CPU* c);
REC_API u32 blow_touches(CPU* c);
REC_API void spark(CPU* c);
REC_API u32 sort_of_second_blow(CPU* c);
REC_API u32 third_blow_touches(CPU* c);
REC_API u32 sort_of_third_blow(CPU* c);
REC_API u32 step_blast(CPU* c);
REC_API u32 blast_touches(CPU* c);
REC_API u32 step_puddle(CPU* c);
// shots_target.cpp
REC_API u32 choose_prey(CPU* c);
REC_API u32 best_in_list(CPU* c);
REC_API u32 best_in_sector(CPU* c);
REC_API u32 find_prey(CPU* c);
REC_API u32 player_as_prey(CPU* c);
REC_API void meet_ground(CPU* c);
// shots_flight.cpp, shots_step.cpp
REC_API void seek(CPU* c);
REC_API u32 stay_on_map(CPU* c);
REC_API void move(CPU* c);
REC_API void place_body(CPU* c);
REC_API void leave_fire(CPU* c);
REC_API u32 step(CPU* c);
// shots_fire.cpp, shots_ray.cpp, shots_contact.cpp
REC_API void leave_weapon(CPU* c);
REC_API void burst(CPU* c);
REC_API u32 step_ray(CPU* c);
REC_API void strike_at_once(CPU* c);
REC_API u32 shot_touches(CPU* c);
}
