// shots.h - what the rewrite's shots_*.cpp share (family OURS_SHOTS, recomp/shots.inc). The fields of a shot and of its
// type are in game_records.h.
#pragma once
#include "game/console/psx.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/memory/stack_room.h"
#include "game/battle/weapons/weapon_set.h"
#include <initializer_list>

namespace shots {

using maths::random_number;
using maths::Vector;                       // the game keeps the three numbers one after the other, as s16

// How far one place is from another along a side of the map: a big map is wider than 16 bits
inline s32 apart(s32 place, s32 from) { return (s16)map_sub16((u32)place, (u32)from); }

inline Vector vector_at(u32 address) {
    return {(s16)mem_read16(address), (s16)mem_read16(address + 2), (s16)mem_read16(address + 4)};
}
inline void write_vector(u32 address, const Vector& v) {
    mem_write16(address, (u16)v.x);
    mem_write16(address + 2, (u16)v.y);
    mem_write16(address + 4, (u16)v.z);
}
// a place with the two bytes after it, as the game copies one
inline void copy_place(u32 to, u32 from) {
    const u32 first = mem_read32(from), second = mem_read32(from + 4);
    mem_write32(to, first);
    mem_write32(to + 4, second);
}
inline Vector get(const Fields<s16>& field, u32 record) { return vector_at(field.at(record, 0)); }
inline void set(const Fields<s16>& field, u32 record, const Vector& v) { write_vector(field.at(record, 0), v); }

inline void set_flag(const Field<u32>& flags, u32 record, u32 flag) { flags.set(record, flags(record) | flag); }

inline void clear_flag(const Field<u32>& flags, u32 record, u32 flag) { flags.set(record, flags(record) & ~flag); }

// ---- directions and angles (shots_motion.cpp). A direction is 4096 long, a turn is 4096 to a round
constexpr s32 ONE = 4096;
using maths::cosine;
using maths::sine;
s32 along(const Vector& v, const Vector& direction);   // the length of v along a direction
Vector turned_around(const Vector& v, s32 angle);      // as seen from above
Vector scaled(const Vector& v, s32 share);
// v turned by a 3 x 3 matrix of a record and then moved
Vector turned(const Fields<s16>& matrix, u32 record, const Vector& v, const Vector& moved);
Vector square(const Vector& a, const Vector& b);       // the vector square to two others; 0 for two alike
Vector direction_of(const Vector& v);          // v itself when it is zero
// Writes the direction of v at `to`, or nothing when v is zero
void write_direction(const Vector& v, u32 to);

// The number of the game's shot that a type of shot is taken for: its own, or for one of a weapon set what the set says.
// All that is picked by a shot's number goes by this.
inline u32 known_as(u32 type, ShotAspect aspect) { return weapon_set_shot_known_as(shot_type::number(type) & 0xFFFF, aspect); }

constexpr u32 SCRATCH = 24;                // so far under the stack of a routine of ours there is room for a vector of its own

// Calls a routine of the game's own from one of ours and gives back its result. The registers stay as they were.
u32 call_game(CPU* c, u32 routine, u32 a0 = 0, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0);
// the same for one that takes more than four numbers, twelve at most
u32 call_game(CPU* c, u32 routine, std::initializer_list<u32> arguments);

// The table of the game's routines that a record's kind has (shot::routines ...): 8 bytes each, what is to be added to the
// record's address before the call and then the routine. These are the places in it.
enum Method : u32 {
    END = 1,
    KIND = 3,                              // what it is: a unit, a crate ... (ThingKind, units.h)
    PERSON = 4,                            // of a unit: 1 for all that walk
    IS_HIT = 7,                            // (what hits it)
    TOUCHES = 11,                          // whether it touches anything where it is, which is hit then
    MOVE = 12,
    LAUNCH = 14,
    STEP = 15,
    IS_BLOW = 16,                          // 1: a blow, and not a shot
    FIRST_PLACE = 18,                      // of a blow: where it begins
    TOUCH = 19                             // (HIT_THEM): what a blow or an explosion touches is hit
};
u32 call_method(CPU* c, u32 routines, Method method, u32 record, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0);
inline u32 kind_of_thing(CPU* c, u32 one) { return call_method(c, thing::routines(one), KIND, one); }

using ::StackRoom;

// ---- how far an explosion reaches
constexpr u32 SMALLEST_REACH = 64;         // none is smaller
inline u32 blast_reach(u32 type) { const u32 reach = shot_type::reach(type); return reach > SMALLEST_REACH ? reach : SMALLEST_REACH; }
inline u32 upgraded_reach(u32 reach) { return (reach + reach / 2) & 0xFFFF; }   // that of an upgraded weapon
inline void set_reach(u32 the_shot, u32 reach) {
    shot::reach.set(the_shot, (u16)reach);
    shot::reach_squared.set(the_shot, reach * reach);
}

// ---- what is seen (shots_motion.cpp)
// A flame at the place whose address is `at`. A colour is blue, green and red, a byte each, from the highest; at its end
// it has a quarter of it, of which `end_mask` leaves some bits
void show_flame(CPU* c, u32 at, u32 look, u32 size, u32 colour, u32 end_mask);
constexpr u32 QUARTERED = 0x3F3F3F;        // for end_mask: all that is left of a quarter of a colour

// one of the sounds of the weapon that fired a shot, where the shot is
void play_sound(u32 which, u32 the_shot);

// what TOUCH is given to hit what it finds; with anything else it finds things and does nothing to them
constexpr u32 HIT_THEM = 1;

// the bit of an end's second argument that says to free the record's place too
constexpr u32 FREE_ITS_PLACE = 1;
// what the game itself passes to end a thing for good: that bit, and one that no shot looks at
constexpr u32 END_FOR_GOOD = 3;

}
