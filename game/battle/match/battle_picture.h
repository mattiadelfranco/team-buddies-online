// battle_picture.h - what the picture of a battle asks of those who know how things look (game/hd/scene): battle_picture.cpp says
// when, and nothing here changes the battle
#pragma once
#include "game/recompiled/rec.h"

// It has just been loaded: how its ground is drawn is worked out while it is as the level has it. Explosions change it later,
// and a player who comes back to an online battle gets it as they left it, before the first picture
void look_at_new_ground();

void begin_with_dark_screen();       // of a battle: nothing is on it until the first picture is drawn
void turn_pictures_over(bool begins_black);   // the one that was drawn comes on the screen, and the other is drawn from now on

// A view: its number, its part of the screen (view_picture), its camera, which has moved already, and its view (view).
// What it shows is read while the memory is as the step left it, and drawn when the other picture has had its time on the screen
void keep_view(CPU* c, u32 part_of_screen, u32 its_camera, u32 view);
void draw_kept_view(u32 number);
void keep_over_views();              // what all of them share, before the last view is kept
void draw_kept_over_views();         // and the black lines between them
