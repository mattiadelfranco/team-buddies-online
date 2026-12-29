// wide_picture.cpp - see wide_picture.h. Whole numbers only: every PC of an online battle must leave out the same things.
#include "wide_picture.h"
#include "view_frame.h"

namespace wide_picture {

bool is_on = false;
s32 share = WHOLE * 3 / 4;

namespace {

u32 root_of(u64 v) {
    u64 r = 0, b = 1ull << 62;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return (u32)r;
}

// A side is kept as the direction across it, whose length is added to that of a thing's radius: it keeps it when it turns
void open(view_ours::Side which) {
    const u32 side = view_ours::SIDES_OF_VIEW + which * view_side::SIZE;
    const s64 x = view_side::x(side), z = (s16)view_side::z(side), opened_x = narrowed(x);
    const s64 length = root_of((u64)(x * x + z * z)), opened_length = root_of((u64)(opened_x * opened_x + z * z));
    if (!opened_length) return;
    view_side::x.set(side, (s16)(opened_x * length / opened_length));
    view_side::z.set(side, (u16)(z * length / opened_length));
}

}  // namespace

void open_sides() {
    if (!is_on || share >= WHOLE) return;
    open(view_ours::LEFT);
    open(view_ours::RIGHT);
}

}  // namespace wide_picture

// ---------------------------------------------------------------- still called by the game's own code (recomp/region_pal.inc)
void rt_hook_frustum_planes(CPU*) { wide_picture::open_sides(); }                                // after ENG 800ACF08
