// tints.h - the colours of the ground, ours. The game's pictures say what lies on a square (tile_look.h); for each of them we choose its
// colours from one palette (tints.inc), so that every square of one kind of ground has the same. A picture that is not the game's,
// as a community level may bring, keeps the colours that are measured in it.
#pragma once
#include "colours.h"
#include <cstdint>

namespace ground {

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

struct TileLook;
struct NeonLook;
void tint(TileLook& look);
void tint(NeonLook& look, uint64_t picture, uint64_t colours);

} // namespace ground
