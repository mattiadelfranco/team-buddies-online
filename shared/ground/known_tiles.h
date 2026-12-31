// known_tiles.h - the game's pictures of the ground: each has a name of ours, by which the maps' texts (levels/) say what lies on a square,
// what its picture measures, and its colours. The colours are ours too, from one palette (tints.inc): every square of one kind of ground
// has the same. So nobody needs the pictures themselves. One that is not the game's, as a community level may bring, is measured
// (tile_look.h) and keeps its own colours.
#pragma once
#include "colours.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ground {

struct Tile;
struct TileLook;
struct NeonLook;

enum class Tint : uint8_t {
#define TINT(name, r, g, b) name,
#include "tints.inc"
#undef TINT
};
struct Shade {
    Tint tint;
    int percent = 100;                         // lighter or darker than the tint, for the parts of a drawing
};
Rgb colour_of(Shade shade);

// What TileLook and EmblemColours call by these names
enum Measured : uint8_t { ALONG = 1, BANDED = 2, ROUND = 4, ON_COBBLES = 8, ON_WHITE = 16 };

struct KnownTile {
    const char* name;                          // its kind, a number, and after a dot which of its colourings
    uint64_t picture, colours;                 // the hash of its dots and that of its colours
    char kind;                                 // as TileLook's
    uint8_t plain;                             // which of its corners are of one colour: a bit each
    uint8_t measured;                          // Measured
    int wide;                                  // TileLook's, in the picture's dots
    int team;                                  // of a pad: PadLook's
    Tint mean, whole, corner[4];
    std::vector<Shade> drawing;                // the other colours that its look has, in the order of colours_of_drawing()
};

const KnownTile* known_tile(const std::string& name);                  // null: there is none
const KnownTile* known_tile(uint64_t picture, uint64_t colours);
const KnownTile* known_tile(const Tile& tile);                         // the disc's picture, or the drawing of ours that stands for it
struct KnownTiles {                                                    // some that follow each other in the table
    const KnownTile *first, *last;
    const KnownTile* begin() const { return first; }
    const KnownTile* end() const { return last; }
};
KnownTiles known_tiles();                                              // all, in the order of the hashes
KnownTiles known_tiles_of(uint64_t picture);                           // one picture in each of its rows of colours
TileLook look_of(const KnownTile& tile);
NeonLook neon_look_of(const KnownTile& tile);

} // namespace ground
