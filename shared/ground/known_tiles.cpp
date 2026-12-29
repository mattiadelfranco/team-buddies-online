// known_tiles.cpp - see known_tiles.h
#include "known_tiles.h"
#include "neon_look.h"
#include "pad_look.h"
#include "tile_drawing.h"
#include "tile_look.h"
#include <algorithm>
#include <iterator>
#include <map>
#include <utility>
#include <vector>

namespace ground {
namespace {

constexpr Rgb PALETTE[] = {
#define TINT(name, r, g, b) {r, g, b},
#include "tints.inc"
#undef TINT
};

#define TINT(name, r, g, b) constexpr Tint name = Tint::name;
#include "tints.inc"
#undef TINT

constexpr int NO_TEAM = PadLook::NO_TEAM;

// In the order of the two hashes, all these
const KnownTile TILES[] = {
#include "known_tiles.inc"
};

struct TileMarks { uint64_t picture; std::vector<Mark> marks; };
const TileMarks MARKS[] = {
#include "tile_marks.inc"
};

struct NeonTints {
    uint64_t picture, colours;
    Tint side[2];
    std::vector<Tint> light;                   // of a picture with a border along one side: near it, and away from it
    std::vector<Shade> water;
};
const NeonTints NEONS[] = {
#include "known_neon.inc"
};

template <class Row, size_t COUNT> const Row* row_of(const Row (&rows)[COUNT], uint64_t picture, uint64_t colours) {
    const auto is_before = [](const Row& row, const std::pair<uint64_t, uint64_t>& wanted) { return std::pair(row.picture, row.colours) < wanted; };
    const Row* const row = std::lower_bound(std::begin(rows), std::end(rows), std::pair(picture, colours), is_before);
    return row != std::end(rows) && row->picture == picture && row->colours == colours ? row : nullptr;
}

// From white at the border through the light's own colour to what lies away from it
Glow glow_from(Rgb light, Rgb away, float reach) {
    constexpr float LIGHT_AT = 0.375f;
    constexpr Rgb BORDER = {252, 252, 252};
    const auto between = [](Rgb a, Rgb b, float part) { return Rgb{a.r + (b.r - a.r) * part, a.g + (b.g - a.g) * part, a.b + (b.b - a.b) * part}; };
    Glow steps;
    for (int i = 0; i < GLOW_STEPS; i++) {
        const float at = reach * (float)i / (GLOW_STEPS - 1);
        steps[(size_t)i] = at < LIGHT_AT ? between(BORDER, light, at / LIGHT_AT) : between(light, away, (at - LIGHT_AT) / (1 - LIGHT_AT));
    }
    return steps;
}

} // namespace

Rgb colour_of(Shade shade) {
    const Rgb c = mul(PALETTE[(size_t)shade.tint], (float)shade.percent / 100);
    return {std::min(c.r, 255.f), std::min(c.g, 255.f), std::min(c.b, 255.f)};
}

const KnownTile* known_tile(uint64_t picture, uint64_t colours) { return row_of(TILES, picture, colours); }

const KnownTile* known_tile(const Tile& tile) {
    const KnownTile* const drawn = drawn_tile(tile);
    return drawn ? drawn : known_tile(hash_of(tile.dots), hash_of(tile.colours));
}

KnownTiles known_tiles() { return {std::begin(TILES), std::end(TILES)}; }

KnownTiles known_tiles_of(uint64_t picture) {
    const auto is_before = [](const KnownTile& tile, uint64_t wanted) { return tile.picture < wanted; };
    const auto is_after = [](uint64_t wanted, const KnownTile& tile) { return wanted < tile.picture; };
    return {std::lower_bound(std::begin(TILES), std::end(TILES), picture, is_before),
            std::upper_bound(std::begin(TILES), std::end(TILES), picture, is_after)};
}

const KnownTile* known_tile(const std::string& name) {
    static const std::map<std::string, const KnownTile*> BY_NAME = [] {
        std::map<std::string, const KnownTile*> all;
        for (const KnownTile& tile : TILES) all[tile.name] = &tile;
        return all;
    }();
    const auto its = BY_NAME.find(name);
    return its == BY_NAME.end() ? nullptr : its->second;
}

TileLook look_of(const KnownTile& tile) {
    const auto is = [&](Measured what) { return (tile.measured & what) != 0; };
    TileLook look = recognised(tile.picture, tile.colours);
    look.kind = tile.kind;
    look.along = is(ALONG);
    look.banded = is(BANDED);
    look.round = is(ROUND);
    look.wide = (float)tile.wide / TILE;
    look.emblem_colours.on_cobbles = is(ON_COBBLES);
    look.emblem_colours.on_white = is(ON_WHITE);
    for (const TileMarks& row : MARKS) if (row.picture == tile.picture) look.marks = row.marks;

    look.mean = colour_of({tile.mean});
    look.whole = colour_of({tile.whole});
    for (size_t i = 0; i < std::size(look.corner); i++) {
        look.plain[i] = tile.plain >> i & 1;
        look.corner[i] = colour_of({tile.corner[i]});
    }
    const std::vector<Rgb*> drawing = colours_of_drawing(look);
    for (size_t i = 0; i < std::min(drawing.size(), tile.drawing.size()); i++) *drawing[i] = colour_of(tile.drawing[i]);
    return look;
}

NeonLook neon_look_of(const KnownTile& tile) {
    NeonLook look;
    look.kind = neon_kind(tile.picture);
    const NeonTints* const tints = row_of(NEONS, tile.picture, tile.colours);
    if (!tints) return look;
    for (size_t i = 0; i < look.side.size(); i++) look.side[i] = colour_of({tints->side[i]});
    if (tints->light.size() == 2) {
        const Rgb light = colour_of({tints->light[0]}), away = colour_of({tints->light[1]});
        look.fill = glow_from(light, away, 1);
        look.grid = glow_from(light, away, 0.5f);      // the grid shines twice as far
    }
    for (const Shade& shade : tints->water) look.water.push_back(colour_of(shade));
    return look;
}

} // namespace ground
