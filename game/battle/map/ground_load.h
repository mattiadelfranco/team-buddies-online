// ground_load.h - shared by ground_level.cpp, ground_load.cpp and ground_shape.cpp: how the ground is made when a level is loaded.
#pragma once
#include "ground.h"
#include "level_parts.h"

namespace terrain {

enum MemoryEnd : u32 { TO_STAY, FOR_LOADING };         // what is taken at the second end is given back when the battle is loaded
u32 take(CPU* c, u32 bytes, MemoryEnd end, u32 name = 0);
void copy_words(u32 to, u32 from, u32 count);
u32 palette_of(CPU* c, u32 its_picture);               // -> palette

// The terrain's file: how big the map is, the scenery, the vehicles the level wants, the ground. `tiles`: the number of the picture
// that its squares show parts of
void load_terrain(CPU* c, u32 file, u32 tiles);
void load_kinds(CPU* c, u32 file, u32 bytes);          // the kinds of ground, four to a square, then eight lists of places

// ground_shape.cpp
const u32 HIGHEST_OF_BLOCKS = ra(0x800BB3ECu), LOWEST_OF_BLOCKS = ra(0x800BB3E8u);   // -> a height for each block of 8 squares
const u32 CORNER_DIRECTIONS = ra(0x800BD8E4u);         // -> which way the ground leans at each corner, while it is being loaded
constexpr u32 CORNER_DIRECTION_BYTES = 8;
void measure_all_blocks(u32 write_highest, u32 write_lowest, u32 corners);
void fold_squares(CPU* c);
void direct_squares(CPU* c);

} // namespace terrain
