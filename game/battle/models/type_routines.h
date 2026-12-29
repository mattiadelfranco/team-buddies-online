// type_routines.h - the types of the vehicles, weapons and shots a battle needs, made ready as it is loaded.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// OURS_TYPES: the types of the vehicles, weapons and shots a battle needs, made ready as it is loaded
// its routines (recomp/types.inc, game/battle/models/types_*.cpp):
namespace types {
REC_API u32 find_vehicle_type(CPU* c);
REC_API void list_vehicles(CPU* c);
REC_API void list_weapons(CPU* c);
REC_API void list_shots(CPU* c);
REC_API void vehicle_from_row(CPU* c);
REC_API void weapon_from_row(CPU* c);
REC_API void shot_from_row(CPU* c);
REC_API void finish_vehicles(CPU* c);
REC_API void find_propellers(CPU* c);
REC_API void set_weapon_colours(CPU* c);
REC_API void set_weapon_moves(CPU* c);
REC_API void begin_vehicle_list(CPU* c);
REC_API void begin_weapon_list(CPU* c);
REC_API void begin_shot_list(CPU* c);
REC_API void end_list(CPU* c);
REC_API void weapons_list(CPU* c);
REC_API void weapons_memory(CPU* c);
REC_API void shots_list(CPU* c);
REC_API void shots_memory(CPU* c);
}
