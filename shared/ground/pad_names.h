// pad_names.h - what a picture of a player's own for a crate pad is called, in the folder textures/ or in a level. The names are hashes of the
// colours that the disc's picture had there (picture_names.h). A pad that is a team's is in colours of ours now, so the names
// that the levels made so far give those pictures are in a table.
#pragma once
#include "tile_look.h"
#include <cstdint>

namespace ground {

// dots: of the pad's picture, the disc's or the drawing of ours that stands for it; colour: that of its team (shared/team_colours.h).
// 0: it is no pad that has a name here
uint64_t name_of_pad(const TileDots& dots, int colour);

} // namespace ground
