// scene_crate_box.h - the solid of a crate, or of the pile that several make: a box with the port's drawing of a crate on each side
#pragma once
#include "game/battle/maths/calculations.h"
#include "game/hd/ground/hd_world.h"
#include "scene_drawing.h"

namespace scene {

struct CrateBox {
    HdCrate which;                             // of the drawings
    maths::Vector crates;                      // how many it is made of along x, y and z
    s32 crate_side;                            // of one of them, in the game's units
    bool is_pile;                              // it always stands on the ground, so nobody sees its bottom
};

// Its middle is where its axes begin. The same one each time for the same box
const HdSolid& solid_of_crates(const CrateBox& box);

}
