// pad_look.h - the pictures of the pads that crates are put on: a pad is made of some squares, each a corner, a side or the middle of it
#pragma once
#include <cstdint>

namespace ground {

struct Tile;
struct KnownTile;

// Of the pads for 3 x 3 crates. NONE: a pad for four, a corner of it, or no pad at all
enum class PadPart { NONE = -1, CORNER, SIDE, MIDDLE };

bool is_pad(uint64_t picture);                 // by the hash of its dots

struct PadLook {
    static constexpr int NO_TEAM = -1;

    PadPart part = PadPart::NONE;
    int lamp = 0;                              // how wide the light in its hole is, in the picture's dots. It comes and goes
    bool makes_bombs = false;                  // of no team
    int team = NO_TEAM;                        // the number of its colour (team_colours.h)
};

PadLook pad_look_of(const KnownTile& tile);
PadLook pad_look_of(const Tile& tile);

} // namespace ground
