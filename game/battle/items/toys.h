// toys.h - the table of toys, all that a crate can hold: power-ups, vehicles, weapons and Buddies (lists_toys.cpp). The fields of a
// toy are in game_records.h. Which of them a battle's crates give: crates.h, toy_of_pile.
//
// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.
#pragma once
#include "game/battle/memory/game_records.h"

namespace toys {

// ---- as a battle is loaded
void read(CPU* c, u32 file);                   // the table is made from the file of toys, a weapon set's among them
void choose_icons();                           // of the power-ups
void share_icons();                            // a unit that a crate can give has another toy look like its own
void read_names(CPU* c);                       // of each toy that can come in a mission, in the player's language; and those of a weapon set

// ---- one of them
u32 numbered(u32 row);                         // toy::row
u32 find(u32 kind, u32 number);                // toy::kind, toy::number -> the last such toy, 0 none
void tell_name(u32 the_toy, bool as_hint);     // a mission tells its player what it is, the first time. Not as_hint: it was picked up

} // namespace toys
