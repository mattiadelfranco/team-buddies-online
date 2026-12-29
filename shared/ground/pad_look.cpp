// pad_look.cpp - see pad_look.h
#include "pad_look.h"
#include "known_tiles.h"
#include "shared/team_colours.h"
#include "tile_drawing.h"
#include "tile_look.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace ground {
namespace {

constexpr PadPart SMALL = PadPart::NONE, CORNER = PadPart::CORNER, SIDE = PadPart::SIDE, MIDDLE = PadPart::MIDDLE;
constexpr int LIT = 8;                         // of the wide ones, whose light has one size

struct KnownPad { uint64_t picture; PadPart part; int lamp; bool makes_bombs; };
constexpr KnownPad PADS[] = {
    // the game's
    {0x005B77DD3C868670ull, SMALL, 7, false},
    {0x08EC8C562B4E9077ull, SMALL, 7, false},
    {0x34BA475ABA88AB7Eull, SMALL, 3, false},
    {0x48072DE223697237ull, SMALL, 5, false},
    {0x68308E15F2E7E67Eull, SMALL, 5, false},
    {0xAB5E6C9446350E0Eull, SMALL, 7, false},
    {0xEE1CB67E3B550345ull, SMALL, 7, false},
    {0xF5DA397D0DF4FC11ull, SMALL, 7, false},
    {0x348FD2851C5D8579ull, SMALL, 0, true},
    // the level editor's: its tools/tb_padart.py, _big_cells()
    {0x0568391288E45F75ull, MIDDLE, 0, false},
    {0x206EC2A2D68889CDull, SIDE, LIT, false},
    {0x2D7F2932F7693AA9ull, SIDE, LIT, false},
    {0x434AF6EA07877A45ull, MIDDLE, 0, false},
    {0x4A86994D01183770ull, CORNER, 0, false},
    {0x4C8277A096E0F869ull, SIDE, 0, false},
    {0x4EBBDE60242F061Bull, CORNER, LIT, false},
    {0x5773945C4FE339B8ull, CORNER, LIT, false},
    {0x78A3681602A24E55ull, MIDDLE, LIT, false},
    {0x82EA265A222A5389ull, SIDE, LIT, false},
    {0xAF4804532CC886C5ull, MIDDLE, LIT, false},
    {0xD0E42886B895ADB2ull, CORNER, LIT, false},
    {0xD87794299CF45635ull, SIDE, 0, false},
    {0xE5BBD3DFD754E235ull, MIDDLE, LIT, false},
    {0xFDFFE6A5138605DEull, CORNER, 0, false},
};
const KnownPad* known_pad(uint64_t picture) {
    const KnownPad* const pad = std::find_if(std::begin(PADS), std::end(PADS), [&](const KnownPad& one) { return one.picture == picture; });
    return pad == std::end(PADS) ? nullptr : pad;
}

// The team whose colour the border has a dark shade of
int team_of_border(Rgb border) {
    constexpr Rgb OF_NO_TEAM = {115, 115, 132};
    const auto alike = [&](Rgb c) {
        const float length = std::hypot(c.r, c.g, c.b) * std::hypot(border.r, border.g, border.b);
        return length > 0 ? (c.r * border.r + c.g * border.g + c.b * border.b) / length : 0;
    };
    int team = PadLook::NO_TEAM;
    float best = alike(OF_NO_TEAM);
    for (const int colour : team_colours::OF_TEAMS) {
        const uint32_t plain = team_colours::of(colour).plain;
        const float its = alike({(float)team_colours::red(plain), (float)team_colours::green(plain), (float)team_colours::blue(plain)});
        if (its <= best) continue;
        best = its;
        team = colour;
    }
    return team;
}

int lamp_in(const Tile& tile, const std::array<Rgb, 16>& colours) {
    constexpr size_t ROW = 48, LEFT = 40, RIGHT = 56;       // through the middle of the hole
    return (int)std::count_if(tile.dots[ROW].begin() + LEFT, tile.dots[ROW].begin() + RIGHT, [&](uint8_t dot) {
        const Rgb c = colours[dot];
        return c.g > c.r + 40 && c.g > c.b + 40;
    });
}

} // namespace

bool is_pad(uint64_t picture) { return known_pad(picture) != nullptr; }

PadLook pad_look_of(const KnownTile& tile) {
    const KnownPad* const pad = known_pad(tile.picture);
    return pad ? PadLook{pad->part, pad->lamp, pad->makes_bombs, tile.team} : PadLook{};
}

PadLook pad_look_of(const Tile& tile) {
    const std::array<Rgb, 16> colours = palette_of(tile);
    const auto at = [&](size_t across, size_t down) { return colours[tile.dots[down][across]]; };
    constexpr size_t BORDER = 4;               // which of its colours that is, of the wide ones and of our drawings: the middle of a pad shows none of it
    if (const KnownTile* const drawn = drawn_tile(tile); drawn && is_pad(drawn->picture)) {
        PadLook look = pad_look_of(*drawn);
        look.team = team_of_border(colours[BORDER]);       // it can be shown in another team's row
        return look;
    }
    if (const KnownPad* const pad = known_pad(hash_of(tile.dots)))
        return {pad->part, pad->lamp, pad->makes_bombs, team_of_border(pad->part == PadPart::NONE ? at(1, 1) : colours[BORDER])};
    // a grey ball on a border that is as good as black
    const Rgb border = at(1, 1), ball = at(32, 16);
    const bool makes_bombs = std::max({border.r, border.g, border.b}) < 16 && ball.r > 100 && ball.r == ball.g && ball.g == ball.b;
    return {PadPart::NONE, lamp_in(tile, colours), makes_bombs, team_of_border(border)};
}

} // namespace ground
