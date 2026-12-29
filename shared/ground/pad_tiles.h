// pad_tiles.h - the pictures that a pad of 3 x 3 crates is made of, known by their hash (hash_of)
#pragma once
#include <cstdint>

namespace ground {

enum class PadPart { NONE = -1, CORNER, SIDE, MIDDLE };
struct PadTile { PadPart part; bool lit; };    // lit: its lamps

PadTile pad_tile(uint64_t hash);               // NONE: another picture

} // namespace ground
