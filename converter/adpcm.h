// adpcm.h - the one step that the disc's two kinds of compressed sound share: a value is what the disc holds of it, plus
// what the two values before it foretell. Whole numbers only, so every PC makes the same files.
#pragma once
#include <algorithm>
#include <cstdint>

namespace converter::adpcm {

// The two values before the next one
struct Before {
    int32_t one = 0, two = 0;
    bool operator==(const Before& other) const { return one == other.one && two == other.two; }
};

constexpr int VALUES_OF_UNIT = 28;                   // that share one way of foretelling and one shift

// How much of each of the two values before goes into the next, in 64ths, for each way of foretelling
struct Weights { int32_t one, two; };
constexpr Weights WEIGHTS[] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
constexpr int MOST_SHIFT = 12, SHIFT_OF_WRONG_ONES = 9;   // the console takes a shift above 12 for 9

inline int shift_of(uint8_t header) {
    const int shift = header & 0x0F;
    return shift > MOST_SHIFT ? SHIFT_OF_WRONG_ONES : shift;
}

// `held`: what the disc holds, moved up to the top of 16 bits
inline int16_t next_value(int16_t held, int shift, const Weights& weights, Before& before) {
    const int32_t foretold = (before.one * weights.one + before.two * weights.two + 32) >> 6;
    const int32_t value = std::clamp((held >> shift) + foretold, -32768, 32767);
    before = {value, before.one};
    return (int16_t)value;
}

}  // namespace converter::adpcm
