// battle_picture.h - what the picture of a battle asks of those who know how things look (game/hd/scene): battle_picture.cpp says
// when, and nothing here changes the battle
#pragma once
#include "game/recompiled/rec.h"

// A view: its number, its part of the screen (view_picture), its camera, which has moved already, and its view (view)
void show_view(CPU* c, u32 number, u32 part_of_screen, u32 its_camera, u32 view);
void show_over_views();              // what all of them share, before the last view is shown
