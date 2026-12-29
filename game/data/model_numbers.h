// model_numbers.h - the numbers of how models look that the disc has inside its programs (numbers.h).
#pragma once
#include "numbers.h"

struct ModelNumbers {
    u16 folders_with_dress[7];                    // the files of the units that can be dressed up
    u32 colour_of_flash[5];                       // for each way a thing flashes, thing::flash from HURT on, as mesh_part::plain_colour
};
const ModelNumbers& model_numbers();
