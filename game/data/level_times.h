// level_times.h - LEVELS.BIN, the disc's settings of all the maps in one file: when crates and power-ups fall comes from our texts
// (level_text.h), a map each, and the rest from the disc.
#pragma once
#include "level_text.h"
#include <cstdint>
#include <map>
#include <vector>

namespace level_times {

// The file with the times of `texts`, by the maps' numbers. A map that is not among them keeps its own. Empty when `settings` is not
// such a file
std::vector<uint8_t> with_times(const std::vector<uint8_t>& settings, const std::map<uint32_t, level_text::Times>& texts);

} // namespace level_times
