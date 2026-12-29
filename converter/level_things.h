// level_things.h - what the game's data files have of a level: the pictures and the models of its things. How the map is laid out and
// how its ground looks is ours (levels/, shared/ground/), so that part of the disc's file is left where it is.
#pragma once
#include <cstdint>
#include <vector>

namespace converter {

// level: a file of BUDDIES.DAT that game_data::is_level says yes to -> the same kind of file, with the second and the third of its seven
std::vector<uint8_t> level_things(const std::vector<uint8_t>& level);

} // namespace converter
