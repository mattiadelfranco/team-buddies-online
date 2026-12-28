// weapons.h - what the rewrite's weapons_*.cpp share (family OURS_WEAPONS, recomp/weapons.inc). A weapon is the thing in
// someone's hands or on a vehicle; its fields and those of its type are in game_records.h (weapon, weapon_type). What
// flies out of it is another family, OURS_SHOTS: the ways to call the game's routines are the same, from shots.h.
#pragma once
#include "shots.h"
#include "region.h"

namespace weapons {
using shots::call_game;
using shots::call_method;
using shots::kind_of_thing;

// weapons with something of their own in the code
constexpr u32 FIRST_WEAPON = 0;                  // the game's row 0: on the boss it is one of the boss's own
constexpr u32 ARMAGEDDON_BARREL = 11;            // it is not fired: it counts down and goes off
constexpr u32 BOSS_WEAPON = 81, BOSS_SECOND_WEAPON = 82;
constexpr u32 NO_WEAPON = 85;                    // a row that stands for none
constexpr u32 BOSS_VEHICLE = 81;                 // the boss's row among the vehicles

inline u32 number_of(u32 the_weapon) { return weapon::number(weapon::type(the_weapon)); }

// These shoot out of the body of who has them, an animal or a monster: they have no model of their own.
constexpr u32 BODY_WEAPONS[] = {37, 40, 86, 87};
inline bool is_part_of_body(u32 number) {
    for (const u32 one : BODY_WEAPONS)
        if (number == one) return true;
    return false;
}

// Whatever was drawn for it is taken off the screen
void stop_drawing(CPU* c, u32 the_weapon);
}
