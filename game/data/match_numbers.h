// match_numbers.h - the numbers of the round of a battle that the disc has inside its programs (numbers.h).
#pragma once
#include "numbers.h"

struct MatchNumbers {
    u16 seconds_of_silence;                       // for so many after one has spoken no unit says anything by itself
    u16 phrases[7];                               // the sounds of what the units say by themselves
    s16 beside_meeting[3];                        // x, y, z: how far each of the two stands from the place of the meeting that ends a mission
};
const MatchNumbers& match_numbers();
