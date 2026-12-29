// game_call.h - the one way our code calls the console's libraries, which are still the disc's: by a routine's address. The
// battle's own routines are functions of ours, called by their names (tools/arch_policy.json, gone-routines).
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
