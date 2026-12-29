// own_routines.h - what a thing (a unit, a crate, a vehicle, a shot...) does in the way of its kind: the routines of the game in
// the table of its record (thing::routines).
#pragma once
#include "game_records.h"
#include "game/recompiled/game_call.h"

// Calls the one with that number in the table of the thing, for the thing itself
inline u32 call_own(CPU* c, u32 one, u32 number, u32 first = 0, u32 second = 0, u32 third = 0) {
    return call_method(c, thing::routines(one), number, one, first, second, third);
}
