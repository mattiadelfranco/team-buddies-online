// ground_look.cpp - how a square of the ground looks (ground_look.h), read from the battle's tables
#include "ground_look.h"

namespace terrain {

// The console's own numbers for a page and for colours say where they are in the video memory, in steps of so many words
SquarePicture picture_in(u32 one) {
    constexpr u32 PAGE_WIDE = 64, PAGE_HIGH = 256, PALETTE_STEP = 16;
    const u32 page = ground_square::page(one), palette = ground_square::palette(one);
    SquarePicture picture = {(page & 0xF) * PAGE_WIDE, (page >> 4 & 1) * PAGE_HIGH, (palette & 0x3F) * PALETTE_STEP, palette >> 6 & 0x1FF, {}, {}};
    for (u32 i = 0; i < SQUARE_CORNERS; i++) {
        constexpr u32 ALONG_Z = 2;                     // the table has the two corners far along z first
        const u32 place = ground_square::picture_at(one, i ^ ALONG_Z);
        picture.across[i] = (u8)place;
        picture.down[i] = (u8)(place >> 8);
    }
    return picture;
}

SquarePicture picture_of(Cell of) { return picture_in(square(of)); }

SquareLight light_of(Cell of) {
    SquareLight light = {};
    for (s32 i = 0; i < (s32)SQUARE_CORNERS; i++) {
        const u32 point = corner({of.column + (i & 1), of.row + (i >> 1)});
        for (u32 colour = 0; colour < 3; colour++) light[i][colour] = ground_corner_point::colour(point, colour);
    }
    return light;
}

SquareLook look_of(Cell of) {
    const u32 one = square(of), shape = ground_square::shape(one);
    SquareLook look = {};
    look.is_folded = shape & ground_square::FOLDED;
    look.has_other_fold = shape & ground_square::OTHER_FOLD;
    look.moves = shape & ground_square::MOVES;
    look.picture = picture_of(of);
    look.light = light_of(of);
    for (s32 i = 0; i < (s32)SQUARE_CORNERS; i++) {
        const s32 far_x = i & 1, far_z = i >> 1;
        look.height[i] = ground_corner_point::height(corner({of.column + far_x, of.row + far_z}));
        const s32 middle = HALF_SQUARE / 2;            // of its quarter
        look.kinds[i] = (u8)kind_at({of.column * SQUARE - (s32)MAP_HX + far_x * HALF_SQUARE + middle, 0,
                                     of.row * SQUARE - (s32)MAP_HZ + far_z * HALF_SQUARE + middle});
    }
    return look;
}

} // namespace terrain
