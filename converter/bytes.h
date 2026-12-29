// bytes.h - whole numbers in the disc's files, the lowest byte first
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace converter {

inline uint32_t number_at(const std::vector<uint8_t>& bytes, size_t at) {
    return bytes[at] | bytes[at + 1] << 8 | bytes[at + 2] << 16 | (uint32_t)bytes[at + 3] << 24;
}

inline void put_number(std::vector<uint8_t>& bytes, size_t at, uint32_t number) {
    for (size_t i = 0; i < 4; i++) bytes[at + i] = (uint8_t)(number >> 8 * i);
}

} // namespace converter
