// level_settings.h - what the game's data files have of the settings of the maps: when crates and power-ups fall is ours (levels/), so
// that part is not written.
#pragma once
#include <cstdint>
#include <vector>

namespace converter {

// entry: a file of BUDDIES.DAT that game_data::has_settings_of_maps says yes to -> the same, with zeros for those times
std::vector<uint8_t> settings_without_times(std::vector<uint8_t> entry);

} // namespace converter
