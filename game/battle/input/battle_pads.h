// battle_pads.h - the pads as a battle has them: a row for each of the console's eight, port 1's four first (game_records.h,
// controller). The port fills the rows from the players' own pads, without the console's drivers.
#pragma once
#include "game/console/psx.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"

const u32 PAD_ROWS = ra(0x8004A904u);
constexpr u32 PAD_COUNT = 8;

// Once a turn: the rows are what the players hold now, and the pads shake as the battle left them
void read_battle_pads();

// The same with other pads than this machine's own, those of the first `players`. The other rows stay as they are
void put_battle_pads(const AllPads& pads, int players);

// What the battle read last of a player's pad: the buttons held and the left stick. The rest is at rest
PadState pad_as_last_read(u32 player);

u32 pad_of_player(u32 player);                       // the number of its row, once the battle is loaded

// The first of the battle's players whose pad is not connected at this moment, or NO_PLAYER. The battle must not go on without it
// (game/online/online_pause.cpp)
constexpr int NO_PLAYER = -1;
int player_without_pad();

void motors_off();                                   // of every pad
