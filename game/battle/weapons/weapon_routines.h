// weapon_routines.h - the weapon in a unit's hands, and the weapon sets.
#pragma once
#include "game/recompiled/rec.h"

// The weapon in a unit's hands, from picking it up to the shot leaving it
// (game/battle/weapons/weapons_*.cpp)
namespace weapons {
u32 tell_kind(CPU* c);
u32 take_place(CPU* c);
void give_place_back(CPU* c);
u32 make_unused(CPU* c);
u32 make(CPU* c);
void end(CPU* c);
void leave_battle(CPU* c);
void set_owner(CPU* c);
u32 number(CPU* c);
u32 shot_speed(CPU* c);
u32 become(CPU* c);
void find_barrels(CPU* c);
void find_barrels_of_boss(CPU* c);
void find_palms(CPU* c);
u32 safe_distance(CPU* c);
void forget(CPU* c);
void take_hold(CPU* c);
u32 seconds_left(CPU* c);
void place_muzzle(CPU* c);
void pull_in(CPU* c);
void show_sucked_in(CPU* c);
void show_ready(CPU* c);
void step_all(CPU* c);
u32 step(CPU* c);
u32 fire(CPU* c);
u32 may_fire(CPU* c);
}

// a weapon's or a shot's record with a weapon set's numbers (weapon_set.cpp): the game reads one at a time
const u32 WEAPON_SET_RECORD = PORT_RAM + 0x38000;
void weapon_set_crates();          // ENG 800A4858, before anything reads the battle's toys
void weapon_set_battle_toys();     // ENG 800A4858, after hidden_toys
u32 weapon_set_first_weapon();     // the toy of the weapon Buddies begin with where one red crate builds none, 0 none
void weapon_set_weapon(CPU* c);   // GAME 801044B4
void weapon_set_weapon_end(CPU* c);   // and its end
void weapon_set_shot(CPU* c);     // GAME 80107588
void weapon_set_thrown(CPU* c);   // GAME 8010BA54
void weapon_set_trail(CPU* c);          // GAME 8010BE04
void weapon_set_end_effect(CPU* c);     // GAME 8010C83C
void weapon_set_toys(CPU* c);        // ENG 80073FE4
