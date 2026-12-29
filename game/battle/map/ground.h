// ground.h - shared by the files of the ground family (ground_*.cpp, recomp/ground.inc): the ground of a battle, a net of
// squares 512 wide with a height at each corner (ground_square and ground_corner_point in game_records.h).
//
// CPU* stays only in what still calls a routine that is not a normal function yet: a model's, a picture's, a unit's ...
#pragma once
#include "game/battle/maths/calculations.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "game/battle/physics/physics.h"
#include "game/battle/weapons/shots.h"
#include "ground_routines.h"
#include "map_size_routines.h"

namespace terrain {

using maths::random_number, maths::Vector, shots::vector_at, shots::write_vector;

constexpr s32 SQUARE = 512, HALF_SQUARE = 256;

// Squares and corners are numbered row by row, from the map's least x and z. A row has one more corner than it has squares
const u32 CORNERS = ra(0x800BB3E4u), SQUARES = ra(0x800BB3F4u);   // -> the first
struct Cell { s32 column, row; };
inline u32 number_of_corner(Cell of) { return (u32)(of.row * (s32)(MAP_W + 1) + of.column); }
inline u32 corner(Cell of) { return mem_read32(CORNERS) + number_of_corner(of) * ground_corner_point::SIZE; }
inline u32 square(Cell of) { return mem_read32(SQUARES) + (u32)(of.row * (s32)MAP_W + of.column) * ground_square::SIZE; }

inline s32 from_edge_x(s32 x) { return x + (s32)MAP_HX; }
inline s32 from_edge_z(s32 z) { return z + (s32)MAP_HZ; }
inline Cell square_with(s32 x, s32 z) { return {from_edge_x(x) / SQUARE, from_edge_z(z) / SQUARE}; }

// The heights of a square's corners: `last` is far along both
struct Heights { s32 first, far_x, far_z, last; };
Heights heights_of(Cell of);

// A square is two triangles, which are one plane when it is not folded. The first has the square's first corner in it, or, when
// it is folded from there, its corner far along z
enum Triangle : u32 { FIRST, SECOND, TRIANGLES };
Triangle triangle_under(u32 the_square, s32 x, s32 z);
Vector square_to(u32 the_square, Triangle which);      // the direction square to it, upwards, 4096 long, as the square keeps it
// Keeps it: how much of it is upwards, of 4096, and which way it leans
void keep_direction(u32 the_square, Triangle which, s32 upwards, s32 x, s32 z);
// The direction square to each triangle of a square with such heights and such a shape, into the ground and of any length
struct IntoGround { Vector of[TRIANGLES]; };
IntoGround directions_into(const Heights& heights, u32 shape);

// The squares that show one picture after another, and the pictures of all of them
const u32 MOVING_SQUARES = ra(0x800BB400u), MOVING_COUNT = ra(0x800BB404u);   // -> the first (moving_square); how many there are
const u32 FRAMES_OF_ALL = ra(0x800BB3FCu);                                    // -> the first (ground_square)
inline u32 frame_numbered(u32 number) { return mem_read32(FRAMES_OF_ALL) + number * ground_square::SIZE; }
const u32 PLACE_OF_TILES = ra(0x800541FCu);    // two s16: where in the video memory the picture is that all squares show parts of (TILES)
const u32 FIRST_PALETTE = ra(0x800C04BCu);     // the number of the colours of a pad that is team 0's
const u32 GRAVESTONE_MODEL = ra(0x800C04C0u);  // -> what all the gravestones are drawn from (figure)

maths::Lights lights_of_level();               // from where the battle keeps them

// The number of the kind of ground at a place, 0 off the map
const u32 KINDS = ra(0x800BB3F8u);             // -> a byte each, four to a square, row by row from the map's least x and z
u32 kind_at(const Vector& place);
constexpr u32 LAVA = 4;

// ---- what is asked of it (ground_squares.cpp)
s32 height_at(s32 x, s32 z);                   // up is negative
inline s32 ground_under(u32 one) { return height_at(thing::x(one), thing::z(one)); }   // how high it is where a thing is
Vector direction_at(s32 x, s32 z);             // the one square to it, upwards
bool is_too_steep(s32 x, s32 z);               // no one can stand there
Vector kept_on_map(const Vector& place);       // the same, or if that is too near to the map's edge or beyond, half a square from it
// The place a quarter of a square off a thing's body, `aside` of the way it faces, in the part of the map in use. Its height is 0
Vector place_beside(u32 one, s32 aside);
// The scenery nearest to a place that can be aimed at, not nearer than the first distance and nearer than the second, 0: however far
physics::Nearest nearest_target(const Vector& place, u32 least_squared, u32 end_squared);

// ---- what changes it
void use_part(s32 column, s32 row, s32 end_column, s32 end_row);   // that part of the map from now on, in blocks of 8 squares
void keep_square(s32 x, s32 z, bool keeps);    // the corners of the square there keep their colour and their height, or do not
// An explosion (ground_craters.cpp). Below 0, how deep is by chance, up to that much; how dark is of 4096
void make_crater(const Vector& place, s32 reach, s32 dark, s32 deep);

// ---- what moves on it (ground_moving.cpp)
void step_moving_squares();                    // the squares whose picture moves
void colour_pad(CPU* c, u32 pad, u32 colour);  // the squares of a crate pad are drawn in the colour of a team
void step_lava(CPU* c);                        // now and then a bubble bursts somewhere in the lava in view
void drop_gravestone(CPU* c, s32 colour, const Vector& place);   // it comes down where a unit of that colour died

// ---- the animations of the ground (ground_animation; ground_animations.cpp)
void forget_animations();                      // as the game's code comes into memory
void lay_out_animations(u32 count);            // their list,
void make_room_for_animations(u32 count);      // and their records
u32 new_animation();                           // one that was free
void empty_animation(u32 one);
void read_animation(u32 one, u32 row);         // as its row in the level's file says; it is started, so that it shows its first picture
u32 start_animation(u32 one);                  // its squares go from one picture to another. -> which way the next time (is_back)

} // namespace terrain
