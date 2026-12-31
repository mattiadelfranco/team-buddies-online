// hd_blended_edge.cpp - see hd_blended_edge.h. Every place has a number, how far inside the picture it is: its distance from
// the nearest square with something else, less the depth of the line's waves there. Both are worked out from where the place
// is on the map, so squares that share a side find the same numbers on it.
#include "hd_blended_edge.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace {

constexpr int STEPS = 8;                       // the pieces a side is cut in
constexpr float LINE = 0.13f, WAVES = 0.09f;   // how far in the line runs, and how much nearer or farther at most: in squares

struct Measured { HdInSquare at; float inside; };   // above 0: the picture covers it

// Between -1 and 1, without a pattern that the eye finds along a few squares
float wave_at(float column, float row) {
    return std::sin(5.3f * column + 1.7f * std::sin(3.1f * row)) * 0.5f + std::sin(4.7f * row + 1.9f * std::sin(2.9f * column)) * 0.5f;
}

float distance_from_square(const HdInSquare& at, int across, int down) {
    const auto outside = [](float place, int square) { return std::max({(float)square - place, place - (float)(square + 1), 0.0f}); };
    return std::hypot(outside(at.along, across), outside(at.down, down));
}

// What of a triangle is covered, added to `covered`: the part of it on that side of the line, which is straight within it
void add_covered(const std::array<Measured, 3>& triangle, std::vector<HdInSquare>& covered) {
    std::vector<HdInSquare> outline;
    for (size_t i = 0; i < triangle.size(); i++) {
        const Measured& one = triangle[i];
        const Measured& next = triangle[(i + 1) % triangle.size()];
        if (one.inside > 0) outline.push_back(one.at);
        if ((one.inside > 0) == (next.inside > 0)) continue;
        const float share = one.inside / (one.inside - next.inside);
        outline.push_back({one.at.along + (next.at.along - one.at.along) * share, one.at.down + (next.at.down - one.at.down) * share});
    }
    for (size_t i = 2; i < outline.size(); i++) covered.insert(covered.end(), {outline[0], outline[i - 1], outline[i]});
}

} // namespace

std::vector<HdInSquare> hd_covered_part(const HdHalfSquare& half, const std::function<bool(int across, int down)>& is_other) {
    std::vector<std::array<int, 2>> others;
    for (int down = -1; down <= 1; down++)
        for (int across = -1; across <= 1; across++)
            if ((across || down) && is_other(across, down)) others.push_back({across, down});

    // Steps are counted from the half's own corner, so that no piece crosses the fold
    const bool from_right = half.corner & 1, from_below = half.corner >> 1;
    const auto measured = [&](int along, int down) {
        const float a = (float)along / STEPS, d = (float)down / STEPS;
        const HdInSquare at = {from_right ? 1 - a : a, from_below ? 1 - d : d};
        float distance = 2;                    // farther than any square beside this one
        for (const auto& [across, below] : others) distance = std::min(distance, distance_from_square(at, across, below));
        return Measured{at, distance - LINE - WAVES * wave_at((float)half.column + at.along, (float)half.row + at.down)};
    };
    std::vector<HdInSquare> covered;
    for (int down = 0; down < STEPS; down++)
        for (int along = 0; along + down < STEPS; along++) {
            const Measured right = measured(along + 1, down), below = measured(along, down + 1);
            add_covered({measured(along, down), right, below}, covered);
            if (along + down + 1 < STEPS) add_covered({right, measured(along + 1, down + 1), below}, covered);
        }
    return covered;
}
