// sound_samples.h - a sound effect of the disc, as the values an ordinary audio file has.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace converter {

struct SoundSample {
    static constexpr uint32_t NO_REPEAT = UINT32_MAX;
    std::vector<int16_t> values;                     // one ear, 44100 a second when it is played at its own pitch
    uint32_t repeats_from = NO_REPEAT;               // after the last value it goes on from this one, until it is stopped
};

// Reads one sample from its first block to the one that says it is the last, or to the end of `bytes`.
SoundSample read_sound_sample(const uint8_t* blocks, size_t bytes);

}  // namespace converter
