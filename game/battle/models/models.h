// models.h - shared by the files of the models family (models_*.cpp, recomp/models.inc): what a battle reads from the disc of
// how its things look and move. A model is a mesh of parts, one for each bone (model, mesh and mesh_part in game_records.h);
// the moves of a kind of unit are a moveset, which has chains of clips and of gaits. The rules need both: the box round a
// model is what others bump into, and a blow lands at a frame of a move.
#pragma once
#include "game/battle/maths/calculations.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "model_routines.h"

namespace models {

using maths::random_number, maths::Vector;

const u32 UNIT_TYPE_COUNT = ra(0x80119AF4u), UNIT_TYPES = ra(0x80119B00u);   // u32; -> each kind of unit (unit_type), 0 none
inline u32 unit_type_of(u32 number) { return mem_read32(UNIT_TYPES + number * 4); }

// The numbers of the pose files in memory at which these begin
const u32 FIRST_UNIT_POSES = ra(0x800BCB1Cu);      // those of the moves file
const u32 FIRST_WEAPON_POSES = ra(0x800BCB24u);

inline void copy_words(u32 to, u32 from, u32 bytes) {
    for (u32 i = 0; i < bytes; i += 4) mem_write32(to + i, mem_read32(from + i));
}

// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.

// ---- a model from its file (models_meshes.cpp)
u32 read_model(CPU* c, u32 file);                  // -> the model in the battle's memory, 0: the file has no mesh
void put_picture(u32 part, u32 picture, u32 palette);         // on a part of a model: 0 none; and its colours, 0 without
void set_picture_place(u32 at, u32 picture, u32 palette);     // the same for a drawing command (picture_place)

// ---- the lists of all clips and gaits (models_clips.cpp)
void forget_lists();                               // the game's code comes into memory: they have no rows yet
void lay_out_lists();                              // a battle begins: all are free,
void make_room();                                  // and there is memory for them. No pose file is there yet
u32 take_clip();                                   // -> one that was free, with nothing after it
u32 take_gait();
void free_gait(u32 one);

// ---- the moves of the kinds of unit (models_moves.cpp)
void read_moves(u32 file);                         // moves_file
void finish_moves();                               // once the pose files and the types of weapons are there
void show_order(u32 order, u32 one);               // the unit shows that it takes the order with that number

} // namespace models
