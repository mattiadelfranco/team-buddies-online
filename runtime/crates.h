// crates.h - the rewrite of the crates: what the game's memory holds of a crate, of a pad and of a drop zone, and the
// port's own versions of the game's crate routines, for each other's use.
//
// How crates work in the game. Crates fall from the sky inside drop zones, red ones and blue ones ("mega"). Buddies carry
// them to their base's pad, a square of ground where crates stand side by side and on top of each other. Crates that
// touch there and form a box are joined into one bigger crate, a pile. A pile kicked open gives a toy: a weapon, a buddy
// or a vehicle, by the box's sides and by whether there was a blue crate in it.
//
// The hooks that put these routines in the game's place are in recomp/crates.inc.
#pragma once
#include "crate_list.h"

namespace crates {
// One value of a record in the game's memory: where it is from the record's start, and its type.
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
    constexpr Field at(u32 index) const { return {offset + index * (u32)sizeof(T)}; }   // of several in a row
};

// A place in the world, as every record keeps it. Up is negative.
namespace place {
constexpr Field<s16> x{0};
constexpr Field<s16> y{2};
constexpr Field<s16> z{4};
constexpr u32 BYTES = 8;   // the last two are not used, but the game copies them along
}

// A crate. A pile is one too, several squares big; the crates it was made from are gone.
namespace crate {
constexpr u32 PLACE = 8;           // its place (above)
constexpr u32 BODY = 104;          // what it is for collisions
constexpr Field<u32> state{80};    // STATE_ bits
constexpr Field<u32> look{184};    // LOOK_ bits
constexpr Field<u16> sides{192};   // how many squares wide, high and deep: Box
constexpr Field<u32> pad{196};     // the number of the pad it stands on, NO_PAD none
constexpr Field<u8> pad_x{200};    // and its first square there
constexpr Field<u8> pad_y{201};
constexpr Field<u8> pad_z{202};
constexpr u32 STATE_HELD = 0x8;    // a buddy carries it
constexpr u32 STATE_GONE = 0x1000; // it is being removed
constexpr u32 LOOK_ON_PAD = 0x1;
constexpr u32 LOOK_JOINED = 0x2;   // it has become part of a pile
constexpr u32 LOOK_COLOURS = 0xC0; // red (0), blue, or the black one that only a mission drops
constexpr u32 LOOK_BLUE = 0x40;
constexpr u32 NO_PAD = 0xFACEFACE;
}

// A pad. Its record has room for 3 x 3 squares, 3 layers high; the game's own pads use 2 x 2, a custom level may use all.
namespace pad {
constexpr u32 BYTES = 328;
constexpr Field<s16> x{184};       // its corner in the world
constexpr Field<s16> z{186};
constexpr Field<u32> squares{192}; // for each square the crate there, 0 none: along x, then z, then up
constexpr u32 SIDE = 3;
constexpr u32 LAYER = SIDE * SIDE;
constexpr u32 SQUARES = LAYER * SIDE;
}

// A drop zone. Its red crates (0) and its blue ones (1) fall each by settings of their own: the fields in pairs.
namespace zone {
constexpr u32 BYTES = 76;
constexpr u32 PLACE = 8;           // its middle
constexpr Field<u16> most{16};     // so many of its crates may lie there untouched
constexpr Field<u16> waiting{20};  // and so many do now
constexpr Field<u32> off{56};      // not 0: a mission has closed it
constexpr Field<s32> from{60};     // the steps of the battle between which it drops
constexpr Field<s32> to{68};       // negative: no end
constexpr u32 COLOURS = 2;
}

// What a pile can turn into, a record of the disc's TOYS.BIN.
namespace toy {
constexpr Field<u32> kind{4};      // a vehicle, a weapon, a buddy ...
constexpr Field<u32> number{8};    // which one of its kind
}

constexpr int SQUARE = 256;        // a crate's side, and a pad's square, in the world's units

struct Box {
    u32 wide, high, deep;          // in squares
};
Box box_of(u32 sides);             // from the two bits each that a crate and an order for a pile keep

u32 pad_record(u32 number);                        // 0 for NO_PAD
void pad_fill(u32 pad, u32 crate, u32 content);    // every square of the pad that the crate covers gets this
void pad_leave(u32 crate);
bool zone_open(u32 zone);                          // may crates still fall there?
u32 toy_of_pile(u32 pile_kind, bool blue);         // the record of the toy it gives
} // namespace crates
