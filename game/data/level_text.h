// level_text.h - how a map of the game is laid out, from its text (levels/map_NN.txt, which levels/README.md describes) to the four
// files that a battle reads of it, as the disc had them. A level's other three, its pictures and models, are not ours.
#pragma once
#include "text_file.h"
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace level_text {

using text_file::Error;

// The level's last four files, by name and in their order: what the battle finds there, the ground, the edges of high land,
// the kinds of ground
std::vector<std::pair<std::string, std::vector<uint8_t>>> files_of(const std::string& text);

// When crates and power-ups fall on it, which the disc has in a file of all the maps (level_times.h)
struct PowerupTimes {
    bool once;                                         // one alone, or again and again
    int every, from, to;                               // seconds; `to` 0: without an end
    std::vector<int> toys;                             // one of them by chance each time
};
struct Times {
    std::vector<std::array<int, 10>> crates;           // a zone each, in the order of the disc's rows (zone_row, game_records.h)
    std::vector<PowerupTimes> powerups;                // a place each
};
Times times_of(const std::string& text);

} // namespace level_text
