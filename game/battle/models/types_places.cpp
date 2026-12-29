// types_places.cpp - the rewrite, family OURS_TYPES: room for the weapons and the shots of a battle, laid out before it
// starts. How many of each there may be battle_lists.cpp says. The vehicles' room is made in mode_lists.cpp; here is
// what the game does with the lists of all three as its code comes into memory and leaves it.
//
// Each routine here stands for one of the game's (recomp/types.inc) and leaves the same memory.
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/lists.h"
#include "types.h"

namespace types {
namespace {

const u32 VEHICLE_LIST = ra(0x80119800u);          // game_list, as the two below
const u32 WEAPON_LIST = ra(0x801198D8u), WEAPON_RECORDS = ra(0x8011A520u);
const u32 SHOT_LIST = ra(0x801198F8u), SHOT_RECORDS = ra(0x8011A690u);   // -> the first
const u32 WORD_A68C = ra(0x8011A68Cu);             // cleared with the weapons

const u32 MAKE_UNUSED_WEAPON = ra(0x801046ECu), MAKE_UNUSED_SHOT = ra(0x801077FCu);   // (a place)

// Memory for so many records, how many they are in front of it
void make_room(CPU* c, u32 records_at, u32 places, u32 size, u32 make_unused) {
    constexpr u32 COUNT_BYTES = 8;
    const u32 memory = battle_storage::take(COUNT_BYTES + places * size), first = memory + COUNT_BYTES;
    mem_write32(memory, places);
    for (u32 place = 0; place < places; place++) call_game(c, make_unused, first + place * size);
    mem_write32(records_at, first);
}

} // namespace

void lay_out_weapons() { lists::lay_out_list(WEAPON_LIST, gun_places()); }
void lay_out_shots() { lists::lay_out_list(SHOT_LIST, shot_places()); }

void make_weapons(CPU* c) {
    make_room(c, WEAPON_RECORDS, gun_places(), weapon::SIZE, MAKE_UNUSED_WEAPON);
    mem_write32(WORD_A68C, 0);
}

void make_shots(CPU* c) { make_room(c, SHOT_RECORDS, shot_places(), shot::SIZE, MAKE_UNUSED_SHOT); }

// ---------------------------------------------------------------- still called by their addresses (recomp/types.inc)
void begin_vehicle_list(CPU*) { lists::forget_rows_of(VEHICLE_LIST); }   // GAME 800F2AA4: the game's code comes into memory
void begin_weapon_list(CPU*) { lists::forget_rows_of(WEAPON_LIST); }     // GAME 80103D50
void begin_shot_list(CPU*) { lists::forget_rows_of(SHOT_LIST); }         // GAME 801071CC
void end_list(CPU*) {}                                                   // GAME 800F2AC8, 80103D74, 801071F0: nothing to give back
u32 weapons_list(CPU*) { lay_out_weapons(); return 1; }                  // GAME 80102FD4
u32 weapons_memory(CPU* c) { make_weapons(c); return 1; }                // GAME 80102FFC
u32 shots_list(CPU*) { lay_out_shots(); return 1; }                      // GAME 80106D84
u32 shots_memory(CPU* c) { make_shots(c); return 1; }                    // GAME 80106DAC

} // namespace types
