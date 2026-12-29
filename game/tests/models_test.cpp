// models_test.cpp - test harness: the cases on which the routines of models_*.cpp and ground_animations.cpp are compared with
// the game's own (routine_test.h). Not here: what reads a file (read_moves, read_model). Its file is no longer in memory
// when the cases run; every battle reads all of its own, which tools/same_run.py compares.
#include "game/battle/map/ground.h"
#include "game/battle/models/models.h"
#include "game/battle/physics/physics.h"
#include "routine_test.h"

using namespace models;

namespace {

const u32 FREE_MEMORY = PORT_RAM + 0x7A000;       // nothing uses it (0x6000 bytes)
const u32 AN_ANIMATION = FREE_MEMORY, ITS_ROW = FREE_MEMORY + 0x100, A_PICTURE = FREE_MEMORY + 0x200;
const u32 ITS_COLOURS = FREE_MEMORY + 0x300, A_PLACE = FREE_MEMORY + 0x400, SOME_MOVING = FREE_MEMORY + 0x1000;
const u32 MOVING_SQUARES = ra(0x800BB400u), MOVING_COUNT = ra(0x800BB404u);
constexpr u32 MOST_MOVING = 40;

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    static_assert(sizeof(T) != 1, "only two bytes or four can be set");
    if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}

void nothing(RoutineCase&) {}

void how_many(RoutineCase& test) { test.argument(0, test.random(40)); }

// A level makes as many as it has room for, so there is always one that is free
void some_free(RoutineCase& test) {
    test.set32(ra(0x800BCB44u), FREE_MEMORY);
    happens_first(test, ra(0x80096C94u), {1 + test.random(16)});
}

// One that is in use, so that it can be given back
void a_gait(RoutineCase& test) {
    std::vector<u32> gaits;
    for (u32 number = 0; number < mem_read32(UNIT_TYPE_COUNT); number++) {
        const u32 type = unit_type_of(number), moves = type ? unit_type::moves(type) : 0;
        if (!moves) continue;
        for (u32 sort = 0; sort < moveset::GAIT_SORTS; sort++)
            for (u32 one = moveset::gaits(moves, sort); one; one = gait::next(one)) gaits.push_back(one);
    }
    if (gaits.empty()) test.skip();
    else test.argument(0, test.pick(gaits));
}

void after_loading(RoutineCase& test) {
    if (test.chance(30)) test.set32(FIRST_UNIT_POSES, test.pick({0u, ~0u, 1u, 300u}));
}

void order_and_unit(RoutineCase& test) {
    std::vector<u32> units;
    for (u32 number = 0; number < MAP_NS; number++)
        physics::for_each_in(physics::sector_numbered(number), 1u << KIND_UNIT, [&](u32 one) { units.push_back(one); });
    if (units.empty()) return test.skip();
    test.argument(0, test.chance(30) ? test.pick({253u, 267u}) : test.random(300));
    test.argument(1, test.pick(units));
}

void picture_and_colours(RoutineCase& test) {
    test.argument(0, A_PLACE);
    test.argument(1, test.chance(15) ? 0 : A_PICTURE);
    test.argument(2, test.chance(15) ? 0 : ITS_COLOURS);
    set(test, named_picture::flags, A_PICTURE, test.random(4) | test.random(256) << 2);
    set(test, named_picture::page, A_PICTURE, test.random(0x10000));
    set(test, named_picture::x, A_PICTURE, test.random(1024));
    test.set16(named_picture::y.at(A_PICTURE), test.random(256));   // the byte after it is not looked at
    for (u32 at = 0; at < 32; at += 4) test.set32(ITS_COLOURS + at, test.random(0x10000) | test.random(0x10000) << 16);
}

// Some made-up squares that move, not all of them where the animation is
void moving_squares(RoutineCase& test, u32 count) {
    test.set32(MOVING_SQUARES, SOME_MOVING);
    test.set32(MOVING_COUNT, count);
    for (u32 i = 0; i < count; i++) {
        const u32 one = SOME_MOVING + i * moving_square::SIZE;
        set(test, moving_square::square, one, test.random(MAP_H) * MAP_W + test.random(MAP_W));
        set(test, moving_square::now, one, test.random(0x10000));
        set(test, moving_square::frames, one, test.random(20));
        set(test, moving_square::first_frame, one, test.random(5000));
    }
}

void row_and_animation(RoutineCase& test) {
    moving_squares(test, 1 + test.random(MOST_MOVING));
    const u32 wide = 1 + test.random(4), deep = 1 + test.random(4);
    test.argument(0, AN_ANIMATION);
    test.argument(1, ITS_ROW);
    set(test, ground_animation::is_back, AN_ANIMATION, 0);
    set(test, ground_animation::square_count, AN_ANIMATION, 0);
    set(test, ground_animation_row::left, ITS_ROW, test.random(MAP_W - wide));
    set(test, ground_animation_row::bottom, ITS_ROW, test.random(MAP_H - deep));
    set(test, ground_animation_row::wide, ITS_ROW, wide);
    set(test, ground_animation_row::deep, ITS_ROW, deep);
    for (u32 i = 0; i < 4; i++) test.set32(ground_animation_row::pictures.at(ITS_ROW, i), test.random(12));
}

void animation_to_start(RoutineCase& test) {
    moving_squares(test, MOST_MOVING);
    const u32 count = test.random(ground_animation::MOST_SQUARES + 1);
    test.argument(0, AN_ANIMATION);
    set(test, ground_animation::is_back, AN_ANIMATION, test.random(2));
    set(test, ground_animation::square_count, AN_ANIMATION, count);
    for (u32 i = 0; i < count; i++) {
        test.set32(ground_animation::moving.at(AN_ANIMATION, i), SOME_MOVING + i * moving_square::SIZE);
        test.set32(ground_animation::first_picture.at(AN_ANIMATION, i), test.random(5000));
    }
    for (u32 i = 0; i < 4; i++) test.set16(ground_animation::pictures.at(AN_ANIMATION, i), test.random(12));
}

const RoutineTests tests(OURS_MODELS, {
    {"forget_lists", ra(0x80096754u), NO_ANSWER, nothing},
    {"lay_out_lists", ra(0x800960B4u), ANSWERS, nothing},
    {"make_room", ra(0x800960ECu), ANSWERS, nothing},
    {"new_clip", ra(0x800961D4u), ANSWERS, nothing},
    {"new_gait", ra(0x8009623Cu), ANSWERS, nothing},
    {"free_gait", ra(0x80096284u), NO_ANSWER, a_gait},
    {"finish_moves", ra(0x800962ACu), NO_ANSWER, after_loading},
    {"show_order", ra(0x80096638u), NO_ANSWER, order_and_unit},
    {"set_picture_place", ra(0x8009F4ECu), NO_ANSWER, picture_and_colours},
    {"forget_animations", ra(0x80096D00u), NO_ANSWER, nothing},
    {"lay_out_animations", ra(0x80096C94u), NO_ANSWER, how_many},
    {"make_room_for_animations", ra(0x80096BE8u), ANSWERS, how_many},
    {"new_animation", ra(0x80096AC8u), ANSWERS, some_free},
    {"empty_animation", ra(0x8009679Cu), ANSWERS, animation_to_start},
    {"read_animation", ra(0x800967D4u), NO_ANSWER, row_and_animation},
    {"start_animation", ra(0x800969E8u), ANSWERS, animation_to_start},
});

} // namespace
