// crates.h - the rewrite of the crates: the port's own versions of the game's crate routines, for each other's use. What the
// game keeps of a crate, a pad and a drop zone is in game_records.h.
//
// How crates work in the game. Crates fall from the sky inside drop zones, red ones and blue ones ("mega"). Buddies carry
// them to their base's pad, a square of ground where crates stand side by side and on top of each other. Crates that
// touch there and form a box are joined into one bigger crate, a pile. A pile kicked open gives a toy: a weapon, a buddy
// or a vehicle, by the box's sides and by whether there was a blue crate in it.
//
// The hooks that put these routines in the game's place are in recomp/crates.inc.
#pragma once
#include "crate_list.h"
#include "game_records.h"

namespace crates {
constexpr int SQUARE = 256;        // a crate's side, and a pad's square, in the world's units

struct Box {
    u32 wide, high, deep;          // in squares
};
Box box_of(u32 sides);             // from crate::sides, or from an order for a pile

u32 pad_record(u32 number);                        // 0 for NO_PAD
void pad_fill(u32 pad, u32 crate, u32 content);    // every square of the pad that the crate covers gets this
void pad_leave(u32 crate);
bool zone_open(u32 zone);                          // may crates still fall there?
u32 toy_of_pile(u32 pile_kind, bool blue);         // the record of the toy it gives
} // namespace crates
