// buddy_numbers.h - the numbers of the Buddies and of the other units that the disc has inside its programs (numbers.h).
#pragma once
#include "numbers.h"

struct BuddyNumbers {
    s16 middle_of_body[3];                        // the way from its place to the middle of the body of a new unit
    u16 feet_down[9];                             // three for each of three ways to walk: its bits of activity, and the frames in which each foot comes down
    u32 colour_of_debris[62];                     // for each type of unit, of what flies off as it bursts
};
const BuddyNumbers& buddy_numbers();
