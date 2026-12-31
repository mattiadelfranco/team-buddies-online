// level_text.h - how a map of the game is laid out, from its text (levels/map_NN.txt, which levels/README.md describes) to the five
// files that a battle reads of it. A level's other two, the pictures and the models of its things, are not ours.
#pragma once
#include "text_file.h"
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace level_text {

using text_file::Error;

using NamedFile = std::pair<std::string, std::vector<uint8_t>>;
struct Files {
    NamedFile first;                                   // which pictures the ground shows (ground_pictures.h)
    std::vector<NamedFile> last;                       // in their order: what the battle finds there, the ground, the edges of high land, the
};                                                     // kinds of ground
Files files_of(const std::string& text);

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
