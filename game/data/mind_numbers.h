// mind_numbers.h - the numbers of the computer's Buddies that the disc has inside its programs (numbers.h).
#pragma once
#include "numbers.h"

struct MindNumbers {
    u16 senses_of_time[4];                        // the numbers of those that ask how long the battle has lasted
    s8 item_after[19];                            // for each item a team can build the one to build after it, 0 none
    u16 sounds_to_say[18];                        // for each thing an order may have said
};
const MindNumbers& mind_numbers();
