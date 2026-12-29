// match_numbers.h - the numbers of the round of a battle that the disc has inside its programs (numbers.h).
#pragma once
#include "numbers.h"

struct MatchNumbers {
    s16 beside_meeting[3];                        // x, y, z: how far each of the two stands from the place of the meeting that ends a mission
};
const MatchNumbers& match_numbers();
