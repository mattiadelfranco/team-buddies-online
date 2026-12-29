// ground_pictures.h - the first file of a level: the pictures that the squares of its ground show, side by side. A level that somebody
// made has them as one big picture, as on the disc; a map of the game has no picture at all, but which of the known ones each is
// (shared/ground/known_tiles.h), and the ground is drawn from that.
#pragma once
#include "shared/ground/known_tiles.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ground_pictures {

using Known = std::vector<const ground::KnownTile*>;     // by their places, from the left

// A file that says so. For who asks for its size and its colours it is a picture without any dots, with a row of colours for each
std::vector<uint8_t> file_of(const Known& pictures);
Known read(const uint8_t* file, size_t bytes);           // empty: it is a picture

} // namespace ground_pictures
