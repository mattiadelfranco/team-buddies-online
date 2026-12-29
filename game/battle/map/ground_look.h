// ground_look.h - how the ground looks, for who draws it from the battle's memory (ground.h; its numbers are square by square).
// It is all read from the battle's tables: craters, moving squares and pads change those, so a look that is not equal to
// the one before is what tells that a square is to be drawn again.
#pragma once
#include "ground.h"
#include "square_picture.h"
#include "shared/ground/known_tiles.h"
#include <array>
#include <optional>

namespace terrain {

static_assert(SQUARE_CORNERS == ground_square::CORNERS, "a square's corners");

struct SquareLook {
    std::array<s32, SQUARE_CORNERS> height;            // up is negative
    bool is_folded, has_other_fold;                    // ground_square::FOLDED, OTHER_FOLD
    bool moves;                                        // its picture changes by itself: water, lava, a pad
    SquarePicture picture;
    SquareLight light;
    std::array<u8, 4> kinds;                           // of its quarters: the kinds of ground (kind_at), LAVA is one
};

inline bool operator==(const SquareLook& a, const SquareLook& b) {
    return a.height == b.height && a.is_folded == b.is_folded && a.has_other_fold == b.has_other_fold && a.moves == b.moves &&
           a.picture == b.picture && a.light == b.light && a.kinds == b.kinds;
}

SquareLook look_of(Cell of);
SquarePicture picture_of(Cell of);                     // these two alone
SquareLight light_of(Cell of);
SquarePicture picture_in(u32 square);                  // of a ground_square

// The game's picture that has this place among those of the ground, from the left. null: the level has pictures of its own
const ground::KnownTile* known_picture(u32 place);
std::optional<int> colour_of_pad(u32 colours);         // of the team that a pad's squares have this row of colours for (colour_pad)

} // namespace terrain
