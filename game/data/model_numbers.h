// model_numbers.h - the numbers of the files of models that the disc has inside its programs (numbers.h).
#pragma once
#include "numbers.h"

struct ModelNumbers {
    u16 folders_with_dress[7];                    // the files of the units that can be dressed up
};
const ModelNumbers& model_numbers();
