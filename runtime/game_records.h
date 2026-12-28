// game_records.h - the fields of the game's records, by name: the one place that says where in a unit, a team, a
// crate or a stacking pad a value lies, how wide it is and what it means.
//
// The records stay the game's own bytes in its RAM, in its layout: a field here is a name over the same bytes, so
// code that goes through it leaves the memory the game's own code leaves (tools/same_run.py is the proof).
//   unit::life(buddy)                 reads it
//   unit::hurt.set(buddy, 0)          writes it
//   unit::team.at(buddy)              its address, for a routine of the game that takes one
//   team::units(team, place)          one of a row of them
// A record is told by its address in RAM (u32); a field that holds another record's address says "->".
//
// Adding to it: a field gets its line here the first time code of the port needs it, in its record's block, in the
// order of the offsets, with a comment that says what the value is to someone who never read the game's code. No
// file keeps an offset of its own: if the field is here, use it; if the name here is wrong, change it here.
// Offsets are SCES-02986's. Addresses of tables (where the units are, how many) are not here: they go through ra().
#pragma once
#include "rec.h"
#include <type_traits>

// one value of a record: T is how the game keeps it (u8, s8, u16, s16, u32, s32)
template <class T> struct Field {
    static_assert(std::is_integral<T>::value && sizeof(T) <= 4, "a field is an integer of 1, 2 or 4 bytes");
    u32 offset;
    constexpr explicit Field(u32 offset_in_record) : offset(offset_in_record) {}
    constexpr u32 at(u32 record) const { return record + offset; }
    T operator()(u32 record) const {
        if (sizeof(T) == 1) return (T)mem_read8(at(record));
        if (sizeof(T) == 2) return (T)mem_read16(at(record));
        return (T)mem_read32(at(record));
    }
    void set(u32 record, T value) const {
        if (sizeof(T) == 1) mem_write8(at(record), (u8)value);
        else if (sizeof(T) == 2) mem_write16(at(record), (u16)value);
        else mem_write32(at(record), (u32)value);
    }
};

// a row of values of the same kind, one after the other in the record
template <class T> struct Fields {
    u32 offset, count;
    constexpr Fields(u32 offset_in_record, u32 how_many) : offset(offset_in_record), count(how_many) {}
    constexpr u32 at(u32 record, u32 index) const { return record + offset + index * (u32)sizeof(T); }
    T operator()(u32 record, u32 index) const { return Field<T>(offset + index * (u32)sizeof(T))(record); }
    void set(u32 record, u32 index, T value) const { Field<T>(offset + index * (u32)sizeof(T)).set(record, value); }
};

// ------------------------------------------------------------------ a unit
// Whoever walks in a battle: a Buddy, a soldier of the map, an animal. Angles are 4096 to a circle.
namespace unit {
inline constexpr u32 SIZE = 932;
inline constexpr Field<u32> routines{4};          // -> the table of the game's routines for its type
inline constexpr Field<u16> facing{18};           // the angle it faces
inline constexpr Field<u16> facing_aimed{22};     // the same angle again: the game's aiming keeps the two together
inline constexpr Field<u16> walk_style{62};       // the way it walks
inline constexpr Field<u32> body_flags{80};
inline constexpr Field<s16> life{176};            // how much it has when unhurt
inline constexpr Field<s16> hurt{178};            // how much of that it has lost
inline constexpr Field<u32> touched{180};         // -> the thing it bumps into, 0 none
inline constexpr Field<u32> in_hand{188};         // -> the object in its hands, 0 none
inline constexpr Field<u32> effect_flags{200};
inline constexpr Field<s16> facing_sine{256};     // of its facing, 4096 = 1
inline constexpr Field<s16> facing_cosine{258};
inline constexpr Field<u32> state_flags{264};     // GONE: dead or dying, the game passes over it
inline constexpr u32 GONE = 0x300;
inline constexpr Field<u32> goal_crate{492};      // -> the crate its mind (the computer's) is going for
inline constexpr Field<u32> carries{572};         // -> what it carries, 0 nothing
inline constexpr Field<u16> buttons_held{586};    // its player's buttons, in the game's own bits
inline constexpr Field<u16> buttons_pressed{588}; // those of them that were not held the step before
inline constexpr Field<s16> walk_x{590};          // the direction it is told to walk, in the world
inline constexpr Field<s16> walk_z{592};
inline constexpr Field<s16> pad_x{594};           // the same direction as the pad has it, before the camera turns it
inline constexpr Field<s16> pad_z{596};
inline constexpr Field<u16> state{608};
inline constexpr Field<u32> target{616};          // -> its target
inline constexpr Field<u16> knocked_down{668};    // knocked down
inline constexpr Field<u32> control{768};         // who steers it: BY_PLAYER or BY_COMPUTER
inline constexpr u32 BY_PLAYER = 1, BY_COMPUTER = 2;
inline constexpr Field<u32> team{792};            // -> its team
inline constexpr Field<u32> vehicle{808};         // -> the vehicle it is in, 0 on foot
inline constexpr Field<s16> powerup{820};         // the power-up it has, as its toy's number
inline constexpr Field<u16> powerup_ticks{822};   // how long that power-up still lasts, in steps of the rules
}

// ------------------------------------------------------------------ a team
namespace team {
inline constexpr u32 SIZE = 228, UNIT_PLACES = 6, ALLY_PLACES = 8;
inline constexpr Field<u32> colour{0};
inline constexpr Field<u32> build_item{4};        // the item its build boxes have picked (build_hud.cpp)
inline constexpr Field<u16> number{52};
inline constexpr Fields<u32> units{56, UNIT_PLACES};   // -> its members, 0 a free place
inline constexpr Fields<u32> allies{160, ALLY_PLACES}; // -> the teams on its side, 0 none
inline constexpr Field<u32> pad{216};             // -> its stacking pad
inline constexpr Field<u32> free_build{220};       // not 0: it builds freely, no item picked
}

// ------------------------------------------------------------------ a position
// A point in the world, wherever a record keeps one: a square of ground is 256 long, and up is negative.
namespace position {
inline constexpr u32 SIZE = 8;                    // the last two bytes are not used, but the game copies them along
inline constexpr Field<s16> x{0};
inline constexpr Field<s16> y{2};
inline constexpr Field<s16> z{4};
}

// ------------------------------------------------------------------ a crate
// Also a pile, which is one crate several squares big: the crates it was made from are gone. Where the list of crates is
// and how many it holds: crate_list.h.
namespace crate {
inline constexpr u32 SIZE = 240;
inline constexpr u32 POSITION = 8;                // where its position begins
inline constexpr Field<s16> x{8};
inline constexpr Field<s16> z{12};
inline constexpr Fields<s16> turn{24, 9};         // its rotation, a 3 x 3 matrix, 4096 = 1
inline constexpr Field<u32> state{80};
inline constexpr u32 CARRIED = 0x8;               // a unit holds it
inline constexpr u32 GONE = 0x1000;               // it is being removed
inline constexpr u32 BODY = 104;                  // where its body begins: its shape for collisions
inline constexpr Field<u32> flags{184};
inline constexpr u32 PUT_ON_PAD = 0x1, JOINED = 0x2;
inline constexpr u32 COLOURS = 0xC0, BLUE = 0x40; // of the colour bits: none set is a red crate, BLUE a mega one
inline constexpr Field<u16> sides{192};           // squares wide, high and deep, two bits each from the lowest; NO_CRATE
inline constexpr u16 NO_CRATE = 0;                // this place of the list is free
inline constexpr Field<u32> on_pad{196};          // the number of the stacking pad it stands on, NO_PAD on plain ground
inline constexpr u32 NO_PAD = 0xFACEFACEu;
inline constexpr Field<u8> pad_x{200};            // and the first square it covers there, y the layer
inline constexpr Field<u8> pad_y{201};
inline constexpr Field<u8> pad_z{202};
inline constexpr Field<u32> holder{232};          // -> what holds it
}

// ------------------------------------------------------------------ a drop zone
// Where crates fall from the sky. Its red crates (0) and its blue ones (1) each have settings of their own.
namespace zone {
inline constexpr u32 SIZE = 76, COLOURS = 2;
inline constexpr u32 POSITION = 8;                // where the position of its middle begins
inline constexpr Fields<u16> most{16, COLOURS};   // so many may lie there untouched
inline constexpr Fields<u16> waiting{20, COLOURS};   // and so many do now
inline constexpr Field<u32> closed{56};           // not 0: nothing falls there now
inline constexpr Fields<s32> from{60, COLOURS};   // the battle's steps between which they fall
inline constexpr Fields<s32> to{68, COLOURS};     // negative: to the end of the battle
}

// ------------------------------------------------------------------ a toy
// What a pile can turn into: a record of the disc's TOYS.BIN.
namespace toy {
inline constexpr u32 SIZE = 12;
inline constexpr Field<u32> kind{4};              // 1 a vehicle, 2 a weapon, 3 a Buddy ...
inline constexpr Field<u32> number{8};            // which one of that kind
}

// ------------------------------------------------------------------ a stacking pad
// The square by a team's base where its crates are stacked into things: 3 x 3 places, 3 high.
namespace pad {
inline constexpr u32 SIZE = 328;
inline constexpr u32 SIDE = 3, LAYER = SIDE * SIDE, SQUARES = LAYER * SIDE;   // the game's own pads use 2 x 2 of them
inline constexpr Field<s16> x{184};
inline constexpr Field<s16> z{186};
inline constexpr Field<s16> width{188};
inline constexpr Field<s16> depth{190};
inline constexpr Fields<u32> places{192, SQUARES};   // -> the crate in each, 0 none: x + SIDE * z + LAYER * height
inline constexpr Field<u32> off{308};             // not 0: nothing can be stacked on it now
inline constexpr Field<u32> base_thing{312};      // -> what stands at the team's base and has the base's life
}
