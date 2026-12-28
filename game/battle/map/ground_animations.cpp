// ground_animations.cpp - the rewrite, family OURS_MODELS: the animations of the ground. A rule of a level's
// script starts one (mode_rules.cpp), and its squares go from their picture to another, one frame at a time
// (step_moving_squares, ground_moving.cpp). Started again they go back.
#include "ground.h"
#include "game/battle/memory/lists.h"
#include <cstdlib>

namespace terrain {
namespace {

const u32 LIST = ra(0x800BCB2Cu), RECORDS = ra(0x800BCB44u);   // game_list; -> the first
const u32 MOVING_SQUARES = ra(0x800BB400u), MOVING_COUNT = ra(0x800BB404u);   // -> the first; how many there are

const u32 ROUTINE_TAKE_MEMORY = ra(0x8003D44Cu);   // (bytes, which end of it, a name) -> memory until the battle ends
const u32 ROUTINE_FORGET_ROWS = ra(0x80074834u);   // (a list): it has no rows yet

void make_empty(u32 one) {
    ground_animation::is_back.set(one, 0);
    ground_animation::square_count.set(one, 0);
}

Cell cell_numbered(u32 number) { return {(s32)(number % MAP_W), (s32)(number / MAP_W)}; }

// The moving square with that number, or else the one nearest to it. 0: the level has none
u32 moving_square_at(u32 number) {
    const Cell wanted = cell_numbered(number);
    u32 nearest = 0, least = ~0u;
    for (u32 i = 0; i < mem_read32(MOVING_COUNT); i++) {
        const u32 one = mem_read32(MOVING_SQUARES) + i * moving_square::SIZE;
        const Cell its_cell = cell_numbered(moving_square::square(one));
        const s32 columns = wanted.column - its_cell.column, rows = wanted.row - its_cell.row;
        const u32 distance = (u32)(columns * columns + rows * rows);
        if (distance >= least) continue;
        least = distance;
        nearest = one;
    }
    return nearest;
}

// Its squares go from one picture to another. -> which way it goes the next time (is_back)
u32 start(u32 one) {
    using ground_animation::pictures;
    const u32 way = ground_animation::is_back(one) ? 2 : 0;
    const s32 from = pictures(one, way), to = pictures(one, way + 1);
    const u32 begins = (from < to ? 0 : moving_square::BACKWARDS) | (u32)from << 8;
    for (u32 i = 0; i < ground_animation::square_count(one); i++) {
        const u32 moving = ground_animation::moving(one, i);
        constexpr u32 NEITHER_FRAME_NOR_WAY = 0x80FF;
        moving_square::now.set(moving, (u16)((moving_square::now(moving) & NEITHER_FRAME_NOR_WAY) | begins));
        moving_square::frames.set(moving, (u16)(abs(from - to) + 1));
        moving_square::first_frame.set(moving, ground_animation::first_picture(one, i) + (u32)from);
    }
    const u32 next = ground_animation::is_back(one) ^ 1;
    ground_animation::is_back.set(one, (u16)next);
    return next;
}

} // namespace

// ENG 80096D00 (), as the game's code comes into memory
void forget_animations(CPU* c) { shots::call_game(c, ROUTINE_FORGET_ROWS, LIST); }

// ENG 80096C94 (how many)
void lay_out_animations(CPU* c) { lists::lay_out_list(LIST, c->r[4] & 0xFFFF); }

// ENG 80096BE8 (how many) -> 1: memory for them, how many they are in front of it
u32 make_room_for_animations(CPU* c) {
    constexpr u32 COUNT_BYTES = 8;
    const u32 count = c->r[4] & 0xFFFF;
    u32 first = 0;
    if (count) {
        const u32 memory = shots::call_game(c, ROUTINE_TAKE_MEMORY, count * ground_animation::SIZE + COUNT_BYTES);
        mem_write32(memory, count);
        first = memory + COUNT_BYTES;
        for (u32 i = 0; i < count; i++) make_empty(first + i * ground_animation::SIZE);
    }
    mem_write32(RECORDS, first);
    return 1;
}

// ENG 80096AC8 () -> one that was free
u32 new_animation(CPU*) {
    const u32 place = lists::take(LIST), one = mem_read32(RECORDS) + place * ground_animation::SIZE;
    ground_animation::place.set(one, (u16)place);
    return one;
}

// ENG 8009679C (an animation) -> it
u32 empty_animation(CPU* c) {
    make_empty(c->r[4]);
    return c->r[4];
}

// ENG 800967D4 (an animation, its row in the level's file): made, and started, so that it shows its first picture
void read_animation(CPU* c) {
    const u32 one = c->r[4], row = c->r[5];
    const u32 wide = ground_animation_row::wide(row), deep = ground_animation_row::deep(row);
    const u32 near = MAP_H - deep - ground_animation_row::bottom(row);
    ground_animation_row::bottom.set(row, near);     // from now on the file has it as the map does
    u32 count = ground_animation::square_count(one);
    for (u32 column = 0; column < wide; column++)
        for (u32 line = 0; line < deep; line++)
            ground_animation::square.set(one, count++, (near + line) * MAP_W + ground_animation_row::left(row) + column);
    ground_animation::square_count.set(one, count);

    for (u32 i = 0; i < 4; i++) ground_animation::pictures.set(one, i, (s16)ground_animation_row::pictures(row, i));
    for (u32 i = 0; i < count; i++) {
        const u32 moving = moving_square_at(ground_animation::square(one, i));
        ground_animation::moving.set(one, i, moving);
        ground_animation::first_picture.set(one, i, moving_square::first_frame(moving));
    }
    start(one);
}

// ENG 800969E8 (an animation) -> which way it goes the next time
u32 start_animation(CPU* c) { return start(c->r[4]); }

} // namespace terrain
