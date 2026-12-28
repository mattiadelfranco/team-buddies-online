// vehicles.h - what the rewrite's vehicles_*.cpp share (family OURS_VEHICLES, recomp/vehicles_ours.inc): what a vehicle or
// a turret does. Its fields and those of its type are in game_records.h (vehicle, vehicle_type). The unit's side of riding
// is unit_ride.cpp; which types there are is vehicle_set.cpp; the ways to call the game's routines are those of shots.h.
#pragma once
#include "region.h"
#include "shots.h"

namespace vehicles_ours {
using shots::call_game;
using shots::copy_place;

const u32 LIST = ra(0x8011736Cu);                // the vehicles of the battle (game_list)
const u32 RECORDS_AT = ra(0x80117EF4u);          // -> the record of the first place
const u32 BOSS_WEAPON_AT = ra(0x8011A68Cu);      // -> the weapon that BOMBER or BOSS has beside its own, 0 none

// vehicles with something of their own in the code, by their number
constexpr u32 BOMBER = 80, BOSS = 81;

// The routines each species has in its table (vehicle::routines)
enum Method : u32 {
    END = 1,                                     // (what to do besides)
    FORGET = 2,                                  // (a thing that is no more)
    KIND = 3,                                    // ThingKind
    LEAVE_BATTLE = 6,
    IS_HIT = 7,                                  // (what hits it)
    LOSES_LIFE = 9,
    USES_AMMO = 11,
    HIDDEN_FROM = 12,                            // (a unit, whether only its own looks count)
    STEP = 13,                                   // -> 0: it is no more
    SOUND_OF_ENGINE = 15,
    SHOT_PUSHES = 17,                            // its own shot pushes it back
    BEFORE_STEPS = 18                            // the step before all of them take one
};
inline u32 call_method(CPU* c, u32 one, Method method, u32 a1 = 0, u32 a2 = 0) {
    return shots::call_method(c, thing::routines(one), (shots::Method)method, one, a1, a2);
}

inline u32 record_of(u32 place) { return mem_read32(RECORDS_AT) + place * vehicle_size(); }

// The vehicles of the battle, one after the other. The next one is looked up first: this one may end meanwhile
template <class Do> void each(Do&& what) {
    for (u32 place = game_list::first(LIST); place != game_list::END;) {
        const u32 one = record_of(place);
        place = game_list::next(LIST, place);
        what(one);
    }
}

const u32 BATTLE_CLOCK = ra(0x800C048Cu);        // in steps
const u32 EFFECTS_VOLUME = ra(0x8004CF56u);      // s16, of 4096: how loud the settings want sounds

// ---- the game's routines that more than one file calls
const u32 ROUTINE_STOP_SOUND = ra(0x8003E4B4u);
const u32 ROUTINE_START_SOUND = ra(0x800401ECu); // (a sound's number, a place, how loud): the sound, 0 none
const u32 ROUTINE_SHOW_AGAIN = ra(0x800779A8u);  // (a thing): what made it invisible is over
const u32 ROUTINE_SOUND_OF_TURNING = ra(0x800F59E4u); // (a vehicle): `sound_of_turning`

// which seat of a vehicle a unit has, NO_SEAT none
constexpr s32 NO_SEAT = -1;
s32 seat_of(u32 the_vehicle, u32 the_unit);
}
