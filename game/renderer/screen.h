// screen.h - the two pictures of a battle. The renderer keeps them one below the other: while one is drawn the other is on the
// screen, and with every step of the battle they change places (screen.cpp).
#pragma once
#include "game/console/psx.h"

namespace screen {

constexpr int WIDE = 640, HIGH = 256;                // of a picture; its dots are half as wide as they are high

struct Part { int left, top, wide, high; };          // of a picture

void go_dark();                                      // a battle begins: both are black, and nothing is on the screen until one is drawn
void turn_over();                                    // the one that was drawn comes on the screen, and from now on the other is drawn

// ---- drawing in the picture that is not on the screen
int top();                                           // where the renderer keeps it: its first row, and 0 is its first column
GpuDrawState only_in(const Part& part);              // nothing is drawn beside that part of it
void make_black(const Part& part);
void darken(const Part& part, u8 by);                // what is there loses that much of its red, green and blue

}  // namespace screen
