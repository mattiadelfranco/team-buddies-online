// battle_views.h - a view of a battle between the moment it is read from the battle's memory and the moment it is drawn
// (battle_views.cpp)
#pragma once
#include "game/console/psx.h"

// What the view shows, the world and the HUD, is read now, while all of the memory is as this step left it
void keep_battle_view(u32 part_of_screen, u32 its_camera, u32 view);
void draw_kept_battle_view();                          // in the picture that is not on the screen; what was kept is gone then
