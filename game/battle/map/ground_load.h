// ground_load.h - shared by ground_level.cpp, ground_load.cpp and ground_shape.cpp: how the ground is made when a level is loaded.
#pragma once
#include "ground.h"
#include "level_parts.h"

namespace terrain {

void read_level(CPU* c, s32 file_number);      // the level of a battle, from that file of the disc (ground_level.cpp)

void copy_words(u32 to, u32 from, u32 count);
u32 palette_of(CPU* c, u32 its_picture);               // -> palette

// The terrain's file: how big the map is, the scenery, the vehicles the level wants, the ground. `tiles`: the number of the picture
// that its squares show parts of
void load_terrain(CPU* c, u32 file, u32 tiles);
void load_kinds(u32 file, u32 bytes);          // the kinds of ground, four to a square, then for each area its ways to others
constexpr u32 NO_AREA = 0xFFFF;
u32 area_between(u32 from, u32 to);            // the area to go through from one to another, NO_AREA: there is no way

// ground_shape.cpp
const u32 HIGHEST_OF_BLOCKS = ra(0x800BB3ECu), LOWEST_OF_BLOCKS = ra(0x800BB3E8u);   // -> a height for each block of 8 squares
const u32 CORNER_DIRECTIONS = ra(0x800BD8E4u);         // -> which way the ground leans at each corner, while it is being loaded
constexpr u32 CORNER_DIRECTION_BYTES = 8;
void measure_all_blocks(u32 write_highest, u32 write_lowest, u32 corners);
void fold_squares();
void direct_squares();                         // which way each square leans, and each corner
void light_corners();                          // how light each corner is, from the way the ground leans there and the level's lights

} // namespace terrain
