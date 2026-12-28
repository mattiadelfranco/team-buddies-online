// models.h - shared by the files of the models family (models_*.cpp, recomp/models.inc): what a battle reads from the disc of
// how its things look and move. A model is a mesh of parts, one for each bone (model, mesh and mesh_part in game_records.h);
// the moves of a kind of unit are a moveset, which has chains of clips and of gaits. The rules need both: the box round a
// model is what others bump into, and a blow lands at a frame of a move.
#pragma once
#include "game_records.h"
#include "region.h"
#include "shots.h"

namespace models {

using shots::random_number, shots::Vector;

const u32 UNIT_TYPE_COUNT = ra(0x80119AF4u), UNIT_TYPES = ra(0x80119B00u);   // u32; -> each kind of unit (unit_type), 0 none
inline u32 unit_type_of(u32 number) { return mem_read32(UNIT_TYPES + number * 4); }

// The numbers of the pose files in memory at which these begin
const u32 FIRST_UNIT_POSES = ra(0x800BCB1Cu);      // those of the moves file
const u32 FIRST_WEAPON_POSES = ra(0x800BCB24u);

// ---- the lists of all clips and gaits (models_clips.cpp)
u32 take_clip();                                   // -> one that was free, with nothing after it
u32 take_gait();

} // namespace models
