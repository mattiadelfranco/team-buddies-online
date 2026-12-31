// hd_tiles.h - what the squares of the ground show: each has one of the pictures that lie side by side in a big one (TILES), turned one
// way or another, in a row of sixteen colours. The HD ground knows by it what lies there: a picture of the game's by its name alone, one
// that a level brings by its dots. The level editor, which has these files without the battle's, brings a hd_tiles.cpp of its own.
#pragma once
#include "game/battle/map/square_picture.h"
#include "game/recompiled/rec.h"
#include "shared/ground/neon_look.h"
#include "shared/ground/pad_look.h"
#include "shared/ground/tile_look.h"
#include <array>
#include <tuple>

constexpr int HD_TILE = ground::TILE;           // dots along each side

// Which one: how many pieces from the left and from the top of the picture, and the number of the row of colours
struct HdTileNumber {
    u32 across = 0, down = 0, colours = 0;     // 0: a square that shows nothing
};
inline bool operator<(const HdTileNumber& a, const HdTileNumber& b) {
    return std::tie(a.across, a.down, a.colours) < std::tie(b.across, b.down, b.colours);
}

HdTileNumber hd_tile_of(const terrain::SquarePicture& shown);
ground::TileLook hd_tile_look(const HdTileNumber& number);
ground::NeonLook hd_neon_look(const HdTileNumber& number);
ground::PadLook hd_pad_look(const HdTileNumber& number);
u32 hd_tiles_battle();                         // changes when the numbers begin to stand for another battle's

// The same for one of the squares in the battle's memory (ground_square, the first at `squares`), and which corner of the piece
// each of its corners has: bit 0 the right one, bit 1 the lower one
struct HdTileShown {
    HdTileNumber number;
    std::array<u8, terrain::SQUARE_CORNERS> turn;
};
HdTileShown hd_tile_shown(u32 squares, u32 number);
