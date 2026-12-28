// puffs.cpp - see puffs.h
#include "puffs.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"

namespace {

const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);      // () -> the record of a new effect, 0 when there are too many
const u32 ROUTINE_SHOW_CLOUD = ra(0x80086228u);      // (an effect, -> where, 0, which look, size, 3, colour, colour at its end)

using maths::random_number;

// Yellowish or bluish, each a little different
u32 colour_of_puff() {
    constexpr u32 YELLOWISH = 0x80B0B0, BLUISH = 0xB0B080, UP_TO = 0x7F;
    random_number();                                // the game draws one it does not look at
    if (random_number() & 1) return BLUISH | (random_number() & UP_TO);
    return YELLOWISH | (random_number() & UP_TO) << 16;
}

}  // namespace

void puffs_at(CPU* c, u32 place) {
    constexpr u32 PUFFS = 8, LOOK = 6, LEAST_SIZE = 120, KIND = 3, QUARTER = 0x3F3F3F;
    for (u32 i = 0; i < PUFFS; i++) {
        const u32 colour = colour_of_puff();
        const u32 effect = shots::call_game(c, ROUTINE_NEW_EFFECT);
        const u32 size = (random_number() & 0x3F) + LEAST_SIZE;
        const u32 puff = shots::call_game(c, ROUTINE_SHOW_CLOUD, {effect, place, 0, LOOK, size, KIND, colour, colour >> 2 & QUARTER});
        if (puff) seen_effect::y.set(puff, (u16)(seen_effect::y(puff) - (random_number() & 0x1FF)));
    }
}
