// made_maps.h - the port's own two maps, Four Fords and The Great Flood, for Death Match alone: made at the start from the
// ground and the models of the disc's Quarrelsome Quarry, to the designs of fourfords.inc and map48.inc (level_gen.h).
// The game is told that such a battle is on the Quarry, and gets the made level in the place of the Quarry's.
#pragma once
#include "game/recompiled/rec.h"
#include <string>
#include <vector>

namespace made_maps {

constexpr u32 MADE_FROM = 6;                         // Quarrelsome Quarry's number
enum Map : u32 { NONE, FOUR_FORDS, GREAT_FLOOD };

// Makes them. The second only after the first; a disc that is damaged leaves fewer, with a line in the log
void make();
u32 count();
const std::vector<u8>& level(u32 which);             // which: from 0
std::string name(u32 which);
u64 hash();                                          // of the made levels, 0: there is none. Online every player has to have the same

void pick(Map map);                                  // the next battle is on it; NONE: on another map
Map picked();

}  // namespace made_maps
