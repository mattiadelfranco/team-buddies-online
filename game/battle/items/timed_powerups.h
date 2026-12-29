// timed_powerups.h - the power-ups that come by themselves (timed_powerups.cpp). The fields of the records are in game_records.h:
// powerup_timer, powerup_place, timer_row.
//
// The CPU* that some functions still take goes with the console's libraries.
#pragma once
#include "game/battle/memory/game_records.h"

namespace timed_powerups {

void begin(CPU* c);                                         // as the level is read: the places it has for them
// How many, -> timer_row for each, -> the numbers of all their toys, one after the other
void read_timers(u32 asked, u32 rows, u32 toys_of_all);
void step(CPU* c);                                          // of the battle

} // namespace timed_powerups
