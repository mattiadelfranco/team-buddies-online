// custom_level_routines.h - a custom level in the place of one of the disc's.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/battle/teams/six_routines.h"
#include "game/recompiled/rec.h"

// BATTLE SELECT's map table with the custom levels' own battles (cdrom.cpp maps_table): 16 KB after the units
const u32 MAPS_TABLE = PORT_RAM + 0x10000, MAPS_TABLE_BYTES = 0x4000;
// LEVELS.BIN (every map's settings, the crate zones' among them) with a custom level's own crate zone rows (cdrom.cpp
// zones_levels): 64 KB after the map table
const u32 LEVELS_COPY = PORT_RAM + 0x20000, LEVELS_COPY_BYTES = 0x10000;

REC_API void zones_levels(CPU* c);   // USA ENG 8006DDC8 (a0 the map's record, a1 LEVELS.BIN): a custom level's own crate zones

// Four Fords, a 47th map in BATTLE SELECT (cdrom.cpp: built at start from the disc); called from the recompiler's
// patches (recomp.cpp: k_patches), the ones that change something only with g_extra on. extra_on: it is the map
// picked; extra_level_hash: the built level's hash (0: none)
REC_API extern bool g_extra;
REC_API bool extra_on();
REC_API u32 extra_index();   // 0: none, 1: Four Fords, 2: the 48th map
REC_API bool pack_on();      // a custom level (maps/*.tbmap) is picked
inline bool more_lists() { return pack_on() || g_battle_more; }   // this battle has the longer lists
REC_API bool pack_two_teams();      // ... made from a map with first units for two teams (BUDDIES.DAT entry 956)
int pack_team_max();                // ... and its "buddies": the most a team can have, 0 not said
REC_API bool pack_fixed_starts();   // ... and it says "starts": "fixed": team n starts at base n (six.cpp: bases_online)
REC_API u64 extra_level_hash();

REC_API u32 extra_file(u32 file);
u32 map_toys(u32 file, u32 toys);   // the TOYS row for a battle on this map (cdrom.cpp)
REC_API u32 extra_rec(u32 file);   // the map whose battle records BATTLE SELECT reads for file (a custom level's own, in MAPS_TABLE)
REC_API void maps_table();         // MNU 800CC0E4: the map table loaded; the copy with the custom levels' battles

REC_API u32 extra_type(u32 file, u32 type);
REC_API u32 extra_last(u32 type);
REC_API u32 extra_last_menu();
REC_API void extra_pick(CPU* c);
REC_API void extra_off();
REC_API void extra_label(CPU* c);
