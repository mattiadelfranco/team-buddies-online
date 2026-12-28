// shots.h - what the rewrite's shots_*.cpp share (family OURS_SHOTS, recomp/shots.inc). The fields of a shot and of its
// type are in game_records.h.
#pragma once
#include "psx.h"
#include "game_records.h"
#include <initializer_list>

namespace shots {

// a place, a velocity or a direction: the game keeps the three numbers one after the other, as s16
struct Vector { s32 x, y, z; };

inline Vector vector_at(u32 address) {
    return {(s16)mem_read16(address), (s16)mem_read16(address + 2), (s16)mem_read16(address + 4)};
}
inline void write_vector(u32 address, const Vector& v) {
    mem_write16(address, (u16)v.x);
    mem_write16(address + 2, (u16)v.y);
    mem_write16(address + 4, (u16)v.z);
}
inline Vector get(const Fields<s16>& field, u32 record) { return vector_at(field.at(record, 0)); }
inline void set(const Fields<s16>& field, u32 record, const Vector& v) { write_vector(field.at(record, 0), v); }

inline void set_flag(const Field<u32>& flags, u32 record, u32 flag) { flags.set(record, flags(record) | flag); }

inline void clear_flag(const Field<u32>& flags, u32 record, u32 flag) { flags.set(record, flags(record) & ~flag); }

// ---- directions and angles (shots_motion.cpp). A direction is 4096 long, a turn is 4096 to a round
constexpr s32 ONE = 4096;
s32 sine(s32 angle);
s32 cosine(s32 angle);
s32 along(const Vector& v, const Vector& direction);   // the length of v along a direction
Vector turned_around(const Vector& v, s32 angle);      // as seen from above
// Writes the direction of v at `to`, or nothing when v is zero
void write_direction(CPU* c, const Vector& v, u32 to);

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
    MOVE = 12,
    LAUNCH = 14,
    STEP = 15,
    FIRST_PLACE = 18,                      // of a blow: where it begins
    TOUCH = 19                             // (HIT_THEM): what a blow or an explosion touches is hit
};
u32 call_method(CPU* c, u32 routines, Method method, u32 record, u32 a1 = 0, u32 a2 = 0);
inline u32 kind_of_thing(CPU* c, u32 one) { return call_method(c, thing::routines(one), KIND, one); }

// what TOUCH is given to hit what it finds; with anything else it finds things and does nothing to them
constexpr u32 HIT_THEM = 1;

// the bit of an end's second argument that says to free the record's place too
constexpr u32 FREE_ITS_PLACE = 1;
// what the game itself passes to end a thing for good: that bit, and one that no shot looks at
constexpr u32 END_FOR_GOOD = 3;

}
