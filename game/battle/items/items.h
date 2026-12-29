// items.h - the items, what lies on the ground to be taken: weapons and power-ups (battle_items.cpp), and what becomes of a toy that
// comes out of a crate (battle_toy_out.cpp). The fields of the records are in game_records.h: item, toy.
//
// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/things.h"
#include "item_routines.h"

namespace items {

extern const Thing& ITEM;                               // the type of all of them (things.h)

// ---- all of them (prepare, lay_down_the_levels and step_all are in item_routines.h: they take nothing)
void begin_battle();                                    // as a battle is made ready: none lies there

// ---- one of them
// The toy comes out at that place, for that unit or 0. -> the item; 0: there was no room, or it became something else
u32 put(CPU* c, u32 a_toy, u32 who, u32 place);
void end(CPU* c, u32 one, bool place_too);              // place_too: its place in the list is free again
void hit(CPU* c, u32 one);

// ---- the nearest to a place, and never a bell
// One further away than least and nearer than most, 0 for no limit, is written at answer_at. -> how far it is, the greatest number
// when there is none, and then nothing is written. Distances are squares
u32 nearest_between(u32 answer_at, u32 place, u32 least, u32 most);
// The sorts of items a mind looks for, a bit each. Among the power-ups a heart is number 0; the game compares that number with
// the heart's row among all toys, so that a heart and ammunition always count as other power-ups.
enum Sort : u32 { SORT_AMMUNITION = 1, SORT_HEART = 2, SORT_WEAPON = 4, SORT_OTHER_POWERUP = 8 };
u32 nearest_of_sorts(u32 place, u32 sorts);             // 0 none

// ---- a toy comes out (battle_toy_out.cpp)
// -> whether it stays on the ground, in the item's record made ready for it; if not, who called gives the record back
bool toy_becomes_item(CPU* c, u32 one, u32 a_toy, u32 who, u32 place);
void hidden_toys_out(CPU* c, u32 who, u32 middle, u32 count);   // the small power-ups that a loose crate hides, for who opened it or 0

} // namespace items
