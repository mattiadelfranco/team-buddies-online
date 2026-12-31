// view_frame.h - shared by the files of the view family (view_*.cpp): what a view takes in, kept in the scratchpad while
// its picture is made.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"   // Vector
#include "view_routines.h"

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

void find_matrices(u32 the_camera);               // how to turn and move the world for a camera
// The place of a part on the screen, and how wide and how high its camera sees. which: of the parts, when the players share the
// screen; else it is the whole of it
void share_out_screen(u32 part_of_screen, bool players_share_it, u32 which);
void make_ready(u32 part_of_screen);              // to be drawn in: cut to the screen, its four sides found
// The sides of the view that a ball is wholly outside of, a bit for each Side; its middle is as WORLD_TO_CAMERA gives it
u32 sides_outside(const shots::Vector& middle, s32 radius);

// One of the two matrices, read once for all the places it is asked about
class Eye {
public:
    explicit Eye(u32 the_matrix);
    shots::Vector sees(const shots::Vector& place) const;   // where that is from the camera: to the right, down, ahead
private:
    s32 turn_[9], move_[3];
};
shots::Vector within_16_bits(const shots::Vector& v);       // no farther than what is asked with it can tell

// Where places are seen on the picture of a view, for the rules: whole dots of its part of the screen, the same on every PC. The
// matrices are to be those of its camera (find_matrices). What is nearer than half the way to the picture is seen as from there, and
// what is behind the camera too: a mistake of the game's, kept
struct Dot { s32 x, y; };
class Picture {
public:
    explicit Picture(u32 part_of_screen);
    Dot shows(const shots::Vector& place) const;
private:
    Eye eye_;
    s64 distance_, middle_x_, middle_y_;
};

// ---- the blocks of the map, 8 x 8 squares each (view_blocks.cpp)
enum BlockHeight : u32 { AS_ITS_GROUND = 0, AS_THINGS_OVER_IT = 1 };   // how high a block is taken to be
struct Blocks {
    u32 words[VIEW_BLOCK_WORDS] = {};         // as VIEW_BLOCKS keeps them
    bool has(u32 number) const;               // a row of blocks after the other, MAP_BW of them
};
Blocks blocks_seen(BlockHeight height);

}
