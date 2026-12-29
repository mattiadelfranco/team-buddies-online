// wav.h - WAV files of 16-bit values.
#pragma once
#include <cstdint>
#include <vector>

namespace converter {

struct WavFormat {
    int ears;                                        // 1, or 2 with a value for the left and one for the right in turn
    int rate;                                        // values a second, for each ear
};

// A whole file. With `repeats_from` it says, in the way of samplers (the chunk "smpl"), that after the last value it goes on
// from that one; NO_REPEAT: it ends.
constexpr uint32_t NO_REPEAT = UINT32_MAX;
std::vector<uint8_t> wav_file(const std::vector<int16_t>& values, const WavFormat& format, uint32_t repeats_from = NO_REPEAT);

}  // namespace converter
