// type_routines.h - the types of the vehicles, weapons and shots a battle needs, made ready as it is loaded.
#pragma once
#include "game/recompiled/rec.h"

// The types of the vehicles, weapons and shots a battle needs, made ready as it is loaded
// its routines (game/battle/models/types_*.cpp):
namespace types {
u32 find_vehicle_type(CPU* c);
void list_vehicles(CPU* c);
void list_weapons(CPU* c);
void list_shots(CPU* c);
void vehicle_from_row(CPU* c);
void weapon_from_row(CPU* c);
void shot_from_row(CPU* c);
void finish_vehicles(CPU* c);
void set_weapon_colours(CPU* c);
void set_weapon_moves(CPU* c);
void begin_vehicle_list(CPU* c);
void begin_weapon_list(CPU* c);
void begin_shot_list(CPU* c);
void end_list(CPU* c);
u32 weapons_list(CPU* c);
u32 weapons_memory(CPU* c);
u32 shots_list(CPU* c);
u32 shots_memory(CPU* c);
}
