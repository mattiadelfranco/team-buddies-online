// shots.h - what the rewrite's shots_*.cpp share (family OURS_SHOTS, recomp/shots.inc). The fields of a shot and of its
// type are in game_records.h.
#pragma once
#include "psx.h"
#include "game_records.h"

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

// Calls a routine of the game's own from one of ours and gives back its result. The registers stay as they were.
u32 call_game(CPU* c, u32 routine, u32 a0 = 0, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0);


// The table of the game's routines that a record's kind has (shot::routines ...): 8 bytes each, what is to be added to the
// record's address before the call and then the routine. These are the places in it.
enum Method : u32 { END = 1, LAUNCH = 14, STEP = 15 };
u32 call_method(CPU* c, u32 routines, Method method, u32 record, u32 a1 = 0, u32 a2 = 0);

// the bit of an end's second argument that says to free the record's place too
constexpr u32 FREE_ITS_PLACE = 1;
// what the game itself passes to end a thing for good: that bit, and one that no shot looks at
constexpr u32 END_FOR_GOOD = 3;

}
