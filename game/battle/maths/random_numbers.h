// random_numbers.h - the battle's random numbers. All that the rules leave to chance comes from this one row of numbers: the same
// seed and the same order of asking give the same battle, which online play and recordings count on.
#pragma once
#include "game/recompiled/region.h"

namespace maths {

// Where the last number is kept, from which the next one is made. It is part of the battle's memory: a snapshot has it
constexpr u32 RANDOM_SEED = ra(0x80013EE0u);

constexpr u32 RANDOM_NUMBERS = 32768;      // how many different ones there are
u32 random_number();                       // 0 to RANDOM_NUMBERS - 1

}
