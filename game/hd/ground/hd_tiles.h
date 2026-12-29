// hd_tiles.h - what the squares of the ground show: each has a piece of 64 x 64 dots of one big picture (TILES), turned one way or
// another, in a row of sixteen colours. The HD ground knows by it what lies there. The level editor, which has these files without
// the battle's, brings a hd_tiles.cpp of its own.
#pragma once
#include "game/battle/map/square_picture.h"
#include "game/recompiled/rec.h"
#include <array>
#include <tuple>

constexpr int HD_TILE = 64;                    // dots along each side

using HdTileDots = std::array<std::array<u8, HD_TILE>, HD_TILE>;   // row by row: which of its colours each has

struct HdTile {
    HdTileDots dots = {};
    std::array<u16, 16> colours = {};          // five bits each of red, green and blue from the lowest
};

// Which one: how many pieces from the left and from the top of the picture, and the number of the row of colours
struct HdTileNumber {
    u32 across = 0, down = 0, colours = 0;     // 0: a square that shows nothing
};
inline bool operator<(const HdTileNumber& a, const HdTileNumber& b) {
    return std::tie(a.across, a.down, a.colours) < std::tie(b.across, b.down, b.colours);
}

HdTileNumber hd_tile_of(const terrain::SquarePicture& shown);
HdTile hd_tile(const HdTileNumber& number);    // all of colour 0 where the picture has nothing
u32 hd_tiles_battle();                         // changes when the numbers begin to stand for another battle's

// The same for one of the squares in the battle's memory (ground_square, the first at `squares`), and which corner of the piece
// each of its corners has: bit 0 the right one, bit 1 the lower one
struct HdTileShown {
    HdTileNumber number;
    std::array<u8, terrain::SQUARE_CORNERS> turn;
};
HdTileShown hd_tile_shown(u32 squares, u32 number);

// By this the port knows what a piece shows, whatever its colours (hd_cells.inc and the like)
u64 hd_tile_hash(const HdTile& tile);
