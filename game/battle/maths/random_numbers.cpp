// random_numbers.cpp - the battle's random numbers (random_numbers.h), the row that the C language's own example makes.
#include "random_numbers.h"

namespace maths {

u32 random_number() {
    const u32 seed = mem_read32(RANDOM_SEED) * 1103515245u + 12345u;
    mem_write32(RANDOM_SEED, seed);
    return seed >> 16 & (RANDOM_NUMBERS - 1);          // its lower digits repeat after a few numbers
}

}
