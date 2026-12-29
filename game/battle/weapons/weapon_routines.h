// weapon_routines.h - the weapon in a unit's hands, and the weapon sets.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// OURS_WEAPONS: the weapon in a unit's hands, from picking it up to the shot leaving it
// (recomp/weapons.inc, game/battle/weapons/weapons_*.cpp)
namespace weapons {
REC_API u32 tell_kind(CPU* c);
REC_API u32 take_place(CPU* c);
REC_API void give_place_back(CPU* c);
REC_API u32 make_unused(CPU* c);
REC_API u32 make(CPU* c);
REC_API void end(CPU* c);
REC_API void leave_battle(CPU* c);
REC_API void set_owner(CPU* c);
REC_API u32 number(CPU* c);
REC_API u32 shot_speed(CPU* c);
REC_API u32 become(CPU* c);
REC_API void find_barrels(CPU* c);
REC_API void find_barrels_of_boss(CPU* c);
REC_API void find_palms(CPU* c);
REC_API u32 safe_distance(CPU* c);
REC_API void forget(CPU* c);
REC_API void take_hold(CPU* c);
REC_API u32 seconds_left(CPU* c);
REC_API void place_muzzle(CPU* c);
REC_API void pull_in(CPU* c);
REC_API void show_sucked_in(CPU* c);
REC_API void show_ready(CPU* c);
REC_API void step_all(CPU* c);
REC_API u32 step(CPU* c);
REC_API u32 fire(CPU* c);
REC_API u32 may_fire(CPU* c);
}

// a weapon's or a shot's record with a weapon set's numbers (weapon_set.cpp): the game reads one at a time
const u32 WEAPON_SET_RECORD = PORT_RAM + 0x38000;
REC_API void weapon_set_crates();          // ENG 800A4858, before anything reads the battle's toys
REC_API void weapon_set_battle_toys();     // ENG 800A4858, after hidden_toys
REC_API void weapon_set_weapon(CPU* c);   // GAME 801044B4
REC_API void weapon_set_weapon_end(CPU* c);   // and its end
REC_API void weapon_set_shot(CPU* c);     // GAME 80107588
REC_API void weapon_set_thrown(CPU* c);   // GAME 8010BA54
REC_API void weapon_set_trail(CPU* c);          // GAME 8010BE04
u32 weapon_set_launch_effect_of(u32 number);    // for show_launch (effects_show.cpp): -> the shot whose effect it has
REC_API void weapon_set_end_effect(CPU* c);     // GAME 8010C83C
REC_API void weapon_set_toys(CPU* c);        // ENG 80073FE4
REC_API void weapon_set_names_end(CPU* c);   // the end of ENG 800742E8
REC_API void weapon_set_sound_load(CPU* c);   // SYS 8003F8A0
