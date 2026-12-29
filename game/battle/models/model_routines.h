// model_routines.h - the models, the moves and the pictures a battle reads from the disc, and their places.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// a custom level's places for models, 290 in the game (model_places.cpp): 12 bytes each and three u16 of lists. As many
// things as a level may have (tbmap_level.cpp) and what else a battle draws. MAP_SECT_BIG, below, ends before them
const u32 MODEL_PLACES = PORT_RAM + 0x48000, MODEL_PLACE_COUNT = 2048 + 256;
REC_API void model_places();   // ENG 800ADA40: the game has just laid out its own
// and its places for what others may watch, 480 in the game: three tables of a word a place, and three u16 of lists
const u32 WATCHED_PLACES = PORT_RAM + 0x54000, WATCHED_COUNT = 2048 + 512;
REC_API void watched_places();        // ENG 80074BC4: the game has just laid out its own
REC_API u32 watched_table(u32 table);   // where one of the game's three tables is in this battle

namespace battle_files {
REC_API void read_pictures(CPU* c);          // battle_pictures.cpp
REC_API void read_models(CPU* c);            // battle_models.cpp
}

// OURS_MODELS: the models, the moves and the animations of the ground that a battle reads from the disc
// its routines (recomp/models.inc, game/battle/models/models_*.cpp, game/battle/map/ground_animations.cpp):
namespace models {
REC_API void forget_lists(CPU* c);
REC_API u32 lay_out_lists(CPU* c);
REC_API u32 make_room(CPU* c);
REC_API u32 new_clip(CPU* c);
REC_API u32 new_gait(CPU* c);
REC_API void free_gait(CPU* c);
REC_API void read_moves(CPU* c);
REC_API void finish_moves(CPU* c);
REC_API void show_order(CPU* c);
REC_API u32 read_model(CPU* c);
REC_API void set_picture_place(CPU* c);
}
