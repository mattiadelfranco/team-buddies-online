// vehicle_routines.h - what a vehicle or a turret does, driven or empty, and how a level or a crate gives one.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// OURS_VEHICLES (recomp/vehicles_ours.inc, game/battle/vehicles/vehicles_*.cpp): what a vehicle or a turret does, driven or empty
namespace vehicles_ours {
// vehicles_life.cpp
REC_API u32 create(CPU* c);
REC_API u32 take_place(CPU* c);
REC_API u32 make(CPU* c);
REC_API void give_place_back(CPU* c);
REC_API void end(CPU* c);
REC_API void leave_battle(CPU* c);
REC_API void forget(CPU* c);
REC_API void step_all(CPU* c);
REC_API u32 nearest(CPU* c);
REC_API u32 nearest_of_species(CPU* c);
REC_API u32 is_there_one(CPU* c);
REC_API u32 which_seat(CPU* c);
REC_API u32 which_crate(CPU* c);
REC_API u32 taken_seats(CPU* c);
REC_API u32 empty_seats(CPU* c);
REC_API u32 hidden_from(CPU* c);
REC_API u32 friction(CPU* c);
REC_API u32 tell_kind(CPU* c);
REC_API u32 tell_sort(CPU* c);
REC_API void does_nothing(CPU* c);
// vehicles_seats.cpp
REC_API void seat_taken(CPU* c);
REC_API void seat_left(CPU* c);
REC_API void place_seats(CPU* c);
REC_API void place_riders(CPU* c);
REC_API u32 half_round(CPU* c);
REC_API u32 can_look(CPU* c);
REC_API u32 pick_up(CPU* c);
REC_API void drop_crates(CPU* c);
// vehicles_guns.cpp
REC_API void step_gun(CPU* c);
REC_API void begin_to_shoot(CPU* c);
REC_API void stop_shooting(CPU* c);
REC_API void step_weapons(CPU* c);
REC_API void step_sounds(CPU* c);
REC_API void sound_of_turning(CPU* c);
// vehicles_step.cpp
REC_API u32 step(CPU* c);
REC_API void blow_up(CPU* c);
REC_API void set_length_to_one(CPU* c);
REC_API void smoke(CPU* c);
REC_API void is_hit(CPU* c);
REC_API void sound_of_engine(CPU* c);
// vehicles_turret.cpp
REC_API u32 make_turret(CPU* c);
REC_API void end_turret(CPU* c);
REC_API void turret_forgets(CPU* c);
REC_API void turret_is_hit(CPU* c);
REC_API u32 nearest_enemy(CPU* c);
REC_API u32 step_turret(CPU* c);
REC_API void steer_turret(CPU* c);
// vehicles_wheels.cpp
REC_API void before_steps(CPU* c);
REC_API u32 make_moving(CPU* c);
REC_API void end_moving(CPU* c);
REC_API u32 step_moving(CPU* c);
REC_API void turn_gun(CPU* c);
REC_API void move_wheels(CPU* c);
REC_API void stay_on_ground(CPU* c);
// vehicles_frame.cpp
REC_API void find_turn(CPU* c);
REC_API void find_axes(CPU* c);
REC_API void find_axes_of_walker(CPU* c);
REC_API void fall_asleep(CPU* c);
REC_API void stay_on_map(CPU* c);
REC_API void angles_of_turn(CPU* c);
REC_API void trail_of_wheels(CPU* c);
REC_API void middle_of_front(CPU* c);
REC_API void count_steep_wheels(CPU* c);
REC_API void kick_back(CPU* c);
REC_API void push_all(CPU* c);
REC_API void untangle(CPU* c);
// vehicles_touch.cpp
REC_API void stay_off_things(CPU* c);
// vehicles_drive.cpp
REC_API u32 make_four_wheels(CPU* c);
REC_API void end_four_wheels(CPU* c);
REC_API void steer_four_wheels(CPU* c);
REC_API void turn_radius_of_wheels(CPU* c);
REC_API u32 make_two_wheels(CPU* c);
REC_API void end_two_wheels(CPU* c);
REC_API void steer_two_wheels(CPU* c);
REC_API void find_axes_of_two_wheels(CPU* c);
REC_API u32 make_tracked(CPU* c);
REC_API void end_tracked(CPU* c);
REC_API void steer_tracks(CPU* c);
REC_API void turn_radius_of_tracks(CPU* c);
REC_API void sound_of_tracks(CPU* c);
// vehicles_hover.cpp
REC_API u32 make_hover(CPU* c);
REC_API void end_hover(CPU* c);
REC_API void steer_hover(CPU* c);
REC_API void stop_turning(CPU* c);
REC_API u32 make_saucer(CPU* c);
REC_API void end_saucer(CPU* c);
REC_API void steer_saucer(CPU* c);
REC_API void float_over_ground(CPU* c);
// vehicles_walker.cpp
REC_API u32 make_walker(CPU* c);
REC_API void end_walker(CPU* c);
REC_API void steer_walker(CPU* c);
REC_API void walker_stays_on_ground(CPU* c);
REC_API void move_legs(CPU* c);
REC_API void begin_move(CPU* c);
REC_API void step_moves(CPU* c);
REC_API void step_kick(CPU* c);
// vehicles_flight.cpp
REC_API u32 make_aeroplane(CPU* c);
REC_API void end_aeroplane(CPU* c);
REC_API void steer_aeroplane(CPU* c);
REC_API void fly_aeroplane(CPU* c);
REC_API void move_parts_of_aeroplane(CPU* c);
REC_API void come_back(CPU* c);
REC_API u32 make_helicopter(CPU* c);
REC_API void end_helicopter(CPU* c);
REC_API void steer_helicopter(CPU* c);
REC_API void fly_helicopter(CPU* c);
REC_API void move_parts_of_helicopter(CPU* c);
REC_API void come_back_slowly(CPU* c);
REC_API void stop_turning_in_air(CPU* c);
REC_API void look_for_edge(CPU* c);
REC_API void turn_radius_in_air(CPU* c);
REC_API u32 speed_to_lean(CPU* c);
// vehicles_boss.cpp
REC_API u32 make_boss(CPU* c);
REC_API void end_boss(CPU* c);
REC_API u32 crew_gets_in(CPU* c);
REC_API void throw_crew_out(CPU* c);
REC_API void fling_crew(CPU* c);
REC_API u32 step_boss(CPU* c);
REC_API void move_legs_of_boss(CPU* c);
REC_API void begin_move_of_boss(CPU* c);
REC_API void step_legs_of_boss(CPU* c);
REC_API void boss_forgets(CPU* c);
REC_API void leap(CPU* c);
REC_API void leap_at_unit(CPU* c);
REC_API void step_leap(CPU* c);
REC_API void mend(CPU* c);
REC_API void throw_caught(CPU* c);
REC_API void announce(CPU* c);
REC_API u32 who_tells(CPU* c);
REC_API void tell_of_boss(CPU* c);
}

REC_API void battle_place_vehicles(CPU* c);  // placed_tank.cpp

// a custom level's placed vehicles (placed_tank.cpp), by the last field of their record in the PND's list: PLACED_TOYS
// follows the toys (the reader sets PLACED_TOYS_MARK in the vehicle's index until placed_tanks gives it the toys' one),
// PLACED_VEHICLE + n is vehicle n. placed_vehicle: a record is read, its type's vehicle written at `at`
const u32 PLACED_TOYS = 1, PLACED_TOYS_MARK = 0x4000, PLACED_VEHICLE = 0x100, VEHICLES = 84;
REC_API void placed_vehicle(u32 field, u32 at, u32 vehicle);
REC_API void placed_tanks();
// a turret built from crates is carried and placed by hand (turret_kit.cpp); called from the recompiler's patches
REC_API bool turret_kit(u32 crate);
REC_API u32 turret_kit_open(u32 crate, u32 flags);
REC_API u32 turret_kit_item(u32 crate, u32 item);
REC_API bool turret_kit_pack(CPU* c, u32 crate, u32 toy, u32 who);
REC_API bool turret_place(CPU* c, u32 crate, u32 toy, u32 who, u32& place);
REC_API bool turret_kit_draw(CPU* c);
REC_API void turret_team(CPU* c);
void turret_joins(u32 turret, u32 who);   // the same for the port's own code: what came out, who opened the crate, 0 either
REC_API bool turret_toy(u32 toy);     // a toy that is a turret; a computer's team may build one more (big_pad_ai.cpp)
REC_API bool turret_room(u32 team);

// the base a custom level's placed turret or vehicle names (the field before that one, 1 for the first; 0 none), and the
// team that starts there, or `nearest` (recomp/region_*.inc: ENG 800A5E90, 800A640C)
inline u32 placed_base(u32 field) { return field <= 6u ? field : 0u; }
REC_API u32 placed_team(u32 base, u32 nearest);
REC_API bool team_ally(u32 team, u32 other);   // two teams' records: has team the other for an ally? (GAME 800FC968)

// vehicles beside the disc's 84 (vehicle_set.cpp): their types' addresses in the battle, and the row one is made from
const u32 VEHICLES_DISC = 84, VEHICLES_NEW = 64;
const u32 VEHICLE_TYPES = PORT_RAM + 0x72000, VEHICLE_ROW = VEHICLE_TYPES + 4 * VEHICLES_NEW;   // 64 words, then 44

REC_API u32 vehicle_count();                         // 84 and the new ones
REC_API u32 vehicle_like(u32 number);                // the disc's vehicle it is made from; itself for the disc's
REC_API u32 vehicle_folder(u32 folder);              // a model's folder in BUDDIES.DAT, for a new one that of the vehicle it is like
REC_API u32 vehicle_slot(u32 slot, u32 table);       // where a type's address is, from its place in the game's table
REC_API u32 vehicle_number(u32 type);                // a type's own number: its +300 is that of the vehicle it is like
REC_API void vehicle_types_clear();                  // GAME 800F6B44
REC_API void vehicle_row_made(CPU* c);               // GAME 800F6E58
REC_API void vehicle_engine(u32 type);               // GAME 800F737C, its engine's sound; and its end
REC_API void vehicle_engine_end(u32 type);
REC_API u32 vehicle_toy(u32 number);                 // ... whose toy the type names: its own if it has one
REC_API void vehicle_sounds(CPU* c);                 // SYS 8003F6BC
