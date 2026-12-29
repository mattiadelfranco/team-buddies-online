// sound_samples.h - a sound effect of the disc, as the values an ordinary audio file has.
#pragma once
#include "wav.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace converter {

struct SoundSample {
    std::vector<int16_t> values;                     // for one ear
    uint32_t repeats_from = NO_REPEAT;               // after the last value it goes on from this one (wav.h)
};

// Reads one sample from its first block to the one that says it is the last, or to the end of `bytes`.
SoundSample read_sound_sample(const uint8_t* blocks, size_t bytes);

}  // namespace converter
