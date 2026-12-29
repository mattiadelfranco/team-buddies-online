// map_numbers.h - the numbers of the things that stand on a map that the disc has inside its programs (numbers.h).
#pragma once
#include "numbers.h"

struct MapNumbers {
    u16 sides_of_parted_body[3];                  // how wide, high and long the body is of a thing whose parts have bodies of their own
    s16 middle_of_hidden_crate[3];                // the way from the place of a crate that was hidden in a thing to the middle of its body
};
const MapNumbers& map_numbers();
