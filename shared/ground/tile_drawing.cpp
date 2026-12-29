// tile_drawing.cpp - see tile_drawing.h. The two upper rows of a drawing are its picture's two hashes, a dot for each bit: every one of
// them has one of two numbers, whose colours are the same or nearly. The lowest bit of each red, green and blue of its colours is a bit
// of the second hash too. Levels that people have made hold both, so how they are written stays as it is; the rest of a drawing, and
// its colours, can change.
#include "tile_drawing.h"
#include "known_tiles.h"
#include "pad_look.h"
#include "shared/team_colours.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace ground {
namespace {

using Colours = std::array<uint16_t, 16>;

constexpr int HALF = TILE / 2, HASH_ROWS = 2;
constexpr float MIDDLE = (TILE - 1) / 2.f;

// The numbers of the colours of a drawing that is no pad's
enum Number : uint8_t { DARK, CORNER_0, CORNER_1, CORNER_2, CORNER_3, CORNER_0_TOO, CORNER_1_TOO, MEAN, WHOLE, FIRST_DRAWN, LIGHT = 15 };
constexpr size_t MOST_DRAWN = LIGHT - FIRST_DRAWN;

// Those of a pad, as the rows of colours that the game has for the teams' pads: nine shades of the team's from dark to light, four of green
namespace pad {
enum Number : uint8_t { BLACK, FIRST_SHADE, EDGE = 2, BORDER_TOO, BORDER, FACE = 6, FIRST_GREEN = 10, GREY = 14, WHITE };
constexpr int SHADES = 9, GREENS = 4;
}

// What a dot of the two rows is for a bit that is 0, and for one that is 1
struct Bits { uint8_t zero, one; };
Bits bits_at(int across, bool is_pad) {
    if (is_pad) return {pad::BORDER, pad::BORDER_TOO};
    return across < HALF ? Bits{CORNER_0, CORNER_0_TOO} : Bits{CORNER_1, CORNER_1_TOO};
}

void write_hashes(TileDots& dots, const KnownTile& tile, bool is_pad) {
    const uint64_t hashes[HASH_ROWS] = {tile.picture, tile.colours};
    for (int row = 0; row < HASH_ROWS; row++)
        for (int across = 0; across < TILE; across++) {
            const Bits bits = bits_at(across, is_pad);
            dots[(size_t)row][(size_t)across] = hashes[row] >> across & 1 ? bits.one : bits.zero;
        }
}

bool read_hashes(const TileDots& dots, bool is_pad, uint64_t (&hashes)[HASH_ROWS]) {
    for (int row = 0; row < HASH_ROWS; row++) {
        hashes[row] = 0;
        for (int across = 0; across < TILE; across++) {
            const Bits bits = bits_at(across, is_pad);
            const uint8_t dot = dots[(size_t)row][(size_t)across];
            if (dot != bits.zero && dot != bits.one) return false;
            hashes[row] |= (uint64_t)(dot == bits.one) << across;
        }
    }
    return true;
}

constexpr uint16_t LOWEST_BITS = 1 | 1 << 5 | 1 << 10;

// Three bits of the hash in each colour, from the first one on
uint16_t bits_for(size_t colour, uint64_t hash) {
    const uint64_t three = hash >> colour * 3;
    return (uint16_t)((three & 1) | (three >> 1 & 1) << 5 | (three >> 2 & 1) << 10);
}

void write_hash(Colours& colours, uint64_t hash) {
    for (size_t i = 0; i < colours.size(); i++) colours[i] = (uint16_t)((colours[i] & ~LOWEST_BITS) | bits_for(i, hash));
}

bool has_hash(const Colours& colours, uint64_t hash) {
    for (size_t i = 0; i < colours.size(); i++) if ((colours[i] & LOWEST_BITS) != bits_for(i, hash)) return false;
    return true;
}

// Never 0, which some take for a hole
uint16_t in_15_bits(Rgb c) {
    const auto part = [](float value) { return (uint16_t)std::clamp((int)std::lround(value / 8), 0, 31); };
    const uint16_t colour = (uint16_t)(part(c.r) | part(c.g) << 5 | part(c.b) << 10);
    return colour ? colour : 1 << 10;
}

template <class Draws> void draw(TileDots& dots, const Draws& number_at) {
    for (int down = 0; down < TILE; down++)
        for (int across = 0; across < TILE; across++) {
            const int number = number_at(across, down);
            if (number >= 0) dots[(size_t)down][(size_t)across] = (uint8_t)number;
        }
}

// ---------------------------------------------------------------- a pad
Colours colours_of_pad(int team) {
    constexpr float DARKEST = 0.35f, STEP = 0.12f;
    Colours row = {};
    const uint32_t plain = team == PadLook::NO_TEAM ? 0x808080 : team_colours::of(team).plain;
    const Rgb colour = {(float)team_colours::red(plain), (float)team_colours::green(plain), (float)team_colours::blue(plain)};
    for (int i = 0; i < pad::SHADES; i++) row[(size_t)(pad::FIRST_SHADE + i)] = in_15_bits(mul(colour, DARKEST + STEP * (float)i));
    for (int i = 0; i < pad::GREENS; i++) row[(size_t)(pad::FIRST_GREEN + i)] = in_15_bits({0, 80.f + 48 * (float)i, 0});
    row[pad::GREY] = in_15_bits({144, 144, 144});
    row[pad::WHITE] = in_15_bits({248, 248, 248});
    return row;
}

int in_ball(int across, int down) {
    const float from_middle = std::hypot((float)across - HALF, (float)down - HALF / 2);
    return from_middle < 10 ? pad::GREY : from_middle < 12 ? pad::WHITE : pad::BLACK;
}

// A square for a crate, with the hole that a light comes on in
int in_crates_square(int across, int down, int lamp) {
    const int from_edge = std::min({across, down, HALF - 1 - across, HALF - 1 - down});
    if (from_edge < 2) return pad::EDGE;
    const float from_middle = std::hypot((float)across - HALF / 2, (float)down - HALF / 2);
    if (from_middle < (float)lamp / 2) return pad::FIRST_GREEN + pad::GREENS - 1;
    return from_middle < 6 ? pad::FIRST_SHADE : pad::FACE;
}

// The point of an arrow that looks up, `down` below the top of its half of the picture
int in_arrow(int across, int down) {
    const int from_middle = std::abs(across - HALF / 2);
    return down >= 8 && down < 22 && from_middle <= (down - 8) / 2 + 2 ? pad::WHITE : pad::BORDER;
}

int in_pad(const PadLook& look, int across, int down) {
    const bool right = across >= HALF, low = down >= HALF;
    const int x = across % HALF, z = down % HALF;
    if (look.makes_bombs) return in_ball(across, down);
    if (look.part == PadPart::MIDDLE || (right && low)) return in_crates_square(x, z, look.lamp);
    if (look.part == PadPart::SIDE) return low ? in_crates_square(x, z, look.lamp) : in_arrow(x, z);
    if (right) return in_arrow(x, z);
    if (low) return in_arrow(z, x);
    const int from_corner = x + z;                     // the arrow that looks at the corner
    return x >= 8 && z >= 8 && from_corner < 32 ? pad::WHITE : pad::BORDER;
}

// ---------------------------------------------------------------- anything else
float from_line(const Mark& mark, float x, float z) {
    if (mark.r > 0) return std::fabs(std::hypot(x - mark.a.x, z - mark.a.z) - mark.r);
    const float along_x = mark.b.x - mark.a.x, along_z = mark.b.z - mark.a.z, length = along_x * along_x + along_z * along_z;
    const float part = length > 0 ? std::clamp(((x - mark.a.x) * along_x + (z - mark.a.z) * along_z) / length, 0.f, 1.f) : 0;
    return std::hypot(x - mark.a.x - part * along_x, z - mark.a.z - part * along_z);
}

// The ground of each corner that is plain, what lies between them in its mean colour, and the painted lines
int in_ground(const TileLook& look, int across, int down) {
    const int corner = (across >= HALF) | (down >= HALF) << 1;
    const float x = (float)across / (TILE - 1), z = (float)down / (TILE - 1);
    for (const Mark& mark : look.marks) if (from_line(mark, x, z) <= std::max(mark.w, 0.03f)) return mark.light ? LIGHT : DARK;
    const float from_its_corner = std::hypot((float)std::min(across, TILE - 1 - across), (float)std::min(down, TILE - 1 - down));
    if (look.plain[corner] && from_its_corner < HALF) return CORNER_0 + corner;
    const bool in_shade = (across * 7 + down * 13 + across * down) % 11 < 3;       // grains
    return in_shade ? WHOLE : MEAN;
}

// The colours of what is drawn there, from the outside inwards
int in_thing(size_t colours, int across, int down) {
    constexpr float WIDE = 20;
    const float inwards = 1 - std::hypot((float)across - MIDDLE, (float)down - MIDDLE) / WIDE;
    return colours && inwards > 0 ? FIRST_DRAWN + (int)(inwards * (float)colours) : -1;
}

} // namespace

Tile drawing_of(const KnownTile& tile) {
    Tile drawing;
    const bool is_pads = is_pad(tile.picture);
    if (is_pads) {
        const PadLook look = pad_look_of(tile);
        draw(drawing.dots, [&](int across, int down) { return in_pad(look, across, down); });
        drawing.colours = colours_of_pad(look.team);
    } else {
        TileLook look = look_of(tile);
        const std::vector<Rgb*> drawn = colours_of_drawing(look);
        const size_t shown = std::min(drawn.size(), MOST_DRAWN);
        draw(drawing.dots, [&](int across, int down) { return in_ground(look, across, down); });
        draw(drawing.dots, [&](int across, int down) { return in_thing(shown, across, down); });

        const auto of_corner = [&](size_t corner) { return in_15_bits(look.plain[corner] ? look.corner[corner] : look.mean); };
        for (size_t corner = 0; corner < std::size(look.corner); corner++) drawing.colours[CORNER_0 + corner] = of_corner(corner);
        drawing.colours[CORNER_0_TOO] = of_corner(0);
        drawing.colours[CORNER_1_TOO] = of_corner(1);
        drawing.colours[DARK] = in_15_bits({24, 24, 24});
        drawing.colours[MEAN] = in_15_bits(look.mean);
        drawing.colours[WHOLE] = in_15_bits(look.whole);
        drawing.colours[LIGHT] = in_15_bits({248, 248, 248});
        for (size_t i = 0; i < shown; i++) drawing.colours[FIRST_DRAWN + i] = in_15_bits(*drawn[i]);
    }
    write_hashes(drawing.dots, tile, is_pads);
    write_hash(drawing.colours, tile.colours);
    return drawing;
}

const KnownTile* drawn_tile(const Tile& tile) {
    uint64_t hashes[HASH_ROWS];
    if (!read_hashes(tile.dots, false, hashes) && !read_hashes(tile.dots, true, hashes)) return nullptr;
    const auto [picture, colours] = hashes;
    for (const KnownTile& one : known_tiles_of(picture)) if (has_hash(tile.colours, one.colours)) return &one;
    return known_tile(picture, colours);
}

} // namespace ground
