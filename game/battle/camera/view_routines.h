// view_routines.h - what a view takes in, how its camera moves, and which blocks of the map are in it.
#pragma once
#include "game/recompiled/rec.h"

// What a view takes in, how its camera moves, and what its player's pad says
// its routines (game/battle/camera/view_*.cpp):
namespace view_ours {
void set_matrices(CPU* c);
void share_out_screen(CPU* c);
void set_picture(CPU* c);
void cut_to_screen(CPU* c);
void set_sides(CPU* c);
u32 ball_outside(CPU* c);
void find_blocks_in_view(CPU* c);
void set_camera_mode(CPU* c);
void step_camera(CPU* c);
void aim_at_face(CPU* c);
u32 ground_height(CPU* c);
u32 is_on_map(CPU* c);
u32 is_ground_between(CPU* c);
u32 is_in_ground(CPU* c);
void step_view(CPU* c);
void clear_parts_of_screen(CPU* c);
u32 take_part_of_screen(CPU* c);
void begin_first_view(CPU* c);
void write_button_layouts(CPU* c);
void clear_views(CPU* c);
void set_cameras_back(CPU* c);
u32 take_camera(CPU* c);
void set_mode_of_player(CPU* c);
void look_about(CPU* c);
void read_controller(CPU* c);
void step_motors(CPU* c);
}

// The blocks in view and those of all the views together (view_blocks.cpp): a bit a block, 32 / MAP_BW rows of blocks a
// word. On a map of another size than 64 x 64 the table of the sectors is here too, 108 bytes each, at the most 15 x 15.
constexpr u32 VIEW_BLOCK_WORDS = 8;
const u32 VIEW_BLOCKS = PORT_RAM + 0x40000, VIEW_BLOCKS_OF_ALL = VIEW_BLOCKS + VIEW_BLOCK_WORDS * 4, MAP_SECT_BIG = PORT_RAM + 0x41000;

namespace view_blocks {
u32 words();               // how many this map takes
u32 rows_from(u32 z);      // how many rows of blocks the word has that begins at this z
bool any();                // whether one is in view
u32 count();
u32 number_of(u32 which);  // the which-th of those in view, from 0: its row * MAP_BW + its column
bool holds(u32 place);     // whether the block of the position at this address is in view
void set_each(bool seen);
void forget_all_views();   // the picture begins,
void add_to_all_views();   // a view's blocks were found,
void give_all_views();     // and the last view is done: from here on those of all of them are in view
}
