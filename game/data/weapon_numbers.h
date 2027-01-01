// weapon_numbers.h - numbers of the weapons that no record of theirs has (numbers.h): those of the boss's weapon that draws Buddies in,
// which the disc has inside its programs, and ours of the mines.
// What a set of weapons can change is not here: it is in the files of the weapons themselves.
#pragma once
#include "numbers.h"

struct WeaponNumbers {
    s16 sparks_from_boss[3];                      // the way its sparks go when a Buddy was drawn in, before it is turned
    s16 sparks_to_boss[3];                        // and while it gets ready
    u16 mine_size;                                // a mine's own, from its middle to its rim
    u16 mine_tread;                               // so near to its middle it is trodden on
    u16 mine_arming;                              // steps it lies before it can go off
    u16 mines_of_team;                            // the most a team has: one more, and its oldest goes
};
const WeaponNumbers& weapon_numbers();
