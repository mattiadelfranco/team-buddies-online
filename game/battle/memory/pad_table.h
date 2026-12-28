// pad_table.h - where the battle keeps the teams' stacking pads (namespace pad, game_records.h), which are the teams'
// bases. The one place that knows: every other file asks pad_at for a pad by its number, in the level's order. The game
// had eight records at 801166A0, behind their count; no routine a battle runs reads those any more.
#pragma once
#include "game_records.h"
#include "game/recompiled/region.h"
#include "team_table.h"

inline constexpr u32 PAD_PLACES = MOST_TEAMS;      // a pad for each team
inline constexpr u32 PAD_TABLE = PORT_RAM + 0xFA000;      // in memory of the port's own: up to 4 KB

inline constexpr u32 pad_at(u32 number) { return PAD_TABLE + number * pad::SIZE; }

static_assert(pad_at(PAD_PLACES) <= TEAM_COUNTS);

// How many the level has
const u32 LEVEL_PAD_COUNT = ra(0x8011669Cu);
inline u32 pads_in_battle() { return mem_read32(LEVEL_PAD_COUNT); }
