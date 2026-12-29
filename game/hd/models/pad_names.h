// pad_names.h - what a picture of a player's own for a crate pad is called, in the folder textures/ or in a level. The names are hashes of the
// colours that the disc's picture had there (game/renderer/texpack.h). A pad that is a team's is in colours of ours now, so the names
// that the levels made so far give those pictures are in a table.
#pragma once
#include <cstdint>

// dots: the hash of the pad's picture without its colours (shared/ground/tile_look.h); colour: that of its team (shared/team_colours.h).
// 0: it is no pad that has a name here
uint64_t name_of_pad(uint64_t dots, int colour);
