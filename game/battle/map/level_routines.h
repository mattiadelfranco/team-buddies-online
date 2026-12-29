// level_routines.h - what a level's files say: its places, ways, lands and tunnels.
#pragma once
#include "game/recompiled/rec.h"

void level_lay_out(CPU* c);          // level_layout.cpp, and the next four
void crate_zone_rows_read(CPU* c);
void level_hidden_toys_read(CPU* c);
void level_places_choose(CPU* c);
void level_backdrop_begin(CPU* c);

void level_outlines_read(CPU* c);            // level_ways.cpp, and those up to level_tunnel_nearest
void level_rounds_read(CPU* c);
void level_lands_read(CPU* c);
u32 level_round_numbered(CPU* c);
u32 level_round_nearest(CPU* c);
void level_tunnels_read(CPU* c);
u32 level_tunnel_at(CPU* c);
u32 level_tunnel_between(CPU* c);
void level_tunnel_mouth(CPU* c);
void level_tunnel_middle(CPU* c);
u32 level_tunnel_nearest(CPU* c);
void level_common_read(CPU* c);              // level_start.cpp, and the next three
void level_minds_read(CPU* c);
void level_powerups_read(CPU* c);
void level_worn_models_read(CPU* c);
