// tile_look.h - what the picture on a square of the ground says to who draws the ground anew: what lies there, and its colours.
// The game's own pictures are known by their hash (the tables tile_*.inc); of an unknown one the colours are all there is.
#pragma once
#include "colours.h"
#include "emblem_colours.h"
#include <array>
#include <cstdint>
#include <vector>

namespace ground {

constexpr int TILE = 64;                       // dots along each side
using TileDots = std::array<std::array<uint8_t, TILE>, TILE>;   // row by row: which of its colours each has

struct Tile {
    TileDots dots = {};
    std::array<uint16_t, 16> colours = {};     // five bits each of red, green and blue from the lowest
};

uint64_t hash_of(const TileDots& dots);        // the port knows by it what a picture shows, whatever its colours
uint64_t hash_of(const std::array<uint16_t, 16>& colours);
std::array<Rgb, 16> palette_of(const Tile& tile);

bool painted(Rgb c);                           // white or black, as the lines on a road are

// The kinds of picture: P plain; walls: R rock, T tall rock, M mud, S sand or snow, I ice, C cobbles, H hedge; W liquid, G gravel,
// D pebbles, L leaves, B b O stone, Q paving, V p wood, t stairs, X windows, N metal, K kerb, r road, c concrete, s ripples, Z stripes,
// j bridge, Y wall of logs, w the ends of logs on plain ground, f flowers, o d small things on plain ground, l lines, y hazard stripes,
// u m plates, h hole, a arrow, A a pad; ? not known; + a picture that a level brings whole, which says nothing of the ground: that goes
// on under it as it is beside
struct TileKind { uint64_t hash; char kind; };

// A picture that is drawn anew from simple shapes, one of them. what: l a log, c its end with the rings, i ice, n snow, k the dark
// behind them, / from here only the half above the diagonal; q flat, o a cut stone, g glass, m a kerb's metal, a an arch, h a dark
// mouth, b a ball, f a flower, z crops in a zigzag, u a ripple
struct TileShape { uint64_t hash; char what; float u, v, a, b, turn; uint32_t colour; };
extern const TileShape TILE_SHAPES[];
extern const TileShape* const TILE_SHAPES_END;

enum EmblemKind : uint8_t { E_SKULL, E_STONE_FACE, E_STONE_GRIN, E_STONE_MOUTH, E_PIG, E_COW, E_DOG, E_PENGUIN, E_GOLD_FACE, E_BUTTON, E_LAMP, E_LAMP_CORNER, E_FAN, E_RADAR,
    E_BIRD, E_HEAD, E_BOAT, E_CRAB, E_PIPES, E_BARREL, E_NUMBER, E_RIVETS, E_RING, E_ALIEN, E_ARROW, E_ROAD_ARROW, E_BIKE_BACK, E_BIKE_FRONT,
    E_RAIL, E_RAIL_END, E_RAIL_CORNER, E_RAIL_SLANT, E_SLANT_PIPES, E_SLANT_BARREL, E_KERB, E_KERB_CORNER, E_KERB_SLANT, E_KERB_TWICE, E_METAL_HALF, E_STEPS, E_STONE_STEPS, E_FRAME, // from E_RAIL on, with pipes to alien: a station's decks and walls
    E_STONES, E_COPING, E_OCTAGON, E_CLAY, E_CLAY_FLOOR, E_PAD_RING, E_PAD_H, E_HOUSE, E_GOLD, E_COUNTRY, E_SNOW_BRIDGE }; // masonry and a bridge
struct Emblem { uint64_t hash; EmblemKind what; int frame; char kind; }; // frame: of an animation, or which one; kind: of TileKind, for a picture that is not among those

struct Mark { V2 a, b; float r, w, from, to; bool light; }; // a painted line in a picture, 0..1 across it: from a to b, or with r > 0 an arc around a

struct TileLook {
    uint64_t hash = 0, palette = 0;            // of its dots, of its colours
    char kind = '?';                           // of TileKind
    char thing = ' ';                          // what lies on it (tile_things.inc)
    char shape = ' ';                          // how rock and earth lie in it (tile_rocks.inc)
    Rgb heart = {};                            // of a flower
    bool plain[4] = {};                        // each corner of the picture (bit 0 right, bit 1 bottom): one colour there, and which
    Rgb corner[4] = {};
    Rgb mean = {};                             // of what is not those colours
    Rgb whole = {};                            // the same with the fringe over a rock
    bool along = false;                        // its lines run left to right
    std::vector<Mark> marks;
    float wide = 0;                            // of a plate or a lamp: how far its middle reaches, 0: it is none
    bool round = false;
    Rgb rim = {}, ring[5] = {};                // around it, and from its edge inwards
    bool banded = false;                       // metal with a band of one colour along it
    Rgb band = {};
    const Emblem* emblem = nullptr;            // what else it shows
    EmblemColours emblem_colours;
    int drawn = -1;                            // the first of its shapes in TILE_SHAPES
    std::vector<Rgb> colours;                  // of those
    Rgb dark = {}, light = {};                 // of its wood
    bool opens = false;                        // one of the shapes is a mouth
};

TileLook recognised(uint64_t picture, uint64_t colours);   // what these two hashes alone say: what it is of, without colours and measures
TileLook measured_look_of(const Tile& tile);   // in the picture's own colours
TileLook look_of(const Tile& tile);            // in ours, if it is one of the game's (known_tiles.h)
std::vector<Rgb*> colours_of_drawing(TileLook& look); // those that what is drawn on it has, but for its mean, whole and corners

} // namespace ground
