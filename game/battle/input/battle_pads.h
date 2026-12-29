// battle_pads.h - the pads as a battle has them: a row for each of the console's eight, port 1's four first (game_records.h,
// controller). The port fills the rows from the players' own pads, without the console's drivers.
#pragma once
#include "game/console/psx.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"

const u32 PAD_ROWS = ra(0x8004A904u);
constexpr u32 PAD_COUNT = 8;

// As the battle has been loaded and as a pause ends: these pads it is played with, and from now on it stops when one of them goes
void begin_battle_pads();

// Once a turn, and while the battle is paused: the rows are what the players hold now, and the pads shake as the battle left
// them. -> whether a player's pad is missing, or one that was waited for has come: the battle has to stop
bool read_battle_pads();

// The same with other pads than this machine's own, those of the first `players`. The other rows stay as they are
void put_battle_pads(const AllPads& pads, int players);

bool pad_is_played(u32 number);                      // it is there, and a player's
void motors_off();                                   // of every pad
