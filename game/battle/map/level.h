// level.h - what a level says of its battle, read as it is loaded (level_layout.cpp, level_start.cpp, level_ways.cpp) and
// asked for while it goes on. Its ground and its scenery have headers of their own (ground_load.h, scenery.h).
//
// CPU* stays only in what still calls a routine that is not a normal function yet: a crate's, a toy's, the computer's ...
#pragma once
#include "level_parts.h"

namespace level {

using maths::Vector;

// ---- the map's row in the levels' settings (level_settings; level_layout.cpp)
void lay_out(CPU* c, u32 map, u32 settings);   // all of what they say of the map
void begin_backdrop(u32 world);                // the colours behind the map
// The zones where crates come down: how many the map has, the number of its first row, all the rows (zone_row)
void read_crate_zones(CPU* c, u32 count, u32 first, u32 rows);
void read_hidden_toys(u32 row);                // those that the map itself hides, from its row (level_row)
// Some of the places the level lists are drawn by lot. Only the first is ever used: the end of the battle is seen from there
void choose_places();

// ---- the files that all levels share (level_start.cpp)
void read_common(CPU* c, u32 map);             // the toys, the power-ups, how the computer decides, the scenery, the map's script
void read_minds(u32 file);                     // how each type of unit decides; those are read whose type is in this battle
void read_powerups(u32 part);                  // how many, a number for each, then another for each
void make_worn_models();                       // of what a unit wears

// ---- the ways on the map (level_ways.cpp)
void read_outlines(u32 lands_in_file);         // of what stands in the way, then the rounds, and the edges of the high land from that file
void read_rounds();
void read_lands(u32 in_file);
u32 round_numbered(u32 number);                // from 1 on. -> route, 0 none
u32 nearest_round(const Vector& place);        // the one whose first point is nearest, 0: the level has none
void read_tunnels();
// The first open tunnel at a place in half squares, or in the box between two places. -> tunnel, 0 none
u32 tunnel_at(u32 x, u32 z);
u32 tunnel_between(u32 x, u32 z, u32 other_x, u32 other_z);
u32 nearest_tunnel(const Vector& place);       // of the open ones, by their middles, 0 none
Vector middle_of_tunnel(u32 a_tunnel);         // at height 0
Vector mouth_of_tunnel(u32 a_tunnel);          // the middle of the side its mouth is on, on the ground

} // namespace level
