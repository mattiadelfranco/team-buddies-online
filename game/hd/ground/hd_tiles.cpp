// hd_tiles.cpp - see hd_tiles.h
#include "hd_tiles.h"
#include "game/battle/map/ground.h"
#include "game/battle/map/ground_look.h"
#include "game/battle/pictures/thing_pictures.h"
#include "game/hd/models/picture_part.h"
#include "shared/team_colours.h"
#include <algorithm>

namespace {

constexpr u32 PIECES_IN_SHEET = 256 / HD_TILE;

const ground::KnownTile* known_in(const HdTileNumber& number) {
    return number.colours == thing_pictures::NO_ROW ? nullptr : terrain::known_picture(number.across);
}

// All of colour 0 where the picture has nothing
ground::Tile dots_of(const HdTileNumber& number) {
    ground::Tile tile;
    tile.colours = thing_pictures::row(number.colours);
    const thing_pictures::Picture& tiles = thing_pictures::picture(thing_pictures::find("TILES"));
    const u32 left = number.across * HD_TILE, top = number.down * HD_TILE;
    if (number.colours == thing_pictures::NO_ROW || left + HD_TILE > tiles.width || top + HD_TILE > tiles.height) return tile;
    for (u32 y = 0; y < HD_TILE; y++) std::copy_n(tiles.dots.begin() + (top + y) * tiles.width + left, HD_TILE, tile.dots[y].begin());
    return tile;
}

// Whether the level, or the player's folder textures/, has a picture to show in place of it
bool is_replaced(const HdTileNumber& number) {
    const int left = number.across * HD_TILE, top = number.down * HD_TILE;
    return has_picture_instead({thing_pictures::find("TILES"), number.colours, left, top, left + HD_TILE - 1, top + HD_TILE - 1});
}

} // namespace

HdTileNumber hd_tile_of(const terrain::SquarePicture& shown) {
    const u32 left = *std::min_element(shown.across.begin(), shown.across.end()), top = *std::min_element(shown.down.begin(), shown.down.end());
    return {shown.sheet * PIECES_IN_SHEET + left / HD_TILE, top / HD_TILE, shown.colours};
}

HdTileShown hd_tile_shown(u32 squares, u32 number) {
    const terrain::SquarePicture picture = terrain::picture_in(squares + number * ground_square::SIZE);
    HdTileShown shown = {hd_tile_of(picture), {}};
    const auto is_far = [](u8 place) { return place % HD_TILE >= HD_TILE / 2; };
    for (u32 i = 0; i < terrain::SQUARE_CORNERS; i++) shown.turn[i] = (u8)(is_far(picture.across[i]) | is_far(picture.down[i]) << 1);
    return shown;
}

ground::TileLook hd_tile_look(const HdTileNumber& number) {
    const ground::KnownTile* const known = known_in(number);
    if (known) return ground::look_of(*known);
    ground::TileLook look = ground::look_of(dots_of(number));
    if (look.kind == '?' && is_replaced(number)) look.kind = '+';
    return look;
}

ground::NeonLook hd_neon_look(const HdTileNumber& number) {
    const ground::KnownTile* const known = known_in(number);
    return known ? ground::neon_look_of(*known) : ground::neon_look_of(dots_of(number));
}

// A pad that is a team's shows its picture in a row of colours that the game has for the teams (terrain::colour_pad)
ground::PadLook hd_pad_look(const HdTileNumber& number) {
    const ground::KnownTile* const known = known_in(number);
    ground::PadLook look = known ? ground::pad_look_of(*known) : ground::pad_look_of(dots_of(number));
    if (const std::optional<int> colour = terrain::colour_of_pad(number.colours)) {
        const bool is_a_teams = team_colours::is_a_teams(*colour) && *colour != team_colours::GREY;
        look.team = is_a_teams ? *colour : ground::PadLook::NO_TEAM;
    }
    return look;
}

u32 hd_tiles_battle() { return thing_pictures::battle(); }
