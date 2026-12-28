// types_places.cpp - the rewrite, family OURS_TYPES: room for the weapons and the shots of a battle, laid out before it
// starts. How many of each there may be battle_lists.cpp says. The vehicles' room is made in mode_lists.cpp; here is
// what the game does with the lists of all three as its code comes into memory and leaves it.
//
// Each routine here stands for one of the game's (recomp/types.inc) and leaves the same memory.
#include "types.h"

namespace types {
namespace {

const u32 VEHICLE_LIST = ra(0x80119800u);          // game_list, as the two below
const u32 WEAPON_LIST = ra(0x801198D8u), WEAPON_RECORDS = ra(0x8011A520u);
const u32 SHOT_LIST = ra(0x801198F8u), SHOT_RECORDS = ra(0x8011A690u);   // -> the first
const u32 WORD_A68C = ra(0x8011A68Cu);             // cleared with the weapons
const u32 NAME_OF_WEAPONS = ra(0x800C79F8u);       // the text their memory is known by

const u32 ROUTINE_TAKE_MEMORY = ra(0x8003D44Cu);   // (bytes, which end of it, a name) -> memory until the battle ends
const u32 ROUTINE_EMPTY_LIST = ra(0x80074834u);    // (a list): it has no places yet
const u32 ROUTINE_LAY_OUT_LIST = ra(0x8007490Cu);  // (a list, how many places)
const u32 MAKE_UNUSED_WEAPON = ra(0x801046ECu), MAKE_UNUSED_SHOT = ra(0x801077FCu);   // (a place)

void lay_out(CPU* c, u32 list, u32 places) {
    call_game(c, ROUTINE_LAY_OUT_LIST, list, places);
    c->r[2] = 1;
}

// Memory for so many records, how many they are in front of it
void make_room(CPU* c, u32 records_at, u32 places, u32 size, u32 name, u32 make_unused) {
    constexpr u32 COUNT_BYTES = 8;
    const u32 memory = call_game(c, ROUTINE_TAKE_MEMORY, COUNT_BYTES + places * size, 0, name), first = memory + COUNT_BYTES;
    mem_write32(memory, places);
    for (u32 place = 0; place < places; place++) call_game(c, make_unused, first + place * size);
    mem_write32(records_at, first);
    c->r[2] = 1;
}

} // namespace

// GAME 800F2AA4 (), 80103D50 (), 801071CC ()
void begin_vehicle_list(CPU* c) { call_game(c, ROUTINE_EMPTY_LIST, VEHICLE_LIST); }
void begin_weapon_list(CPU* c) { call_game(c, ROUTINE_EMPTY_LIST, WEAPON_LIST); }
void begin_shot_list(CPU* c) { call_game(c, ROUTINE_EMPTY_LIST, SHOT_LIST); }

// GAME 800F2AC8 (), 80103D74 (), 801071F0 (): a list has nothing to give back
void end_list(CPU*) {}

// GAME 80102FD4 (), 80102FFC ()
void weapons_list(CPU* c) { lay_out(c, WEAPON_LIST, gun_places()); }
void weapons_memory(CPU* c) {
    make_room(c, WEAPON_RECORDS, gun_places(), weapon::SIZE, NAME_OF_WEAPONS, MAKE_UNUSED_WEAPON);
    mem_write32(WORD_A68C, 0);
}

// GAME 80106D84 (), 80106DAC ()
void shots_list(CPU* c) { lay_out(c, SHOT_LIST, shot_places()); }
void shots_memory(CPU* c) { make_room(c, SHOT_RECORDS, shot_places(), shot::SIZE, 0, MAKE_UNUSED_SHOT); }

} // namespace types
