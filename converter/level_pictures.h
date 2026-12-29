// level_pictures.h - what the game's data files have of a battle's level: its pictures and its models. How the map is laid out is ours
// (levels/), so that part of the disc's file is left where it is.
#pragma once
#include <cstdint>
#include <vector>

namespace converter {

// level: a file of BUDDIES.DAT that game_data::is_battle_level says yes to -> the same kind of file, with the first three of its seven
std::vector<uint8_t> level_pictures(const std::vector<uint8_t>& level);

} // namespace converter
