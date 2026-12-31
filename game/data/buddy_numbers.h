// buddy_numbers.h - the numbers of the Buddies and of the other units that the disc has inside its programs (numbers.h).
#pragma once
#include "numbers.h"

struct BuddyNumbers {
    static constexpr u32 FOOTINGS = 11, OF_A_FOOTING = 4, SURPRISES = 8;   // the last a power of two: one is taken by chance
    s16 middle_of_body[3];                        // the way from its place to the middle of the body of a new unit
    u16 feet_down[9];                             // three for each of three ways to walk: its bits of activity, and the frames in which each foot comes down
    u32 colour_of_debris[62];                     // for each type of unit, of what flies off as it bursts
    u16 footings[FOOTINGS * OF_A_FOOTING];        // how each kind of ground, then two power-ups, take a unit: its grip and its shares of push, brake and top speed
    u8 surprises[SURPRISES];                      // the toys that a question mark can turn out to be
};
const BuddyNumbers& buddy_numbers();
