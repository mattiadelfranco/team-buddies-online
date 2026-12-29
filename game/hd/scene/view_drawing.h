// view_drawing.h - draws a view of a battle without the game's own drawing (view_drawing.cpp)
#pragma once
#include "game/console/psx.h"

namespace view_drawing {

// `part_of_screen`: where the view lies (view_picture); `its_camera` has moved already. Once for each picture of the view
void draw(CPU* c, u32 part_of_screen, u32 its_camera, u32 view);

}
