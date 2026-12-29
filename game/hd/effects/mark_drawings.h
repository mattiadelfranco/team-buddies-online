// mark_drawings.h - the drawings of the marks that float over things in a battle (hd_say.cpp, hd_mark.cpp), as strips of plain
// colour, a row of a drawing's points at a time: triangles, so they need no texture. Each is drawn once and kept
#pragma once
#include "game/hud/hud_hd.h"
#include <functional>
#include <string>
#include <vector>

namespace mark_drawings {

// In parts of the drawing's height: across from its middle, down from its first row
struct Strip { float left, right, top, bottom; u8 r, g, b; };
using Strips = std::vector<Strip>;

constexpr int POINTS = 256;                        // a mark's height
constexpr float A_ROW = .533f;                     // of a dot's width, 1 over its height: on the picture a mark's width counts in dots

// The drawing of that name. `draw` is asked for it the first time: round a place, POINTS high and `wide` across
using Draw = std::function<void(VecPic& picture, float x, float y)>;
const Strips& drawing_of(const std::string& name, float wide, const Draw& draw);

const Strips* bubble_with(int icon);               // what a buddy says, by the game's number; nullptr: it is no icon
const Strips& arrow_with(const HdButton* button);  // down to a seat, with the button over it; nullptr: the player has none for it
// What the pad nearest to there makes, by the picture the game shows of it; nullptr: the port has no drawing of that
const Strips* made_thing(int picture, int x, int z);
const Strips& order(HdOrder order);

} // namespace mark_drawings
