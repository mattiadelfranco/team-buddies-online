// game_call.h - the one way our code calls a routine of the game that is not written again yet: by its address. It goes away
// with the last of those.
#pragma once
#include "rec.h"
#include <initializer_list>

// Calls the routine at that address and gives back what it answers. The registers and the stack stay as they were.
u32 call_game(CPU* c, u32 routine, u32 first = 0, u32 second = 0, u32 third = 0, u32 fourth = 0);
// the same for one that takes more than four numbers, twelve at most
u32 call_game(CPU* c, u32 routine, std::initializer_list<u32> arguments);

// Each kind of record that acts in its own way has a table of the game's routines, 8 bytes each: how far into the record the
// part begins that the routine works on, then the routine.
inline u32 routine_in(u32 routines, u32 number) { return mem_read32(routines + number * 8 + 4); }
// Calls the one with that number for a record. A record that has gone has an empty table: nothing is called, and it answers 0.
u32 call_method(CPU* c, u32 routines, u32 number, u32 record, u32 first = 0, u32 second = 0, u32 third = 0);
