// crate_numbers.h - the numbers of the crates and their piles that the disc has inside its programs (numbers.h).
#pragma once
#include "numbers.h"

struct CrateNumbers {
    s16 pile_of_sides[43];                        // for each crate::sides, from SINGLE on, which pile it is; -1 none
    u32 sides_of_item[19];                        // crate::sides of the pile of each item a team can be told to build
    u32 sides_of_black[2];                        // the piles whose toy a black crate gives, one of them by chance
    u8 pile_of_black[10];                         // which pile has the toy of each bit of crate::BLACK_GIVES
};
const CrateNumbers& crate_numbers();
