// ground_look.h - how the ground looks, for who draws it from the battle's memory (ground.h; its numbers are square by square).
// It is all read from the battle's tables: craters, moving squares and pads change those, so a look that is not equal to
// the one before is what tells that a square is to be drawn again.
#pragma once
#include "ground.h"
#include <array>

namespace terrain {

// A square's corners, everywhere here: the first, the one far along x, far along z, far along both
constexpr u32 SQUARE_CORNERS = ground_square::CORNERS;

// The part of the console's video memory that a square shows, whose places are 1024 by 512 words of 16 bits
struct SquarePicture {
    u32 page_x, page_y;                                // where its page begins, whose pixels are 4 to a word,
    u32 palette_x, palette_y;                          // and its 16 colours
    std::array<u8, SQUARE_CORNERS> across, down;       // where each corner is in the page, in pixels: that is how it is turned
};
struct SquareLook {
    std::array<s32, SQUARE_CORNERS> height;            // up is negative
    bool is_folded, has_other_fold;                    // ground_square::FOLDED, OTHER_FOLD
    bool moves;                                        // its picture changes by itself: water, lava, a pad
    SquarePicture picture;
    std::array<std::array<u8, 3>, SQUARE_CORNERS> light;    // red, green and blue; an explosion darkens it
    std::array<u8, 4> kinds;                           // of its quarters: the kinds of ground (kind_at), LAVA is one
};

inline bool operator==(const SquarePicture& a, const SquarePicture& b) {
    return a.page_x == b.page_x && a.page_y == b.page_y && a.palette_x == b.palette_x && a.palette_y == b.palette_y && a.across == b.across &&
           a.down == b.down;
}
inline bool operator==(const SquareLook& a, const SquareLook& b) {
    return a.height == b.height && a.is_folded == b.is_folded && a.has_other_fold == b.has_other_fold && a.moves == b.moves &&
           a.picture == b.picture && a.light == b.light && a.kinds == b.kinds;
}

SquareLook look_of(Cell of);

} // namespace terrain
