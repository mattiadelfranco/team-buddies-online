// view_frame.h - shared by the files of the view family (view_*.cpp): what a view takes in, kept in the scratchpad while
// its picture is made.
#pragma once
#include "game_records.h"
#include "region.h"
#include "shots.h"   // Vector

namespace view_ours {

// The console's fast memory, where ENG 800A5898 leaves these for each view just before its scene (namespace matrix)
constexpr u32 DISTANCE_TO_PICTURE = 0x1F800382u;  // u16: how wide the view is, the larger the narrower; the first of what stays here
constexpr u32 WORLD_TO_PICTURE = 0x1F800384u;     // a place as the camera sees it, squeezed to the shape of the screen's dots
constexpr u32 WORLD_TO_CAMERA = 0x1F8003A4u;      // the same, not squeezed
constexpr u32 SIDES_OF_VIEW = 0x1F8003C4u;        // left, right, top and bottom, and two nobody reads (namespace view_side)
enum Side : u32 { LEFT, RIGHT, TOP, BOTTOM, SIDES_THAT_COUNT, BEHIND = SIDES_THAT_COUNT, AHEAD };
constexpr s32 ONE = 4096;                         // 1, in a matrix or a direction

// The part of the map that is played on, s16 each
const u32 LEAST_X = ra(0x800BE008u), LEAST_Z = ra(0x800BE010u), END_X = ra(0x800BE01Cu), END_Z = ra(0x800BE024u);

void find_matrices(CPU* c, u32 the_camera);       // how to turn and move the world for a camera
void make_ready(CPU* c, u32 part_of_screen);      // to be drawn in: cut to the screen, its four sides found
// The sides of the view that a ball is wholly outside of, a bit for each Side; its middle is as WORLD_TO_CAMERA gives it
u32 sides_outside(const shots::Vector& middle, s32 radius);

}
