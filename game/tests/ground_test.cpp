// ground_test.cpp - test harness: the cases on which the routines of ground_*.cpp are compared with the game's own
// (routine_test.h). Each moves at random the corners of a few squares, and folds the squares, around a place on the map.
#include "game/battle/map/ground_load.h"
#include "routine_test.h"
#include "game/battle/buddies/units.h"
#include "game/battle/camera/view_frame.h"
#include <algorithm>

namespace {

using terrain::Cell, terrain::SQUARE;
constexpr s32 WHOLE_16_MIN = -32768, WHOLE_16_MAX = 32767;
u32 any_16(RoutineCase& test) { return (u32)test.random_between(WHOLE_16_MIN, WHOLE_16_MAX); }

// A place that nothing else of the case uses, where one is written or read
u32 room_for_place(RoutineCase& test, u32 which = 0) {
    const std::vector<u32> things = different_things(test, 1);
    return things.empty() ? 0 : things[0] + thing::POSITION + which * 8;
}

void set_place(RoutineCase& test, u32 at, const shots::Vector& place) {
    test.set16(at, (u32)place.x);
    test.set16(at + 2, (u32)place.y);
    test.set16(at + 4, (u32)place.z);
}

// Hills by chance over nine squares, with cliffs among them
Cell hills(RoutineCase& test) {
    const Cell middle = {test.random_between(0, (s32)MAP_W - 1), test.random_between(0, (s32)MAP_H - 1)};
    const s32 base = test.random_between(-2500, 300), rough = test.pick({0, 60, 300, 600, 1200, 2500});
    for (s32 row = std::max(middle.row - 1, 0); row <= std::min(middle.row + 2, (s32)MAP_H); row++)
        for (s32 column = std::max(middle.column - 1, 0); column <= std::min(middle.column + 2, (s32)MAP_W); column++) {
            const u32 one = terrain::corner({column, row});
            test.set16(ground_corner_point::height.at(one), (u32)(base + (test.chance(30) ? 0 : test.random_between(-rough, rough))));
            test.set16(ground_corner_point::flags.at(one), test.chance(70) ? 0 : test.random(4));
            if (row >= (s32)MAP_H || column >= (s32)MAP_W) continue;
            const u32 the_square = terrain::square({column, row});
            test.set16(ground_square::shape.at(the_square), any_16(test));
            test.set16(ground_square::upright.at(the_square, 0), test.chance(20) ? 0xFFFF : any_16(test));
        }
    return middle;
}

shots::Vector place_in(RoutineCase& test, Cell of) {
    const s32 x = of.column * SQUARE - (s32)MAP_HX, z = of.row * SQUARE - (s32)MAP_HZ;
    return {x + (s32)test.random(SQUARE), test.random_between(-3000, 400), z + (s32)test.random(SQUARE)};
}

void place_on_hills(RoutineCase& test) {
    const shots::Vector place = place_in(test, hills(test));
    test.argument(0, (u32)place.x);
    test.argument(1, (u32)place.z);
    test.argument(2, room_for_place(test));
}

void place_anywhere(RoutineCase& test) {
    const u32 at = room_for_place(test);
    if (test.skipped()) return;
    set_place(test, at, {(s32)any_16(test), 0, (s32)any_16(test)});
    test.argument(0, at);
}

void any_blocks(RoutineCase& test) {
    for (u32 i = 0; i < 4; i++) test.argument(i, test.chance(5) ? any_16(test) : test.random(MAP_BW + 1));
}

void part_in_use_by_chance(RoutineCase& test) {
    if (test.chance(60)) return;
    test.set16(view_ours::LEAST_X, (u32)test.random_between(-(s32)MAP_HX, 0));
    test.set16(view_ours::LEAST_Z, (u32)test.random_between(-(s32)MAP_HZ, 0));
    test.set16(view_ours::END_X, (u32)test.random_between(0, (s32)MAP_HX));
    test.set16(view_ours::END_Z, (u32)test.random_between(0, (s32)MAP_HZ));
}

void thing_and_angle(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 2);
    if (things.empty()) return;
    part_in_use_by_chance(test);
    const u32 the_body = things[0] + thing::BODY;
    if (test.chance(40)) test.set32(body::shape.at(the_body), test.random(5));
    if (test.chance(50)) set_place(test, things[0] + thing::POSITION, {(s32)any_16(test) / 2, 0, (s32)any_16(test) / 2});
    test.set16(thing::facing.at(things[0]), any_16(test));
    test.argument(0, things[0]);
    test.argument(1, things[1] + thing::POSITION);
    test.argument(2, any_16(test));
}

void part_of_level(RoutineCase& test) { test.argument(0, test.random(17) * 4); }

void place_and_distances(RoutineCase& test) {
    const u32 at = room_for_place(test);
    if (test.skipped()) return;
    set_place(test, at, place_in(test, {(s32)test.random(MAP_W), (s32)test.random(MAP_H)}));
    const auto squared = [&] { const u32 distance = test.random(12000); return distance * distance; };
    test.argument(0, thing::speed.at(at, 0) - thing::POSITION);
    test.argument(1, at);
    test.argument(2, test.chance(50) ? 0 : squared());
    test.argument(3, test.chance(30) ? 0 : squared());
}

void place_and_whether(RoutineCase& test) {
    const shots::Vector place = place_in(test, hills(test));
    test.argument(0, (u32)place.x);
    test.argument(1, (u32)place.z);
    test.argument(2, test.random(2));
}

void explosion(RoutineCase& test) {
    const Cell middle = hills(test);
    const u32 at = room_for_place(test);
    if (test.skipped()) return;
    shots::Vector place = place_in(test, middle);
    if (test.chance(70)) place.y = ground_corner_point::height(terrain::corner(middle)) + test.random_between(-300, 300);
    if (test.chance(10)) test.set32(setup::tutorial.at(ra(0x8004B394u)), 1);
    set_place(test, at, place);
    test.argument(0, at);
    test.argument(1, (u32)(test.chance(5) ? test.random_between(-2, 1) : test.random_between(100, 2500)));
    test.argument(2, test.chance(20) ? 0 : test.random(6000));
    test.argument(3, test.chance(20) ? 0 : (u32)test.random_between(-900, 900));
}

using terrain::MOVING_COUNT, terrain::MOVING_SQUARES;

void moving_squares(RoutineCase& test) {
    const u32 count = mem_read32(MOVING_COUNT);
    if (!count) return test.skip();
    for (u32 i = 0; i < count; i++) {
        const u32 one = mem_read32(MOVING_SQUARES) + i * moving_square::SIZE;
        test.set16(moving_square::mode.at(one), test.random(8));
        test.set16(moving_square::wait.at(one), test.random(256));
        test.set16(moving_square::step.at(one), test.pick({0u, 0x100u, 0x103u, 0x001u}));
        const u32 left = test.chance(50) ? 0 : test.random(moving_square::frames(one)) * moving_square::FRAME;
        test.set16(moving_square::now.at(one), left | (test.chance(40) ? moving_square::BACKWARDS : 0) | (test.chance(80) ? 0 : test.random(256)));
        const u32 the_square = mem_read32(terrain::SQUARES) + moving_square::square(one) * ground_square::SIZE;
        test.set16(ground_square::shape.at(the_square), test.chance(10) ? 0 : ground_square::MOVES | test.random(4));
    }
}

void pad_and_colour(RoutineCase& test) {
    const u32 count = mem_read32(MOVING_COUNT);
    const u32 the_pad = room_for_place(test);
    if (test.skipped() || !count) return test.skip();
    // where a moving square is, or next to it
    const u32 number = moving_square::square(mem_read32(MOVING_SQUARES) + test.random(count) * moving_square::SIZE);
    const s32 column = (s32)(number % MAP_W) - (s32)test.random(3), row = (s32)(number / MAP_W) - (s32)test.random(3);
    const u32 record = the_pad - thing::POSITION;
    test.set16(pad::x.at(record), (u32)(column * SQUARE - (s32)MAP_HX));
    test.set16(pad::z.at(record), (u32)(row * SQUARE - (s32)MAP_HZ));
    test.argument(0, record);
    test.argument(1, test.random(8));
}

void colour_and_place(RoutineCase& test) {
    const u32 at = room_for_place(test);
    if (test.skipped()) return;
    const u32 NEXT = ra(0x800C04C4u), FIRST_SCENERY = ra(0x800BB40Cu), SCENERY_COUNT = ra(0x800BE000u);
    const u32 next = test.random(10);
    const u32 one = mem_read32(FIRST_SCENERY) + (mem_read16(SCENERY_COUNT) + next) * scenery::SIZE;
    test.set32(NEXT, next);
    if (test.chance(50)) test.set32(scenery::flags.at(one), scenery::GRAVESTONE);
    test.argument(0, test.chance(30) ? ~0u : test.random(7));
    test.argument(1, at);
}

// ---------------------------------------------------------------- the loading
void some_hills(RoutineCase& test) {
    for (u32 i = 0; i < 6; i++) hills(test);
}

void blocks(RoutineCase& test) {
    some_hills(test);
    test.argument(0, mem_read32(terrain::HIGHEST_OF_BLOCKS));
    test.argument(1, mem_read32(terrain::LOWEST_OF_BLOCKS));
    test.argument(2, mem_read32(terrain::CORNERS));
}

void hills_in_colours(RoutineCase& test) {
    some_hills(test);
    for (u32 i = 0; i < 200; i++) {
        const u32 one = terrain::corner({test.random_between(0, (s32)MAP_W), test.random_between(0, (s32)MAP_H)});
        test.set16(ground_corner_point::colour.at(one, 0), test.random(0x10000));   // red and green
    }
    happens_first(test, ra(0x800B1AB4u), {});        // the console's geometry unit gets the level's lights, as while a level is loaded
}

// ---------------------------------------------------------------- angles
u32 any_angle(RoutineCase& test) { return test.chance(25) ? test.random(5) * 1024 : any_16(test); }

void angles_and_room(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    if (things.empty()) return;
    for (u32 i = 0; i < 3; i++) test.set16(things[0] + thing::ANGLES + i * 2, any_angle(test));
    test.argument(0, things[0] + thing::ANGLES);
    test.argument(1, thing::turned.at(things[0], 0));
}

void packed_bone(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    if (things.empty()) return;
    for (u32 i = 0; i < 2; i++) test.argument(i, any_16(test) << 16 | any_16(test));
    test.argument(2, things[0] + thing::ANGLES);
    test.argument(3, things[0] + thing::POSITION);
}

void matrix_and_shares(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    if (things.empty()) return;
    for (u32 i = 0; i < 9; i++) test.set16(thing::turned.at(things[0], i), test.chance(80) ? (u32)test.random_between(-4096, 4096) : any_16(test));
    for (u32 i = 0; i < 3; i++) test.set16(things[0] + thing::ANGLES + i * 2, any_16(test));
    test.argument(0, thing::turned.at(things[0], 0));
    test.argument(1, things[0] + thing::ANGLES);
}

void two_vectors(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    if (things.empty()) return;
    const bool long_ones = test.chance(20);
    const auto any = [&] { return long_ones ? (s32)any_16(test) : test.random_between(-4096, 4096); };
    set_place(test, things[0] + thing::POSITION, {any(), any(), any()});
    set_place(test, things[0] + thing::ANGLES, {any(), any(), any()});
    test.argument(0, things[0] + thing::POSITION);
    test.argument(1, things[0] + thing::ANGLES);
    test.argument(2, thing::speed.at(things[0], 0));
}

// step_lava is not among them: which blocks are in view is the port's own (view_blocks.cpp), and the game's routine finds none
// The first area with ways of its own, made up: few levels have any
void two_areas(RoutineCase& test) {
    const u32 MADE_UP_WAYS = PORT_RAM + 0x7A000, WAYS_OF_AREAS = ra(0x800C04D4u);   // nothing uses the first
    constexpr u32 MOST_WAYS = 6;
    const u32 from = test.random(area_ways::AREAS);
    test.set32(WAYS_OF_AREAS + from * 4, test.chance(90) ? MADE_UP_WAYS : 0);
    test.set16(area_ways::count.at(MADE_UP_WAYS), test.random(MOST_WAYS + 1));
    for (u32 i = 0; i < MOST_WAYS; i++) {
        const u32 way = MADE_UP_WAYS + area_ways::FIRST + i * area_ways::SIZE;
        test.set16(area_ways::to.at(way), test.random(area_ways::AREAS));
        test.set16(area_ways::through.at(way), test.random(area_ways::AREAS));
    }
    test.argument(0, from);
    test.argument(1, test.random(area_ways::AREAS));
}

const RoutineTests tests(OURS_GROUND, {
    {"direction_at", ra(0x800A9794u), NO_ANSWER, place_on_hills},
    {"is_too_steep", ra(0x800A9858u), ANSWERS, place_on_hills},
    {"kind_of_ground", ra(0x800AC6C4u), ANSWERS, place_anywhere},
    {"keep_on_map", ra(0x800ABE48u), NO_ANSWER, place_anywhere},
    {"set_part_in_use", ra(0x800AB26Cu), NO_ANSWER, any_blocks},
    {"place_beside", ra(0x800AB83Cu), NO_ANSWER, thing_and_angle},
    {"part_of_level_at", ra(0x800ABD04u), ANSWERS, part_of_level},
    {"nearest_scenery", ra(0x800ABD20u), ANSWERS, place_and_distances},
    {"keep_square", ra(0x800A79F4u), NO_ANSWER, place_and_whether},
    {"make_crater", ra(0x800AC1F0u), NO_ANSWER, explosion},
    {"step_moving_squares", ra(0x800A921Cu), NO_ANSWER, moving_squares},
    {"colour_pad", ra(0x800A7AB0u), NO_ANSWER, pad_and_colour},
    {"drop_gravestone", ra(0x800A7BA4u), NO_ANSWER, colour_and_place},
    {"measure_blocks", ra(0x800A7FBCu), NO_ANSWER, blocks},
    {"fold_squares", ra(0x800A96A0u), NO_ANSWER, some_hills},
    {"direct_squares", ra(0x800A74C0u), NO_ANSWER, some_hills},
    {"area_between", ra(0x800A8B6Cu), ANSWERS, two_areas},
    {"light_corners", ra(0x800A8BE0u), NO_ANSWER, hills_in_colours},
    {"matrix_of_angles", ra(0x800B1000u), ANSWERS, angles_and_room},
    {"matrix_of_angles_y_last", ra(0x800B1190u), ANSWERS, angles_and_room},
    {"matrix_of_angles_z_last", ra(0x800B0E84u), ANSWERS, angles_and_room},
    {"unpack_bone", ra(0x800B1778u), NO_ANSWER, packed_bone},
    {"stretch_matrix", ra(0x800B130Cu), NO_ANSWER, matrix_and_shares},
    {"take_away_along", ra(0x800B13D4u), NO_ANSWER, two_vectors},
});

}  // namespace
