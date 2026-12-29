// types.h - what the rewrite's types_*.cpp share (family OURS_TYPES, recomp/types.inc): how a battle gets the types of the
// vehicles, weapons and shots that can turn up in it ready. The disc has a row of numbers for every one there is; as the
// battle is loaded the ones it needs are picked (types_needed.cpp) and each becomes a type, a record of its own, with those
// numbers as the game counts them (types_rows.cpp). Once the models are read a vehicle learns its shape from its own
// (types_models.cpp) and a weapon gets the moves it is held with (types_poses.cpp). types_places.cpp lays out the room for
// the weapons and shots themselves. The fields of rows and types are in game_records.h.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "type_routines.h"
#include <algorithm>
#include <initializer_list>
#include <iterator>

namespace types {

// ---- the tables of the types: by number the address of each, 0 for one the battle does not have
const u32 VEHICLE_TABLE = ra(0x8011A3C0u);         // the disc's; those of the vehicles a set adds are elsewhere (vehicle_slot)
const u32 WEAPON_TABLE = ra(0x8011A528u);
const u32 SHOT_TABLE = ra(0x8011A698u);
constexpr u32 WEAPONS = 89, SHOTS = 83;

inline u32 vehicle_slot_of(u32 number) { return vehicle_slot(VEHICLE_TABLE + 4 * number, VEHICLE_TABLE); }
inline u32 vehicle_type_of(u32 number) { return mem_read32(vehicle_slot_of(number)); }
inline u32 weapon_type_of(u32 number) { return mem_read32(WEAPON_TABLE + 4 * number); }
inline u32 shot_type_of(u32 number) { return mem_read32(SHOT_TABLE + 4 * number); }

template <class List> bool is_in(const List& list, u32 number) { return std::find(std::begin(list), std::end(list), number) != std::end(list); }
inline bool is_in(std::initializer_list<u32> list, u32 number) { return std::find(list.begin(), list.end(), number) != list.end(); }

// ---- the type of one number, whose place is in the table, from its row (types_rows.cpp)
void fill_vehicle(CPU* c, u32 number, u32 row);
void fill_weapon(u32 number, u32 row);
void fill_shot(u32 number, u32 row, u32 kind);   // kind: the address of its word after the rows

// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.

// ---- which types a battle needs, each of them made from its row, in this order (types_needed.cpp)
void list_vehicles(CPU* c, u32 file);              // file: the disc's rows of each
void list_weapons(CPU* c, u32 file);
void list_shots(u32 file);

// ---- once the models and the moves are read
void finish_vehicles();                            // what each vehicle's model says of it (types_models.cpp)
void find_propellers(CPU* c);                      // and the pictures of the propellers that turn
void set_weapon_moves();                           // the moves of a Buddy with each weapon in hand (types_poses.cpp),
void set_weapon_colours();                         // and the colours of its model

// ---- room for the weapons and the shots themselves (types_places.cpp)
void lay_out_weapons();                            // a battle begins: all their places are free,
void lay_out_shots();
void make_weapons(CPU* c);                         // and there is memory for them
void make_shots(CPU* c);

// What the game decides about a weapon by its number: BETTER and LONG_SOUND of weapon_type::flags
u16 weapon_marks_by_number(u32 number);

} // namespace types
