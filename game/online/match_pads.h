// match_pads.h - the pads as the game has them once it has read them: a row for each of the console's eight, port 1's four
// first (game_records.h, controller). And the pads of an online battle's turn, which the port gives the game in the place
// of the console's (online_battle.h).
#pragma once
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "rollback.h"

const u32 PAD_ROWS = ra(0x8004A904u);
constexpr u32 PAD_COUNT = 8;

// At the fixed point (snapshot.h): the match's next turn is played with these. What they carry for the port is done first
// (player_commands_apply).
void put_match_pads(const StepPads& pads);
