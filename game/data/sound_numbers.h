// sound_numbers.h - the numbers of the sounds that the disc has inside its programs (numbers.h).
#pragma once
#include "numbers.h"

struct SoundNumbers {
    u8 group_of_weapon[90];                       // for each weapon, whose sounds it has: another weapon's, or its own
    u8 people_of_colour[10];                      // for each of the disc's colours of a team its people, whose voices it has; the last is of no team
};
const SoundNumbers& sound_numbers();
