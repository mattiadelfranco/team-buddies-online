// pictures.h - the two pictures a battle is drawn in, by turns: one is on the screen while the commands of the other are
// put together. This is what a step of a battle waits for, and all there is to its speed.
#pragma once
#include "game/recompiled/rec.h"

namespace pictures {

// The screen of a battle: its two pictures are laid out in the picture memory and wiped, and there is room for the commands
// that draw each
void make_room_for_commands(u32 bytes_of_one);
void set_screen();

// What is done with the picture that was made
enum What : u32 { SCREEN_ON = 1, DRAW = 2, WIPE = 4 };
void show_and_draw(u32 what);
void go_to_next(u32 what);            // the picture made is finished and shown when its time has come, and the next begins
void go_to_next_view(u32 what);       // the list of one view goes out, and the next view's begins, of the same picture
void begin_list();                    // of the picture being made: it is empty,
void begin_commands();                // and so is the room for its commands

}  // namespace pictures
