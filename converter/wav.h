// wav.h - the beginning of a WAV file of 16-bit values. How many there are has to be known before the first is written.
#pragma once
#include <array>
#include <cstdint>

namespace converter {

constexpr uint32_t WAV_HEADER_BYTES = 44;
std::array<uint8_t, WAV_HEADER_BYTES> wav_header(uint32_t values, int ears, int rate);

}  // namespace converter
