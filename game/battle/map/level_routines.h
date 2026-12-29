// level_routines.h - what a level's files say: its places, ways, lands and tunnels.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

REC_API void level_lay_out(CPU* c);          // level_layout.cpp, and the next four
REC_API void crate_zone_rows_read(CPU* c);
REC_API void level_hidden_toys_read(CPU* c);
REC_API void level_places_choose(CPU* c);
REC_API void level_backdrop_begin(CPU* c);

REC_API void level_outlines_read(CPU* c);            // level_ways.cpp, and those up to level_tunnel_nearest
REC_API void level_rounds_read(CPU* c);
REC_API void level_lands_read(CPU* c);
REC_API u32 level_round_numbered(CPU* c);
REC_API u32 level_round_nearest(CPU* c);
REC_API u32 level_land_crossed(CPU* c);
REC_API void level_tunnels_read(CPU* c);
REC_API u32 level_tunnel_at(CPU* c);
REC_API u32 level_tunnel_between(CPU* c);
REC_API void level_tunnel_mouth(CPU* c);
REC_API void level_tunnel_middle(CPU* c);
REC_API u32 level_tunnel_nearest(CPU* c);
REC_API void level_common_read(CPU* c);              // level_start.cpp, and the next three
REC_API void level_minds_read(CPU* c);
REC_API void level_powerups_read(CPU* c);
REC_API void level_worn_models_read(CPU* c);
