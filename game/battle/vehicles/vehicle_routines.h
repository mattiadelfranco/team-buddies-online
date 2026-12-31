// vehicle_routines.h - what a vehicle or a turret does, driven or empty, and how a level or a crate gives one.
#pragma once
#include "game/recompiled/rec.h"

// What a vehicle or a turret does, driven or empty
namespace vehicles_ours {
// vehicles_life.cpp
u32 create(CPU* c);
u32 take_place(CPU* c);
u32 make(CPU* c);
void give_place_back(CPU* c);
void end(CPU* c);
void leave_battle(CPU* c);
void forget(CPU* c);
void step_all(CPU* c);
u32 nearest(CPU* c);
u32 nearest_of_species(CPU* c);
u32 is_there_one(CPU* c);
u32 which_seat(CPU* c);
u32 which_crate(CPU* c);
u32 taken_seats(CPU* c);
u32 empty_seats(CPU* c);
u32 hidden_from(CPU* c);
u32 friction(CPU* c);
u32 tell_kind(CPU* c);
u32 tell_sort(CPU* c);
void does_nothing(CPU* c);
// vehicles_seats.cpp
void seat_taken(CPU* c);
void seat_left(CPU* c);
void place_seats(CPU* c);
void place_riders(CPU* c);
u32 half_round(CPU* c);
u32 can_look(CPU* c);
u32 pick_up(CPU* c);
void drop_crates(CPU* c);
// vehicles_guns.cpp
void step_gun(CPU* c);
void begin_to_shoot(CPU* c);
void stop_shooting(CPU* c);
void step_weapons(CPU* c);
void step_sounds(CPU* c);
void sound_of_turning(CPU* c);
// vehicles_step.cpp
u32 step(CPU* c);
void blow_up(CPU* c);
void set_length_to_one(CPU* c);
void smoke(CPU* c);
void is_hit(CPU* c);
void sound_of_engine(CPU* c);
// vehicles_turret.cpp
u32 make_turret(CPU* c);
void end_turret(CPU* c);
void turret_forgets(CPU* c);
void turret_is_hit(CPU* c);
u32 nearest_enemy(CPU* c);
u32 step_turret(CPU* c);
void steer_turret(CPU* c);
// vehicles_wheels.cpp
void before_steps(CPU* c);
u32 make_moving(CPU* c);
void end_moving(CPU* c);
u32 step_moving(CPU* c);
void turn_gun(CPU* c);
void move_wheels(CPU* c);
void stay_on_ground(CPU* c);
// vehicles_frame.cpp
void find_turn(CPU* c);
void find_axes(CPU* c);
void find_axes_of_walker(CPU* c);
void fall_asleep(CPU* c);
void stay_on_map(CPU* c);
void angles_of_turn(CPU* c);
void trail_of_wheels(CPU* c);
void middle_of_front(CPU* c);
void count_steep_wheels(CPU* c);
void kick_back(CPU* c);
void push_all(CPU* c);
void untangle(CPU* c);
// vehicles_touch.cpp
void stay_off_things(CPU* c);
// vehicles_drive.cpp
u32 make_four_wheels(CPU* c);
void end_four_wheels(CPU* c);
void steer_four_wheels(CPU* c);
void turn_radius_of_wheels(CPU* c);
u32 make_two_wheels(CPU* c);
void end_two_wheels(CPU* c);
void steer_two_wheels(CPU* c);
void find_axes_of_two_wheels(CPU* c);
u32 make_tracked(CPU* c);
void end_tracked(CPU* c);
void steer_tracks(CPU* c);
void turn_radius_of_tracks(CPU* c);
void sound_of_tracks(CPU* c);
// vehicles_hover.cpp
u32 make_hover(CPU* c);
void end_hover(CPU* c);
void steer_hover(CPU* c);
void stop_turning(CPU* c);
u32 make_saucer(CPU* c);
void end_saucer(CPU* c);
void steer_saucer(CPU* c);
void float_over_ground(CPU* c);
// vehicles_walker.cpp
u32 make_walker(CPU* c);
void end_walker(CPU* c);
void steer_walker(CPU* c);
void walker_stays_on_ground(CPU* c);
void move_legs(CPU* c);
void begin_move(CPU* c);
void step_moves(CPU* c);
void step_kick(CPU* c);
// vehicles_flight.cpp
u32 make_aeroplane(CPU* c);
void end_aeroplane(CPU* c);
void steer_aeroplane(CPU* c);
void fly_aeroplane(CPU* c);
void move_parts_of_aeroplane(CPU* c);
void come_back(CPU* c);
u32 make_helicopter(CPU* c);
void end_helicopter(CPU* c);
void steer_helicopter(CPU* c);
void fly_helicopter(CPU* c);
void move_parts_of_helicopter(CPU* c);
void come_back_slowly(CPU* c);
void stop_turning_in_air(CPU* c);
void look_for_edge(CPU* c);
void turn_radius_in_air(CPU* c);
u32 speed_to_lean(CPU* c);
// vehicles_boss.cpp
u32 make_boss(CPU* c);
void end_boss(CPU* c);
u32 crew_gets_in(CPU* c);
void throw_crew_out(CPU* c);
void fling_crew(CPU* c);
u32 step_boss(CPU* c);
void move_legs_of_boss(CPU* c);
void begin_move_of_boss(CPU* c);
void step_legs_of_boss(CPU* c);
void boss_forgets(CPU* c);
void leap(CPU* c);
void leap_at_unit(CPU* c);
void step_leap(CPU* c);
void mend(CPU* c);
void throw_caught(CPU* c);
void announce(CPU* c);
u32 who_tells(CPU* c);
void tell_of_boss(CPU* c);
}

void battle_place_vehicles(CPU* c);  // placed_tank.cpp

// a custom level's placed vehicles (placed_tank.cpp), by the last field of their record in the PND's list: PLACED_TOYS
// follows the toys (the reader sets PLACED_TOYS_MARK in the vehicle's index until placed_tanks gives it the toys' one),
// PLACED_VEHICLE + n is vehicle n. placed_vehicle: a record is read, its type's vehicle written at `at`
const u32 PLACED_TOYS = 1, PLACED_TOYS_MARK = 0x4000, PLACED_VEHICLE = 0x100, VEHICLES = 84;
void placed_vehicle(u32 field, u32 at, u32 vehicle);
void placed_tanks();
void turret_team(CPU* c);     // turret_kit.cpp

// the base a custom level's placed turret or vehicle names (the field before that one, 1 for the first; 0 none), and the
// team that starts there, or `nearest` (ENG 800A5E90, 800A640C)
inline u32 placed_base(u32 field) { return field <= 6u ? field : 0u; }
u32 placed_team(u32 base, u32 nearest);
bool team_ally(u32 team, u32 other);   // two teams' records: has team the other for an ally? (GAME 800FC968)

// vehicles beside the disc's 84 (vehicle_set.cpp): their types' addresses in the battle, and the row one is made from
const u32 VEHICLES_DISC = 84, VEHICLES_NEW = 64;
const u32 VEHICLE_TYPES = PORT_RAM + 0x72000, VEHICLE_ROW = VEHICLE_TYPES + 4 * VEHICLES_NEW;   // 64 words, then 44

u32 vehicle_count();                         // 84 and the new ones
u32 vehicle_like(u32 number);                // the disc's vehicle it is made from; itself for the disc's
u32 vehicle_folder(u32 folder);              // a model's folder in BUDDIES.DAT, for a new one that of the vehicle it is like
u32 vehicle_slot(u32 slot, u32 table);       // where a type's address is, from its place in the game's table
u32 vehicle_number(u32 type);                // a type's own number: its +300 is that of the vehicle it is like
void vehicle_types_clear();                  // GAME 800F6B44
void vehicle_row_made(CPU* c);               // GAME 800F6E58
void vehicle_engine(u32 type);               // GAME 800F737C, its engine's sound; and its end
void vehicle_engine_end(u32 type);
u32 vehicle_toy(u32 number);                 // ... whose toy the type names: its own if it has one
