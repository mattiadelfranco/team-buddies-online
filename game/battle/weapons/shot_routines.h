// shot_routines.h - what flies out of a weapon.
#pragma once
#include "game/recompiled/rec.h"

// What flies out of a weapon
namespace shots {
u32 damage(CPU* c);
u32 burn_fuse(CPU* c);
u32 square_to_both(CPU* c);
void gain_speed(CPU* c);
void lose_speed(CPU* c);
void direction(CPU* c);
void follow_velocity(CPU* c);
void slow_by_drag(CPU* c);
void stop(CPU* c);
void angles_to_look_along(CPU* c);
void bend_path(CPU* c);
void send_off(CPU* c);
void add_push(CPU* c);
u32 take_place(CPU* c);
u32 make_and_launch(CPU* c);
void step_all(CPU* c);
void give_place_back(CPU* c);
u32 make(CPU* c);
u32 make_unused(CPU* c);
void end(CPU* c);
u32 tell_kind(CPU* c);
u32 tell_sort(CPU* c);
u32 is_no_blow(CPU* c);
u32 launch(CPU* c);
void forget(CPU* c);
void leave_battle(CPU* c);
void end_blow(CPU* c);
u32 make_blow(CPU* c);
void end_second_blow(CPU* c);
u32 make_second_blow(CPU* c);
void end_third_blow(CPU* c);
u32 make_third_blow(CPU* c);
void end_blast(CPU* c);
u32 make_blast(CPU* c);
void forget_striker(CPU* c);
u32 launch_blast(CPU* c);
void end_puddle(CPU* c);
u32 make_puddle(CPU* c);
u32 launch_puddle(CPU* c);
// shots_contact.cpp
u32 blow_damage(CPU* c);
void strike(CPU* c);
void first_place(CPU* c);
u32 step_blow(CPU* c);
void move_blow(CPU* c);
u32 sort_of_blow(CPU* c);
u32 blow_touches(CPU* c);
void spark(CPU* c);
u32 sort_of_second_blow(CPU* c);
u32 third_blow_touches(CPU* c);
u32 sort_of_third_blow(CPU* c);
u32 step_blast(CPU* c);
u32 blast_touches(CPU* c);
u32 step_puddle(CPU* c);
// shots_target.cpp
u32 choose_prey(CPU* c);
u32 best_in_list(CPU* c);
u32 best_in_sector(CPU* c);
u32 find_prey(CPU* c);
u32 player_as_prey(CPU* c);
void meet_ground(CPU* c);
// shots_flight.cpp, shots_step.cpp
void seek(CPU* c);
u32 stay_on_map(CPU* c);
void move(CPU* c);
void place_body(CPU* c);
void leave_fire(CPU* c);
u32 step(CPU* c);
// shots_fire.cpp, shots_ray.cpp, shots_contact.cpp
void leave_weapon(CPU* c);
void burst(CPU* c);
u32 step_ray(CPU* c);
void strike_at_once(CPU* c);
u32 shot_touches(CPU* c);
}
