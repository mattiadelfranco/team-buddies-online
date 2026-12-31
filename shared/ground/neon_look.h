// neon_look.h - what a picture of the virtual maps' ground says: squares of coloured light with a grid, lit up along their borders.
#pragma once
#include "colours.h"
#include <array>
#include <cstdint>
#include <vector>

namespace ground {

struct Tile;

constexpr int GLOW_STEPS = 9;
using Glow = std::array<Rgb, GLOW_STEPS>;      // from the border inwards; the last is the colour away from any

struct NeonLook {
    // g grid; B a border along its lower side, R and along its right one, E and a thin line along its upper one; D a border from its upper
    // left corner to the lower right, two colours; d a thin line there; c a quarter of a circle; 1 2 the end and the middle of a cross's
    // arm; ^ arrow; G button; N water; H half of it, below the other diagonal; F nothing; 0 another picture
    char kind = 0;
    std::array<Rgb, 2> side = {};              // the colour between its lines; D: lower left, upper right
    Glow fill = {}, grid = {};                 // of B and E: the colour and its grid by how near the border is
    std::vector<Rgb> water;                    // of N and H: from dark to light
};

char neon_kind(uint64_t hash);
NeonLook measured_neon_look_of(const Tile& tile);      // in the picture's own colours
NeonLook neon_look_of(const Tile& tile);       // in ours (known_tiles.h)

} // namespace ground
