// battle_views.h - the views of a battle between the moment they are read from its memory and the moment they are on the screen
// (battle_views.cpp)
#pragma once
#include "game/console/psx.h"

// The battle's memory is that of this view now: what it shows, the world and the HUD, is read and kept
void keep_battle_view(u32 part_of_screen, u32 its_camera, u32 view);
// The view just kept begins with the packet that is written next, the one with its part of the screen
void battle_view_begins_here();

// The game's list goes to the graphics chip, and this packet of it has just gone. When it is the first of a view that waits, the port
// draws that view, unless it is another player's (g_gpu_skip_draw)
void draw_view_begun_by(u32 packet);
void battle_views_list_ends();                         // all of the list has gone
