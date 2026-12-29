// tints.cpp - see tints.h
#include "tints.h"
#include "neon_look.h"
#include "tile_look.h"
#include <algorithm>
#include <iterator>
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

// One of the game's pictures in one of its rows of colours, both by their hash as in TileLook. The tables are in that order.
struct TileTints {
    uint64_t picture, colours;
    Tint mean, whole, corner[4];
    std::vector<Shade> drawing;                // the others that the look has, in the order of colours_of_drawing()
};
const TileTints TILES[] = {
#include "tile_tints.inc"
};

struct NeonTints {
    uint64_t picture, colours;
    Tint side[2];
    std::vector<Tint> light;                   // of a picture with a border along one side: near it, and away from it
    std::vector<Shade> water;
};
const NeonTints NEONS[] = {
#include "neon_tints.inc"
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

void tint(TileLook& look) {
    const TileTints* const tints = row_of(TILES, look.hash, look.palette);
    if (!tints) return;
    look.mean = colour_of({tints->mean});
    look.whole = colour_of({tints->whole});
    for (size_t i = 0; i < std::size(look.corner); i++) look.corner[i] = colour_of({tints->corner[i]});
    const std::vector<Rgb*> drawing = colours_of_drawing(look);
    for (size_t i = 0; i < std::min(drawing.size(), tints->drawing.size()); i++) *drawing[i] = colour_of(tints->drawing[i]);
}

void tint(NeonLook& look, uint64_t picture, uint64_t colours) {
    const NeonTints* const tints = row_of(NEONS, picture, colours);
    if (!tints) return;
    for (size_t i = 0; i < look.side.size(); i++) look.side[i] = colour_of({tints->side[i]});
    if (tints->light.size() == 2) {
        const Rgb light = colour_of({tints->light[0]}), away = colour_of({tints->light[1]});
        look.fill = glow_from(light, away, 1);
        look.grid = glow_from(light, away, 0.5f);      // the grid shines twice as far
    }
    look.water.clear();
    for (const Shade& shade : tints->water) look.water.push_back(colour_of(shade));
}

} // namespace ground
