// numbers_test.cpp - test harness: the numbers that the converter took out of the disc's programs (game/data/numbers.h) beside
// those programs in memory, which the game's own routines still read. If they part, the two halves of the game play by other
// numbers. It goes when the programs do.
#include "game/console/psx.h"
#include "game/data/mind_numbers.h"
#include "game/recompiled/region.h"

namespace {

template <typename Number> Number in_memory(u32 at) {
    if (sizeof(Number) == 1) return (Number)mem_read8(at);
    if (sizeof(Number) == 2) return (Number)mem_read16(at);
    return (Number)mem_read32(at);
}

template <typename Number, size_t COUNT> void compare(const char* name, const Number (&ours)[COUNT], u32 address) {
    for (u32 i = 0; i < COUNT; i++) {
        const Number theirs = in_memory<Number>(address + (u32)sizeof(Number) * i);
        if (ours[i] != theirs) fatal("numbers test: %s, place %u: %lld in the file, %lld in the program", name, i, (long long)ours[i], (long long)theirs);
    }
}

} // namespace

// bench.cpp, before the first step it looks at
void numbers_test() {
    const MindNumbers& minds = mind_numbers();
    compare("senses_of_time", minds.senses_of_time, ra(0x8010E664u));
    compare("item_after", minds.item_after, ra(0x800B9B60u));
    compare("sounds_to_say", minds.sounds_to_say, ra(0x8010E69Cu));
    plog("numbers test: the files and the programs agree\n");
}
