// shots.h - what flies out of a weapon, as the game keeps it: names for the fields of a shot and of its type, for the
// rewrite's shots_*.cpp (family OURS_SHOTS, recomp/shots.inc).
// The game's numbers: a map tile is 512 wide, y grows downward. A full turn is 4096. A direction or a share of something
// is a whole number too, 4096 standing for one.
#pragma once
#include "psx.h"

namespace shots {

// a number in a record of the game's: read with field(record), written with field.set(record, value)
template <class T> struct Field {
    u32 offset;
    T operator()(u32 record) const {
        if constexpr (sizeof(T) == 1) return (T)mem_read8(record + offset);
        else if constexpr (sizeof(T) == 2) return (T)mem_read16(record + offset);
        else return (T)mem_read32(record + offset);
    }
    void set(u32 record, T value) const {
        if constexpr (sizeof(T) == 1) mem_write8(record + offset, (u8)value);
        else if constexpr (sizeof(T) == 2) mem_write16(record + offset, (u16)value);
        else mem_write32(record + offset, (u32)value);
    }
    void set_bits(u32 record, T bits) const { set(record, (*this)(record) | bits); }
};

struct Vector { s32 x, y, z; };

// three s16 in a row in a record of the game's
struct VectorField {
    u32 offset;
    Vector operator()(u32 record) const {
        const Field<s16> x{offset}, y{offset + 2}, z{offset + 4};
        return {x(record), y(record), z(record)};
    }
    void set(u32 record, const Vector& v) const {
        const Field<s16> x{offset}, y{offset + 2}, z{offset + 4};
        x.set(record, (s16)v.x);
        y.set(record, (s16)v.y);
        z.set(record, (s16)v.z);
    }
};
constexpr VectorField vector_at{0}; // three s16 that are not part of a record: an argument, a place on the stack

// a shot: an object of 236 bytes, one of 70 places
namespace shot {
constexpr VectorField place{8};
constexpr VectorField velocity{52};       // how far it goes in a step
constexpr VectorField heading{60};        // the direction it goes in
constexpr Field<s16> speed{68};           // the length of its velocity
constexpr Field<u32> body{80};            // flags every object of the game has, Body below
constexpr Field<u32> reach_squared{152};  // the sphere it hits with: its radius times itself
constexpr Field<u16> reach{156};          // and its radius
constexpr Field<u32> type{184};           // address of its type's record
constexpr Field<s32> fuse{188};           // steps before it goes off, when its state has HAS_FUSE
constexpr Field<s16> small_steps{192};    // steps it still flies with a small sphere
constexpr Field<u16> thrust{196};         // not 0 while it may gain speed
constexpr Field<s32> drag{204};           // share of its velocity the air takes in a step
constexpr Field<u32> state{208};          // flags, State below
enum Body : u32 { FALLS = 4 };            // gravity pulls it
enum State : u32 { HAS_FUSE = 4, UPGRADED = 16 };
}

// a type of shot: 80 bytes the battle makes from a row of PROJECTILES.BIN
namespace shot_type {
constexpr Field<u8> kind{5};              // Kind below
constexpr Field<u8> damage{6};
constexpr Field<u16> top_speed{8};
constexpr Field<u16> speed_gain{10};      // in a step
constexpr Field<u16> speed_loss{16};      // in a step, for the kind that slows down
constexpr Field<u16> bend{18};            // angle its path turns by in a step
constexpr Field<u16> reach{22};           // radius of what it hits, once it has its own size
constexpr Field<u16> push{68};            // how hard it throws what it hits
enum Kind : u32 { RAY = 1, STRAIGHT = 2, FUSED = 3, SEEKER = 4 };
}

// Calls a routine of the game's own from one of ours and gives back its result. The registers stay as they were.
u32 call_game(CPU* c, u32 routine, u32 a0 = 0, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0);

}
