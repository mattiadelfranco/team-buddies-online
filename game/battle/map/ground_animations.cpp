// ground_animations.cpp - the rewrite, family OURS_MODELS: the animations of the ground. A rule of a level's
// script starts one (mode_rules.cpp), and its squares go from their picture to another, one frame at a time
// (step_moving_squares, ground_moving.cpp). Started again they go back.
#include "game/battle/memory/battle_storage.h"
#include "ground.h"
#include "game/battle/memory/lists.h"
#include <cstdlib>

namespace terrain {
namespace {

const u32 LIST = ra(0x800BCB2Cu), RECORDS = ra(0x800BCB44u);   // game_list; -> the first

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

} // namespace

u32 start_animation(u32 one) {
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

void empty_animation(u32 one) {
    ground_animation::is_back.set(one, 0);
    ground_animation::square_count.set(one, 0);
}

void forget_animations() { lists::forget_rows_of(LIST); }

void lay_out_animations(u32 count) { lists::lay_out_list(LIST, count); }

void make_room_for_animations(u32 count) {
    constexpr u32 COUNT_BYTES = 8;                    // before the first: how many there are
    u32 first = 0;
    if (count) {
        const u32 memory = battle_storage::take(count * ground_animation::SIZE + COUNT_BYTES);
        mem_write32(memory, count);
        first = memory + COUNT_BYTES;
        for (u32 i = 0; i < count; i++) empty_animation(first + i * ground_animation::SIZE);
    }
    mem_write32(RECORDS, first);
}

u32 new_animation() {
    const u32 place = lists::take(LIST), one = mem_read32(RECORDS) + place * ground_animation::SIZE;
    ground_animation::place.set(one, (u16)place);
    return one;
}

void read_animation(u32 one, u32 row) {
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
    start_animation(one);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/models.inc)
void forget_animations(CPU*) { forget_animations(); }                                                       // ENG 80096D00
void lay_out_animations(CPU* c) { lay_out_animations(c->r[4] & 0xFFFF); }                                   // ENG 80096C94
u32 make_room_for_animations(CPU* c) { return make_room_for_animations(c->r[4] & 0xFFFF), 1; }              // ENG 80096BE8
u32 new_animation(CPU*) { return new_animation(); }                                                         // ENG 80096AC8
u32 empty_animation(CPU* c) { return empty_animation(c->r[4]), c->r[4]; }                                   // ENG 8009679C
void read_animation(CPU* c) { read_animation(c->r[4], c->r[5]); }                                           // ENG 800967D4
u32 start_animation(CPU* c) { return start_animation(c->r[4]); }                                            // ENG 800969E8

} // namespace terrain
