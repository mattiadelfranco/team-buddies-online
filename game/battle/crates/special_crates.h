// special_crates.h - the crates that are out of the ordinary: the ball of a Bomb Ball battle, and those a mission's script brings
// (special_crates.cpp). Each is a crate with a fuse. The fields of the records are in game_records.h: special_crate, crate.
//
// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.
#pragma once
#include "game/battle/memory/game_records.h"

namespace special_crates {

// ---- the list of them
void begin_battle(CPU* c);                              // as a battle begins: how many it may have, and none is there
void wait_for_next();                                   // five seconds
u32 first();                                            // of those in the battle, 0 none
u32 steps_left();                                       // of the first's fuse, 0 when there is none
u32 take_place(CPU* c);                                 // -> the one that will be there; nothing looks whether there is a free place
void give_back_place(CPU* c, u32 ball);

// ---- one of them
void record_begin(CPU* c, u32 ball);                    // before any battle
void begin(CPU* c, u32 ball, bool in_list);             // high up, and it comes down. in_list: its place was just taken
void end(CPU* c, u32 ball, bool place_too);             // place_too: its place in the list is free again
void put(CPU* c, u32 at, u32 burns_for);                // a level's script puts one at that place, with a fuse of so many steps
void set_holder(CPU* c, u32 ball, u32 holder);          // who carries it, 0 no one
bool step(CPU* c, u32 ball);                            // false: it has burst
void tell_minds(CPU* c, u32 ball);                      // the mind of every unit takes notice of it

} // namespace special_crates
