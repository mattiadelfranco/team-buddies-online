// puffs.cpp - see puffs.h
#include "puffs.h"
#include "effects.h"

namespace {

using maths::random_number;

// Yellowish or bluish, each a little different
u32 colour_of_puff() {
    constexpr u32 YELLOWISH = 0x80B0B0, BLUISH = 0xB0B080, UP_TO = 0x7F;
    random_number();                                // the game draws one it does not look at
    if (random_number() & 1) return BLUISH | (random_number() & UP_TO);
    return YELLOWISH | (random_number() & UP_TO) << 16;
}

}  // namespace

void puffs_at(CPU*, u32 place) {
    constexpr u32 PUFFS = 8, LEAST_SIZE = 120, QUARTER = 0x3F3F3F;
    constexpr u8 PICTURE = 3;
    for (u32 i = 0; i < PUFFS; i++) {
        const u32 colour = colour_of_puff();
        const u32 effect = effects::take_effect();
        const u32 size = (random_number() & 0x3F) + LEAST_SIZE;
        const u32 puff = effects::make_cloud_at(effect, place, 0, {effects::SPLASH, (s32)size, PICTURE, colour, colour >> 2 & QUARTER});
        if (puff) seen_effect::y.set(puff, (u16)(seen_effect::y(puff) - (random_number() & 0x1FF)));
    }
}
