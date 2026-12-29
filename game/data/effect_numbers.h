// effect_numbers.h - the numbers of what is seen of a battle beside its things that the disc has inside its programs (numbers.h).
#pragma once
#include "numbers.h"

// How a puff grows and fades
struct PuffCourse {
    s32 size;                                     // it begins with
    u32 colour;
    s32 rise;                                     // in a step
    s32 last_size, size_step;                     // it grows until the one by the other in a step; below 0 it shrinks
    u32 colour_loss;                              // in a step; with no more colour than that it is over
};
// How a flash does
struct FlashCourse {
    u32 brightens, lasts;                         // so many steps, and so many in all
    u32 gain, loss;                               // of colour, in a step
};

struct EffectNumbers {
    static constexpr u32 PUFFS = 10, FLASHES = 3;
    PuffCourse puffs[PUFFS];                      // by PuffKind (game/battle/effects/effects.h)
    FlashCourse flashes[FLASHES];                 // by FlashKind
};
const EffectNumbers& effect_numbers();
