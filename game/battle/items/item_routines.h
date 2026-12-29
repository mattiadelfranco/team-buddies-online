// item_routines.h - what lies on the ground, the toys of a battle and what a hidden crate gives.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

REC_API u32 battle_toy_out(CPU* c);         // battle_toy_out.cpp, and the next
REC_API void battle_hidden_toys_out(CPU* c);

namespace items {                            // battle_items.cpp
REC_API void prepare(CPU* c);
REC_API u32 lay_out_list(CPU* c);
REC_API void lay_down_the_levels(CPU* c);
REC_API u32 put(CPU* c);
REC_API void end(CPU* c);
REC_API void hit(CPU* c);
REC_API u32 tell_kind(CPU* c);
REC_API u32 tell_sort(CPU* c);
REC_API u32 tell_warmth_kept(CPU* c);
REC_API void step_all(CPU* c);
REC_API u32 nearest_between(CPU* c);
REC_API u32 nearest_of_sorts(CPU* c);
}

// a custom level's own toys in its hidden crates (hidden_toys.cpp): the battle's list of toys gets them; the place in
// that list of the crate whose record is at rec (place: the one the game took)
REC_API void hidden_toys();
REC_API u32 hidden_toy_place(u32 rec, u32 place);

// a battle with more toys and vehicles than the game's lists hold (battle_toys.cpp): the places the list of toys can have,
// 13 of them the pads' (BIG_PAD_TOYS); the count and the toys after those; and where the lists made from them are then
const u32 BATTLE_TOYS = 64, BATTLE_VEHICLES = 32, BATTLE_WEAPONS = 32;
const u32 MORE_TOYS = PORT_RAM + 0x75000, BATTLE_LIST = PORT_RAM + 0x75200;   // 47 words; 256 numbers of 16 bits
REC_API u32 battle_toys_more();        // how many places the list has after the game's 18
REC_API u32 battle_toy(u32 address);        // where a place of the list is, from its address after the game's own ones
u32 toy_built_by(u32 item);            // the record of the toy that a pile of the kind `item` (from 1) builds in this battle, 0 none

REC_API void battle_toys_clear();      // the battle's toys were read: none of these yet
bool battle_toys_add(u32 toy);         // one more place; false: there are 64
void battle_toys_drop();               // ... and the last one added goes
u32 battle_toys_of(u32 toy_class);          // how many toys of a class the game's loaders count, for vehicles the placed ones too
REC_API u32 battle_picture(u32 found, u32 tim, u32 flags);   // SYS 80040BE4, a model's picture (tim), 0 not found loaded: another's record when there is no room
REC_API u32 battle_list(u32 frame);       // the frame a routine's list of kinds is in: its own, or for a long one the port's RAM
