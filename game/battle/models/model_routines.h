// model_routines.h - the models, the moves and the pictures a battle reads from the disc, and their places.
#pragma once
#include "game/recompiled/rec.h"

// The places of the models (lists_figures.cpp): 12 bytes each and three u16 of lists. As many as a level may have things
// (tbmap_level.cpp) and what else a battle draws: the game had 290, and gave out places that are not there when a level had
// more. MAP_SECT_BIG, below, ends before them
const u32 MODEL_PLACES = PORT_RAM + 0x48000, MODEL_PLACE_COUNT = 2048 + 256;
// and those of what others may watch (lists_watch.cpp), 480 in the game: three tables of a word a place, and three u16 of lists
const u32 WATCHED_PLACES = PORT_RAM + 0x54000, WATCHED_COUNT = 2048 + 512;

namespace battle_files {
void read_pictures(CPU* c);          // battle_pictures.cpp
void read_models(CPU* c);            // battle_models.cpp
}

// The models, the moves and the animations of the ground that a battle reads from the disc
// its routines (game/battle/models/models_*.cpp, game/battle/map/ground_animations.cpp):
namespace models {
void forget_lists(CPU* c);
u32 lay_out_lists(CPU* c);
u32 make_room(CPU* c);
u32 new_clip(CPU* c);
u32 new_gait(CPU* c);
void free_gait(CPU* c);
void finish_moves(CPU* c);
void show_order(CPU* c);
u32 read_model(CPU* c);
}
