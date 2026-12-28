// view_test.cpp - test harness: the cases on which the routines of view_*.cpp are compared with the game's own
// (routine_test.h). Each draws at random where a camera is, how it looks and what part of the screen it has.
#include "game_records.h"
#include "region.h"
#include "routine_test.h"
#include "teams.h"
#include "view_frame.h"
#include <cmath>

namespace {

constexpr s32 WHOLE_16_MIN = -32768, WHOLE_16_MAX = 32767;
constexpr double ROUND = 6.283185307179586;
constexpr u32 FULL_TURN = 4096;
const u32 SCREEN_WIDE = ra(0x80046B2Cu), SCREEN_HIGH = ra(0x80046B2Eu);
const u32 LOWEST_GROUND = ra(0x800BB3E8u), HIGHEST_GROUND = ra(0x800BB3ECu);
const u32 LEAST_X = ra(0x800BE008u), LEAST_Z = ra(0x800BE010u), END_X = ra(0x800BE01Cu), END_Z = ra(0x800BE024u);

u32 any_16(RoutineCase& test) { return (u32)test.random_between(WHOLE_16_MIN, WHOLE_16_MAX); }

void screen_of_any_size(RoutineCase& test) {
    if (test.chance(50)) return;
    test.set16(SCREEN_WIDE, 1 + test.random(640));
    test.set16(SCREEN_HIGH, 1 + test.random(480));
}

void any_camera(RoutineCase& test) {
    const u32 of = view_link::camera(view_link_at(0));
    if (!of) return test.skip();
    for (u32 axis = 0; axis < 3; axis++) {
        test.set16(of + camera::POSITION + axis * 2, test.chance(5) ? (u32)WHOLE_16_MIN : any_16(test));
        test.set16(camera::angles.at(of, axis), test.chance(20) ? test.random(5) * (FULL_TURN / 4) : any_16(test));
    }
    screen_of_any_size(test);
    test.argument(0, of);
}

// Often on the screen, sometimes over one of its edges or past them
void any_part_of_screen(RoutineCase& test) {
    const u32 part = view_link::picture(view_link_at(0));
    if (!part) return test.skip();
    const auto set = [&](const auto& field, u32 value) { test.set16(field.at(part), value); };
    const auto place = [&] { return (u32)(test.chance(5) ? (s32)any_16(test) : test.random_between(-200, 700)); };
    const auto size = [&] { return (u32)(test.chance(5) ? (s32)any_16(test) : test.random_between(0, 700)); };
    set(view_picture::left, place());
    set(view_picture::top, place());
    set(view_picture::wide, size());
    set(view_picture::high, size());
    set(view_picture::angle_across, test.chance(10) ? any_16(test) : test.random(2048));
    set(view_picture::angle_down, test.chance(10) ? any_16(test) : test.random(2048));
    test.set32(view_picture::distance.at(part), test.random(65536));
    test.set32(view_picture::flags.at(part), test.chance(70) ? 0 : test.random(4));
    screen_of_any_size(test);
    test.argument(0, part);
}

void set_side(RoutineCase& test, u32 which, s32 x, s32 y, s32 z) {
    const u32 side = view_ours::SIDES_OF_VIEW + which * view_side::SIZE;
    test.set16(view_side::x.at(side), (u32)x);
    test.set16(view_side::y.at(side), (u32)y);
    test.set32(view_side::z.at(side), (u32)z & 0xFFFF);
}

s32 whole(double part_of_one) { return (s32)std::lround(part_of_one * view_ours::ONE); }

// The sides of a camera that sees as wide as this, in parts of a round
void any_sides(RoutineCase& test) {
    if (test.chance(10)) {
        for (u32 which = 0; which < view_ours::SIDES_THAT_COUNT; which++) set_side(test, which, (s32)any_16(test), (s32)any_16(test), (s32)any_16(test));
        return;
    }
    const double across = (0.02 + test.random(200) / 1000.0) / 2 * ROUND, down = (0.02 + test.random(200) / 1000.0) / 2 * ROUND;
    set_side(test, view_ours::LEFT, whole(cos(across)), 0, whole(sin(across)));
    set_side(test, view_ours::RIGHT, -whole(cos(across)), 0, whole(sin(across)));
    set_side(test, view_ours::TOP, 0, -whole(cos(down)), whole(sin(down)));
    set_side(test, view_ours::BOTTOM, 0, whole(cos(down)), whole(sin(down)));
}

// A camera somewhere over the map or round it, that looks anywhere
void any_look(RoutineCase& test) {
    const double around = test.random(FULL_TURN) * ROUND / FULL_TURN;
    const double tilt = (test.chance(80) ? test.random_between(-300, 1000) : (s32)test.random(FULL_TURN)) * ROUND / FULL_TURN;
    const double eye[3] = {(double)test.random_between(-24000, 24000), (double)-test.random_between(-2000, 16000), (double)test.random_between(-24000, 24000)};
    const double turn[9] = {cos(around), 0, -sin(around),
                            sin(tilt) * sin(around), cos(tilt), sin(tilt) * cos(around),
                            cos(tilt) * sin(around), -sin(tilt), cos(tilt) * cos(around)};
    for (u32 row = 0; row < 3; row++) {
        double moved = 0;
        for (u32 column = 0; column < 3; column++) {
            const u32 number = row * 3 + column;
            test.set16(matrix::turn.at(view_ours::WORLD_TO_CAMERA, number), (u32)whole(turn[number]));
            moved -= turn[number] * eye[column];
        }
        test.set32(matrix::move.at(view_ours::WORLD_TO_CAMERA, row), (u32)(s32)moved);
    }
}

void any_view_of_map(RoutineCase& test) {
    any_look(test);
    any_sides(test);
    for (u32 changed = test.random(12); changed; changed--) {
        const u32 block = test.random(MAP_BW * MAP_BH);
        const s32 lowest = test.random_between(-3000, 3000);
        test.set16(mem_read32(LOWEST_GROUND) + block * 2, (u32)lowest);
        test.set16(mem_read32(HIGHEST_GROUND) + block * 2, (u32)(lowest - test.random_between(-500, 4000)));
    }
    if (test.chance(30)) {                       // only a part of the map is played on
        test.set16(LEAST_X, (u32)test.random_between(-16384, 0));
        test.set16(LEAST_Z, (u32)test.random_between(-16384, 0));
        test.set16(END_X, (u32)test.random_between(0, 16384));
        test.set16(END_Z, (u32)test.random_between(0, 16384));
    }
    test.argument(0, test.random(2));
}

void any_ball(RoutineCase& test) {
    any_sides(test);
    const u32 middle = view_link::camera(view_link_at(0)) + camera::POSITION;
    const bool is_near_edge = test.chance(50);        // so that some balls just touch a side
    for (u32 axis = 0; axis < 3; axis++) test.set16(middle + axis * 2, is_near_edge ? (u32)test.random_between(-20, 20) : any_16(test));
    test.argument(0, middle);
    test.argument(1, test.chance(20) ? 0 : test.random(is_near_edge ? 20 : 6000));
}

const RoutineTests tests(OURS_VIEW, {
    {"set_matrices", ra(0x800A1CDCu), NO_ANSWER, any_camera, LEAVES_CAMERA},
    {"set_picture", ra(0x800ACE5Cu), NO_ANSWER, any_part_of_screen, LEAVES_CAMERA},
    {"cut_to_screen", ra(0x800ACD2Cu), NO_ANSWER, any_part_of_screen},
    {"set_sides", ra(0x800ACF08u), NO_ANSWER, any_part_of_screen},
    {"ball_outside", ra(0x800B17E8u), ANSWERS, any_ball},
    {"find_blocks_in_view", ra(0x800A75ECu), NO_ANSWER, any_view_of_map},
});

}  // namespace
