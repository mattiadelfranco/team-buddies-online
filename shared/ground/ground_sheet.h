// ground_sheet.h - the one big picture with all that the ground of a level shows, as a level that somebody made has it (a .TIM of 16
// colours), and the places in the level's ground (its .PND) that say which part of it a square shows, in which row of colours. The level
// editor's docs/FORMATS.md describes both files.
#pragma once
#include "tile_look.h"
#include <cstdint>
#include <functional>
#include <vector>

namespace ground {

using Bytes = std::vector<uint8_t>;
using RowOfColours = std::array<uint16_t, 16>;

struct PictureSheet {
    uint32_t columns = 0, lines = 0;
    std::vector<TileDots> pictures;                    // line by line
    std::vector<RowOfColours> colours;
};

bool read_sheet(const Bytes& file, PictureSheet& sheet);       // false: it is another kind of picture, or damaged
Bytes file_of(const PictureSheet& sheet);

struct ShownPicture { uint32_t column, line, colours; };       // of a sheet
constexpr uint32_t MOST_ROWS_OF_COLOURS = 256;                 // a square can say

// Tells `see` what each square of the ground shows, and each picture of the squares that move, and puts there what it makes of it.
// Only for a level that passed tbmap::check_level
void change_shown_pictures(Bytes& terrain, const std::function<void(ShownPicture&)>& see);

} // namespace ground
