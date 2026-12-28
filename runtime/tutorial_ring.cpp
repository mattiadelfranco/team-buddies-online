// tutorial_ring.cpp - the rewrite's tutorial family: what a text is about is shown by a bright ring that glides there while the
// rest of the screen goes dark.
#include "tutorial.h"

namespace tutorial {
namespace {

const u32 ROUTINE_DRAW_RING = ra(0x8008AD78u);       // (inner radius, outer, the colour at each, layer, how it mixes, x, y)
const u32 SCREEN_WIDTH = 0x1F8003F4u, SCREEN_HEIGHT = 0x1F8003F6u;
const u32 VIEW_MATRIX = 0x1F800384u;                 // the camera's, as the console's coprocessor takes it

enum RingAt : u32 {                                  // lesson::ring_at
    NOWHERE,                                         // it fades away
    LOWER_RIGHT, LOWER_LEFT, UPPER_LEFT, TOP_RIGHT,
    BASE,                                            // of the player's team; the Buddy when there is none
    LEFT_SIDE, UPPER_RIGHT
};
constexpr s32 DARK = 255, USUAL_SIZE = 70;

struct Ring { s32 x, y, size, darkness; };

struct OnScreen { s32 x, y; };
OnScreen seen_at(u32 place) {
    constexpr u32 MATRIX_WORDS = 8, SEE_ONE_POINT = 0x0180001, LAST_POINT_SEEN = 14;
    for (u32 i = 0; i < MATRIX_WORDS; i++) gte_write_ctrl(i, mem_read32(VIEW_MATRIX + i * 4));
    gte_write_data(0, position::first_half(place));
    gte_write_data(1, position::second_half(place));
    gte_command(SEE_ONE_POINT);
    const u32 point = gte_read_data(LAST_POINT_SEEN);
    return {(s32)(point & 0xFFFF), (s32)(point >> 16)};
}

Ring round_base(u32 buddy) {
    constexpr s32 SIZE_OF_BASE = 200, SIZE_OF_BUDDY = 50;
    const u32 base = pad::base_thing(pad_of(buddy));
    const OnScreen at = seen_at((base ? base : buddy) + thing::BODY + body::POSITION);
    return {at.x, at.y, base ? SIZE_OF_BASE : SIZE_OF_BUDDY, DARK};
}

// Where it is going, as pictures are drawn in the two resolutions of the console: 640 across, 256 down
Ring wanted_ring(u32 buddy) {
    const s32 width = (s16)mem_read16(SCREEN_WIDTH), height = (s16)mem_read16(SCREEN_HEIGHT);
    const s32 x = lesson::ring_x(LESSON), y = lesson::ring_y(LESSON);
    switch (lesson::ring_at(LESSON)) {
        case NOWHERE: return {x, y, USUAL_SIZE, 0};
        case LOWER_RIGHT: return {560, height - 20, USUAL_SIZE, DARK};
        case LOWER_LEFT: return {70, height - 20, USUAL_SIZE, DARK};
        case UPPER_LEFT: return {114, 57, 84, DARK};
        case TOP_RIGHT: return {570, 20, 50, DARK};
        case BASE: return round_base(buddy);
        case LEFT_SIDE: return {25, 115, 100, DARK};
        case UPPER_RIGHT: return {width - 48, 72, 40, DARK};
        default: return {x, y, USUAL_SIZE, DARK};
    }
}

// Each step it goes half the way
void glide_to(const Ring& wanted) {
    const auto go = [](const Field<s32>& field, s32 to) { field.set(LESSON, (field(LESSON) + to) >> 1); };
    go(lesson::ring_x, wanted.x);
    go(lesson::ring_y, wanted.y);
    go(lesson::ring_size, wanted.size);
    go(lesson::darkness, wanted.darkness);
}

u32 grey(s32 level) { return (u32)(level | level << 8 | level << 16); }

void draw(CPU* c, s32 inner, s32 outer, u32 inner_colour, u32 outer_colour) {
    constexpr u32 LAYER = 0, SUBTRACTS = 2;
    call_with(c, ROUTINE_DRAW_RING, {(u32)inner, (u32)outer, inner_colour, outer_colour, LAYER, SUBTRACTS,
                                     (u32)lesson::ring_x(LESSON), (u32)lesson::ring_y(LESSON)});
}

}  // namespace

// The dark is what is taken away from the picture: little inside the rim, much from there to beyond the screen's corners
void draw_ring(CPU* c, u32 buddy) {
    constexpr s32 RIM = 30, NEAR = 300, FAR = 550, BEYOND = 800;
    constexpr s32 AT_RIM = 16, ALL_AROUND = 176;     // of 256
    if (lesson::ring_at(LESSON) == NOWHERE && lesson::darkness(LESSON) == 0) return;
    glide_to(wanted_ring(buddy));
    const s32 darkness = lesson::darkness(LESSON), size = lesson::ring_size(LESSON);
    const u32 dark = grey(darkness * ALL_AROUND >> 8);
    draw(c, size, size + RIM, grey(darkness * AT_RIM >> 8), dark);
    draw(c, NEAR, size + RIM, dark, dark);
    draw(c, NEAR, FAR, dark, dark);
    draw(c, BEYOND, FAR, dark, dark);
}

}  // namespace tutorial
