// square_picture.h - the picture a square of the ground shows, and its light: on its own, for who draws them without the game's records
// (ground_look.h reads them from the battle's tables)
#pragma once
#include "game/console/psx.h"
#include <array>

namespace terrain {

// A square's corners, everywhere here: the first, the one far along x, far along z, far along both
constexpr u32 SQUARE_CORNERS = 4;

// The part of the console's video memory that a square shows, whose places are 1024 by 512 words of 16 bits
struct SquarePicture {
    u32 page_x, page_y;                                // where its page begins, whose pixels are 4 to a word,
    u32 palette_x, palette_y;                          // and its 16 colours
    std::array<u8, SQUARE_CORNERS> across, down;       // where each corner is in the page, in pixels: that is how it is turned
};
using SquareLight = std::array<std::array<u8, 3>, SQUARE_CORNERS>;   // red, green and blue at each corner; an explosion darkens it

inline bool operator==(const SquarePicture& a, const SquarePicture& b) {
    return a.page_x == b.page_x && a.page_y == b.page_y && a.palette_x == b.palette_x && a.palette_y == b.palette_y && a.across == b.across &&
           a.down == b.down;
}

} // namespace terrain
