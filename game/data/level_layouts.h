// level_layouts.h - how the maps of the battles are laid out: our texts (levels/), a file a map, beside the program. What the converter makes of
// the player's disc has only a map's pictures and models; with its text it is the whole level, as the disc had it.
#pragma once
#include "game/recompiled/rec.h"
#include <vector>

namespace level_layouts {

void open();                                          // reads all of the texts; a missing one ends the program
u64 hash();                                           // of all of them: online, every player has to have the same
std::vector<u8> whole_level(u32 map, const std::vector<u8>& pictures_and_models);

} // namespace level_layouts
