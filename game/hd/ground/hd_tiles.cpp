// hd_tiles.cpp - see hd_tiles.h
#include "hd_tiles.h"
#include "game/battle/map/ground.h"
#include "game/battle/map/ground_look.h"
#include "game/battle/pictures/thing_pictures.h"
#include <algorithm>

namespace {

constexpr u32 PAGE_WORDS = 64, DOTS_IN_WORD = 4;
constexpr s32 PIECES_IN_PAGE = PAGE_WORDS * DOTS_IN_WORD / HD_TILE;

} // namespace

HdTileNumber hd_tile_of(const terrain::SquarePicture& shown) {
    const s32 first_page = (s16)mem_read16(terrain::PLACE_OF_TILES) / (s32)PAGE_WORDS;
    const u32 left = *std::min_element(shown.across.begin(), shown.across.end()), top = *std::min_element(shown.down.begin(), shown.down.end());
    return {((s32)(shown.page_x / PAGE_WORDS) - first_page) * PIECES_IN_PAGE + (s32)left / HD_TILE, top / HD_TILE,
            shown.palette_x / thing_pictures::IN_ROW + shown.palette_y * thing_pictures::NEXT_ROW};
}

HdTileShown hd_tile_shown(u32 squares, u32 number) {
    const terrain::SquarePicture picture = terrain::picture_in(squares + number * ground_square::SIZE);
    HdTileShown shown = {hd_tile_of(picture), {}};
    const auto is_far = [](u8 place) { return place % HD_TILE >= HD_TILE / 2; };
    for (u32 i = 0; i < terrain::SQUARE_CORNERS; i++) shown.turn[i] = (u8)(is_far(picture.across[i]) | is_far(picture.down[i]) << 1);
    return shown;
}

HdTile hd_tile(const HdTileNumber& number) {
    HdTile tile;
    tile.colours = thing_pictures::row(number.colours);
    const thing_pictures::Picture& tiles = thing_pictures::picture(thing_pictures::find("TILES"));
    const u32 left = (u32)number.across * HD_TILE, top = number.down * HD_TILE;
    if (number.across < 0 || left + HD_TILE > tiles.width || top + HD_TILE > tiles.height) return tile;
    for (u32 y = 0; y < HD_TILE; y++) std::copy_n(tiles.dots.begin() + (top + y) * tiles.width + left, HD_TILE, tile.dots[y].begin());
    return tile;
}

u32 hd_tiles_battle() { return thing_pictures::battle(); }

u64 hd_tile_hash(const HdTile& tile) {
    u64 hash = 0xCBF29CE484222325ull;
    for (const auto& row : tile.dots)
        for (const u8 dot : row) hash = (hash ^ dot) * 0x100000001B3ull;
    return hash;
}
