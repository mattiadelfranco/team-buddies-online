// tile_drawing.h - a small drawing of ours in the place of each of the game's pictures of the ground (known_tiles.h), for who needs dots:
// a level that somebody makes has all that its ground shows in one big picture, its author's own pictures among them. The HD ground is
// not drawn from these dots: they say which picture they stand for. The game has most of its pictures in more than one row of colours, and
// a level needs the dots of such a one only once: the row says which of them it is, and in a row of something else it is the one it was
// drawn for.
#pragma once
#include "tile_look.h"

namespace ground {

struct KnownTile;

Tile drawing_of(const KnownTile& tile);
const KnownTile* drawn_tile(const Tile& tile);         // which one it stands for. null: it is no drawing of ours

} // namespace ground
