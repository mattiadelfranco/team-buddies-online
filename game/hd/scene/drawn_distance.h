// drawn_distance.h - from how far the player wants to see the battle. It is this PC's alone: the picture changes, the battle does not
// (game/battle/camera/view_distance.h). There is a choice for the maps of the game's size and one for the larger ones.
#pragma once
#include "game/recompiled/rec.h"

namespace drawn_distance {

int chosen();                              // for this map, in percent of the game's own distance (VIEW_NEAREST to VIEW_FARTHEST)
void go_farther(int steps);                // less than 0: nearer. No farther than there is
void next();                               // a step farther, and after the farthest the nearest

void go_on(u32 its_camera);                // by one picture of a view: it comes a part of the way to what is chosen
double behind(u32 its_camera);             // how far behind the camera its view is drawn from now, in the map's units

}
