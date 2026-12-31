// hd_blended_edge.h - how much of a square of the ground a picture of the level's own covers, when it is to blend with the
// ground beside it: towards the squares that show something else the picture ends in a wavy line, and the ground painted
// under it is seen up to there. Only shapes: hd_squares.cpp draws them.
#pragma once
#include <functional>
#include <vector>

// A place in a square: 0 to 1 along the columns and along the rows, from its corner 0
struct HdInSquare { float along, down; };

// One of the two triangles a square is folded into, by the corner that the other one doesn't have
struct HdHalfSquare { int column, row, corner; };

// The part of that half the picture covers, three corners for each of its triangles. is_other: whether the square so many
// columns and rows away, -1 to 1, shows something else. The lines of squares side by side, and of both halves, meet.
std::vector<HdInSquare> hd_covered_part(const HdHalfSquare& half, const std::function<bool(int across, int down)>& is_other);
