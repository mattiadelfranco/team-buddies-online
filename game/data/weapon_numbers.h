// weapon_numbers.h - numbers that the disc has inside its programs (numbers.h): those of the boss's weapon that draws Buddies in.
// What a set of weapons can change is not here: it is in the files of the weapons themselves.
#pragma once
#include "numbers.h"

struct WeaponNumbers {
    s16 sparks_from_boss[3];                      // the way its sparks go when a Buddy was drawn in, before it is turned
    s16 sparks_to_boss[3];                        // and while it gets ready
};
const WeaponNumbers& weapon_numbers();
