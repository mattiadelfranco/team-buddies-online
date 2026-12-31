// picture_names.h - how a picture that is drawn in the place of another is named (a level's textures/<16 hex digits>.png, texpack.h):
// after a hash of the colours it covers. For the game, which looks for them, and for who changes what they cover (level_of_ours.h).
#pragma once
#include <cstddef>
#include <cstdint>

namespace picture_names {

// A dot's colour as straight RGBA8, 0 = transparent. The hashes are of these: whoever looks for a picture takes them from
// here, since 5 bits made into 8 another way are one off in some colours, and then no picture is found
inline uint32_t rgba_of(uint16_t colour) {
    if (!colour) return 0;
    const auto to_8_bits = [&](int shift) { return ((colour >> shift & 31u) * 255 + 15) / 31; };
    return to_8_bits(0) | to_8_bits(5) << 8 | to_8_bits(10) << 16 | 0xFF000000u;
}

// Dots on each side of a square that its hash covers too: the square's edge, repeated
inline constexpr int PAD = 6;

// The hash of wide x high such colours (PAD included): a picture's name, so it can never change
inline uint64_t hash(const uint32_t* rgba, int wide, int high) {
    uint64_t x = 0x9E3779B97F4A7C15ull ^ ((uint64_t)(uint32_t)wide << 32 | (uint32_t)high);
    for (size_t i = 0, n = (size_t)wide * (size_t)high; i < n; i++) {
        x = (x ^ rgba[i]) * 0x100000001B3ull;
        x ^= x >> 29;
    }
    return x ? x : 1;
}

} // namespace picture_names
