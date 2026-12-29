// effect_numbers.cpp - see effect_numbers.h.
#include "effect_numbers.h"

namespace {

// In the file a row is as the disc has it, in words. A puff's size and its rise are the lower halves of theirs
EffectNumbers read() {
    constexpr u32 OF_A_PUFF = 6, OF_A_FLASH = 4;
    const numbers::SubjectFile file("effects");
    u32 puffs[EffectNumbers::PUFFS * OF_A_PUFF], flashes[EffectNumbers::FLASHES * OF_A_FLASH];
    file.read("puffs", puffs);
    file.read("flashes", flashes);
    EffectNumbers all;
    for (u32 i = 0; i < EffectNumbers::PUFFS; i++) {
        const u32* const row = puffs + i * OF_A_PUFF;
        all.puffs[i] = {(u16)row[0], row[1], (u16)row[2], (s32)row[3], (s32)row[4], row[5]};
    }
    for (u32 i = 0; i < EffectNumbers::FLASHES; i++) {
        const u32* const row = flashes + i * OF_A_FLASH;
        all.flashes[i] = {row[0], row[1], row[2], row[3]};
    }
    return all;
}

} // namespace

const EffectNumbers& effect_numbers() {
    static const EffectNumbers all = read();
    return all;
}
