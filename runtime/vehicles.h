// vehicles.h - what the rewrite's vehicles_*.cpp share (family OURS_VEHICLES, recomp/vehicles_ours.inc): what a vehicle or
// a turret does. Its fields and those of its type are in game_records.h (vehicle, vehicle_type). The unit's side of riding
// is unit_ride.cpp; which types there are is vehicle_set.cpp; the ways to call the game's routines are those of shots.h.
#pragma once
#include "region.h"
#include "shots.h"
#include <algorithm>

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
    THROW = 12,                                  // a crate's, in the same place: (an angle, how fast, how fast upwards)
    HIDDEN_FROM = 12,                            // (a unit, whether only its own looks count)
    STEP = 13,                                   // -> 0: it is no more
    HARM_OF_SHOT = 13,                           // a shot's, in the same place: how much life it takes
    STEERS = 14,                                 // its controls: the pad's or the computer's
    SOUND_OF_ENGINE = 15,
    KICKS_BACK = 16,                             // its own shot pushes it
    TURN_GUN = 17,                               // turns what its gunner aims with
    BEFORE_STEPS = 18,                           // the step before all of them take one
    MOVE_WHEELS = 19,                            // what acts on them moves them
    SAY = 20,                                    // a unit's, in the same place: (a sound, how loud, where, 0 at the unit)
    FIND_TURN = 20,                              // its own place and turn, from those of its wheels
    FIND_AXES = 21,                              // the turn alone
    STAY_OFF_THINGS = 22,
    STAY_ON_GROUND = 23,
    STAY_ON_MAP = 24,
    PLACE_PARTS = 25,                            // the parts of its model that move by themselves
    TURN_RADIUS = 26                             // vehicle::turning_radius, for the computer's driver
};
inline u32 call_method(CPU* c, u32 one, Method method, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0) {
    return shots::call_method(c, thing::routines(one), (shots::Method)method, one, a1, a2, a3);
}

// a position, a velocity: the two bytes after its three numbers go with them, as the game clears one
inline void clear_position(u32 at) {
    mem_write32(at, 0);
    mem_write32(at + 4, 0);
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

const u32 TEXTS_AT = ra(0x80046B14u);            // -> the level's texts, the address of each
const u32 HINT = ra(0x800C0498u), HINT_SINCE = ra(0x800C045Cu);   // the text at the foot of the screen, and the battle's step it came in
inline u32 text_of_level(u32 which) { return mem_read32(mem_read32(TEXTS_AT) + which); }

// ---- the game's routines that more than one file calls
const u32 ROUTINE_STOP_SOUND = ra(0x8003E4B4u);
const u32 ROUTINE_START_SOUND = ra(0x800401ECu); // (a sound's number, a place, how loud): the sound, 0 none
const u32 ROUTINE_SHOW_AGAIN = ra(0x800779A8u);  // (a thing): what made it invisible is over
const u32 ROUTINE_SOUND_OF_TURNING = ra(0x800F59E4u); // (a vehicle): `sound_of_turning`

u32 new_weapon(CPU* c, u32 the_vehicle, u32 number);     // one more in the battle, the vehicle's
// How each species ends: as what it is made from, whose routine is given, and then its place in the list is free again
void end_as(CPU* c, u32 its_routines, u32 routine);
void play_engine(CPU* c, u32 the_vehicle, s32 effort);   // its engine is heard working so hard, of 4096 (vehicles_step.cpp)

// ---- directions and a vehicle's turn (vehicles_frame.cpp)
shots::Vector to_length_one(CPU* c, u32 the_vehicle, const shots::Vector& v);    // a direction, 4096 long
void set_axes(u32 the_vehicle, const shots::Vector& across, const shots::Vector& down, const shots::Vector& ahead);

inline s32 within_16_bits(s64 number) { return (s32)std::clamp<s64>(number, -32768, 32767); }
// The direction square to two others, 4096 long as they are. The game has the console's unit make it for vehicles, which
// keeps what is too long at the most that fits; for shots it does not (shots::square)
shots::Vector square_to_both(const shots::Vector& a, const shots::Vector& b);

void effect_over(CPU* c, u32 which, u32 place);  // dust and the like, a little over a place
// how far its wheels may go on the map
struct Edges { s32 least_x, most_x, least_z, most_z; };
Edges edges_for_wheels();

// which seat of a vehicle a unit has, NO_SEAT none
constexpr s32 NO_SEAT = -1;
s32 seat_of(u32 the_vehicle, u32 the_unit);
}
