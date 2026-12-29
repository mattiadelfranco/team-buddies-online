// texpack.h - pictures that are drawn in place of the game's own.
//
// Whoever draws one of the game's pictures (game/hd/models/picture_part.cpp) asks here by a hash of its colours: those of the
// 64 x 64 texel square of the sheet that holds the part it shows, or of the part itself when it crosses one, with PAD
// texels of its edge around. A PNG named after that hash (16 hex digits, "0123456789abcdef.png") is drawn instead, at any
// size: it covers the same square.
// Pictures come from the textures/ folder next to the game (TB_TEXTURES: another folder) and, while a custom level
// is picked, from the textures/ folder in its .tbmap (custom_levels.cpp); the level's win. TB_TEXTURE_DUMP=<folder> writes
// every square the renderer meets as such a PNG (once per hash): the pictures to redraw.
// Presentation only: nothing here touches the emulated machine, so online play does not depend on it.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "shared/tbmap.h"

namespace texpack {

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

// A texel's colour as straight RGBA8, 0 = transparent. The hashes are of these: whoever looks for a picture takes them from
// here, since 5 bits made into 8 another way are one off in some colours, and then no picture is found
inline u32 rgba_of_texel(u16 texel) {
    if (!texel) return 0;
    const auto to_8_bits = [&](int shift) { return ((texel >> shift & 31u) * 255 + 15) / 31; };
    return to_8_bits(0) | to_8_bits(5) << 8 | to_8_bits(10) << 16 | 0xFF000000u;
}

// Texels on each side of a square that its hash covers too: the square's edge, repeated
inline constexpr int PAD = 6;
// The hash of w x h such colours (PAD included): a picture's name, so it can never change
u64 hash(const u32* rgba, int w, int h);

using Image = tbmap::Image;   // straight RGBA8, alpha 0 = transparent
using tbmap::png_read;
using tbmap::png_write;

// main thread, at start: the textures/ folder's pictures (names only; read when first used)
void init(const std::string& base_dir);
// the custom level's pictures (its .tbmap's textures/*.png, by hash), or none (empty); blended: which of them its manifest
// says are to blend with the ground beside
void set_level(std::vector<std::pair<u64, std::vector<u8>>> pngs, const std::vector<u64>& blended);
bool is_blended(u64 hash);
// anything to look up or dump? (false: the renderer does nothing more than before)
bool active();
// bumped whenever the pictures change (a custom level picked or left): the renderer's cells are drawn again
u32 generation();
// the picture for this hash, nullptr none (a bad PNG counts as none, said once in the log)
const Image* find(u64 hash);
// TB_TEXTURE_DUMP: the square's texels (w x h, straight RGBA8) as <hash>.png, once per hash
void dump(u64 hash, const u32* rgba, int w, int h);

}  // namespace texpack
