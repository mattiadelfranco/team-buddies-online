// pictures.h - the two pictures a battle is drawn in, by turns: one is on the screen while the commands of the other are
// put together. This is what a step of a battle waits for, and all there is to its speed.
#pragma once
#include "game/recompiled/rec.h"

namespace pictures {

// How long each picture is on the screen, at least: a battle makes one with every step, 25 a second
constexpr u8 VBLANKS_OF_ONE = 2;

void wait_for_vblank(CPU* c);         // until the screen begins its next picture
void wait_until_drawn(CPU* c);        // until the console has drawn all that it was given

// The count of vblanks a picture waits for begins anew: a wait of another kind has just ended
void count_from_here();
// From now on a picture waits as a battle's do
void begin_rhythm();

}  // namespace pictures
