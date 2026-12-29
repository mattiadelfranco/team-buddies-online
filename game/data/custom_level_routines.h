// custom_level_routines.h - a custom level in the place of one of the disc's (custom_levels.h).
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/battle/teams/six_routines.h"
#include "game/recompiled/rec.h"

// Where a battle has the settings of the maps with a custom level's own crate zones and power-ups (level_files.h): 64 KB
const u32 LEVELS_COPY = PORT_RAM + 0x20000, LEVELS_COPY_BYTES = 0x10000;

// Where the settings are for a battle on this map: a copy with the picked level's own, or `settings`, the disc's
REC_API u32 zones_levels(u32 map, u32 settings);

REC_API bool pack_on();                                           // the battle is on a custom level
inline bool more_lists() { return pack_on() || g_battle_more; }   // this battle has the longer lists
REC_API bool pack_fixed_starts();                                 // ... on which team n starts at base n

REC_API void extra_off();                                         // the game's settings get another map: none of ours is picked
