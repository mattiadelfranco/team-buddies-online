// big_pad_routines.h - a custom level's pads of 3 x 3 squares.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// the toys of the piles only a pad of 3 x 3 squares holds (big_pad.cpp): 13 words after LEVELS_COPY,
// then 3 words per team from + 0x40 on (big_pad_ai.cpp)
const u32 BIG_PAD_TOYS = PORT_RAM + 0x30000;

// a custom level's pads of 3 x 3 squares (big_pad.cpp); called from the recompiler's patches
REC_API bool big_pad();
REC_API u32 big_pad_width(u32 width);
REC_API u32 big_pad_more();
REC_API u32 big_pad_toy(u32 at);
REC_API void big_pad_toys();
REC_API void big_pad_fit();
REC_API u32 big_pad_item(u32 crate, u32 place);
REC_API void big_pad_tiles(CPU* c, u32 pad, u32 on);
REC_API u32 big_pad_tile(u32 tile, u32 first);
REC_API bool big_pad_put_down(u32 unit, s32 ahead, u32 at);
REC_API void big_pad_settle(u32 at, u32& rx, u32& rz);
REC_API u32 big_pad_reach(u32 crate, u32 axis);
REC_API bool big_pad_apart(u32 a, u32 b, u32 side);
REC_API bool big_pad_join(CPU* c, u32 crate);
