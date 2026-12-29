// map_size_routines.h - how large the loaded map is.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// the loaded map's size (map_size.cpp): the game's own maps are 64 x 64 tiles and its code said so everywhere; the
// recompiler's patches (recomp/map_size.inc) put these in the place of its numbers, so that a custom level can be
// 16 to 120 tiles a side, in eights. On a 64 x 64 map every patched statement computes what the game's own did.
REC_API extern u32 g_map_w, g_map_h;           // tiles
#define MAP_W g_map_w
#define MAP_H g_map_h
#define MAP_HX (g_map_w << 8)                  // half the map in world units, 512 a tile (16384)
#define MAP_HZ (g_map_h << 8)
#define MAP_BW (g_map_w >> 3)                  // blocks of 8 x 8 tiles in a row, rows of them (8)
#define MAP_BH (g_map_h >> 3)
#define MAP_VROW ((g_map_w + 1u) * 8u)         // bytes of a row of corners (520) and of a row of tiles (1024)
#define MAP_TROW (g_map_w * 16u)
#define MAP_BIG (g_map_w != 64u || g_map_h != 64u)
#define MAP_NS (MAP_BW * MAP_BH)                // the objects' sectors, one a block (64)

REC_API void map_size_level(u32 terrain_file);
REC_API void map_size_reset();

// the difference of two places, which the game's code cuts to 16 bits: a 64 x 64 map is 32768 units wide and it fits;
// on a bigger one two places can be further apart, and the difference is held at the most 16 bits take, so that
// what is far stays far, on the right side
static inline u32 map_d16(u32 d) {
    if (!MAP_BIG) return d;
    const s32 v = (s32)d;
    return (u32)(v > 32767 ? 32767 : v < -32767 ? -32767 : v);
}
// the same where the game subtracts two places it read as 16 bits and then keeps 16 bits of the result
static inline u32 map_sub16(u32 a, u32 b) {
    if (!MAP_BIG) return a - b;
    const s32 v = (s32)(s16)a - (s32)(s16)b;
    return (u32)(v > 32767 ? 32767 : v < -32767 ? -32767 : v);
}

// a camera's place (three 16-bit numbers at a) as the game has just stored it: on a big map the camera can stand past
// the edge, where the number stops at -32768, which the game then cannot negate; one more keeps the ground in view
static inline void map_eye(u32 a) {
    if (!MAP_BIG) return;
    for (u32 k = 0; k < 6; k += 2)
        if (mem_read16(a + k) == 0x8000u) mem_write16(a + k, 0x8001u);
}
