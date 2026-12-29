// square_picture.h - the picture a square of the ground shows, and its light: on its own, for who draws them without the game's records
// (ground_look.h reads them from the battle's tables)
#pragma once
#include "game/console/psx.h"
#include <array>

namespace terrain {

// A square's corners, everywhere here: the first, the one far along x, far along z, far along both
constexpr u32 SQUARE_CORNERS = 4;

// The part that a square shows of the picture with all that lies on the ground (TILES; ground_pictures.h)
struct SquarePicture {
    u32 sheet;                                         // which 256 x 256 dots of it, from the left
    u32 colours;                                       // the number of the row of sixteen, 0 it shows nothing
    std::array<u8, SQUARE_CORNERS> across, down;       // where each corner is on the sheet, in dots: that is how it is turned
};
using SquareLight = std::array<std::array<u8, 3>, SQUARE_CORNERS>;   // red, green and blue at each corner; an explosion darkens it

inline bool operator==(const SquarePicture& a, const SquarePicture& b) {
    return a.sheet == b.sheet && a.colours == b.colours && a.across == b.across && a.down == b.down;
}

} // namespace terrain
