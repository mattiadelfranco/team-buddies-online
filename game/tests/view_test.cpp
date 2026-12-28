// view_test.cpp - test harness: the cases on which the routines of view_*.cpp are compared with the game's own
// (routine_test.h). Each draws at random where a camera is, how it looks and what part of the screen it has.
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "routine_test.h"
#include "game/battle/teams/teams.h"
#include "game/battle/camera/view_frame.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr s32 WHOLE_16_MIN = -32768, WHOLE_16_MAX = 32767;
constexpr double ROUND = 6.283185307179586;
constexpr u32 FULL_TURN = 4096;
const u32 SCREEN_WIDE = ra(0x80046B2Cu), SCREEN_HIGH = ra(0x80046B2Eu);
const u32 LOWEST_GROUND = ra(0x800BB3E8u), HIGHEST_GROUND = ra(0x800BB3ECu);
const u32 CORNERS = ra(0x800BB3E4u), SQUARES = ra(0x800BB3F4u);
using view_ours::LEAST_X, view_ours::LEAST_Z, view_ours::END_X, view_ours::END_Z;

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

void any_share_of_screen(RoutineCase& test) {
    any_part_of_screen(test);
    test.set32(setup::screens.at(MATCH_SETUP), test.random(4));
    test.argument(1, test.random(2));
    test.argument(2, test.random(4));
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

// ---------------------------------------------------------------- the camera and the ground
constexpr s32 SQUARE = 512;
// The two bytes after a place, which the game copies along and never reads: 0, as its place on the stack begins (recomp.cpp,
// clear_frame). Ours leaves them alone, so they begin as 0.
constexpr u32 AFTER_PLACE = 6;

// Every square near a place folded and as high at its corners as chance has it
void any_ground(RoutineCase& test, s32 x, s32 z) {
    const s32 NEAR = 5, roughness = test.pick({0, 200, 3000});
    const s32 column = (x + (s32)MAP_HX) / SQUARE, row = (z + (s32)MAP_HZ) / SQUARE;
    for (s32 i = row - NEAR; i <= row + NEAR; i++) {
        for (s32 k = column - NEAR; k <= column + NEAR; k++) {
            if (i < 0 || k < 0 || i > (s32)MAP_H || k > (s32)MAP_W) continue;
            test.set16(mem_read32(CORNERS) + (u32)(i * ((s32)MAP_W + 1) + k) * 8, (u32)test.random_between(-roughness, roughness));
            if (i < (s32)MAP_H && k < (s32)MAP_W) test.set16(mem_read32(SQUARES) + (u32)(i * (s32)MAP_W + k) * 16 + 10, test.random(4));
        }
    }
}

s32 anywhere(RoutineCase& test) {
    const s32 edge = (s32)MAP_HX - 1;
    return test.chance(10) ? test.random_between(-edge, edge) / SQUARE * SQUARE : test.random_between(-edge, edge);
}

void set_place(RoutineCase& test, u32 at, s32 x, s32 y, s32 z) {
    test.set16(position::x.at(at), (u32)x);
    test.set16(position::y.at(at), (u32)y);
    test.set16(position::z.at(at), (u32)z);
}

u32 camera_of_test() { return view_link::camera(view_link_at(0)); }

void any_place(RoutineCase& test) {
    const u32 at = camera_of_test() + camera::POSITION;
    const s32 x = anywhere(test), z = anywhere(test);
    any_ground(test, x, z);
    const s32 y = test.chance(20) ? test.random_between(-1, 1) : test.random_between(-1500, 1500);   // just at even ground
    set_place(test, at, x, y, z);
    test.argument(0, at);
    test.argument(1, test.random(4));
}

void place_on_map_or_not(RoutineCase& test) {
    const u32 at = camera_of_test() + camera::POSITION;
    const s32 edges[] = {-(s32)MAP_HX - 1, -(s32)MAP_HX, -(s32)MAP_HX + 1, (s32)MAP_HX - 1, (s32)MAP_HX, 0};
    const auto number = [&] { return test.chance(50) ? edges[test.random(6)] : (s32)any_16(test); };
    set_place(test, at, number(), 0, number());
    test.argument(0, at);
}

void two_places(RoutineCase& test) {
    const u32 from = camera_of_test() + camera::POSITION, to = camera_of_test() + camera::FOCUS;
    const s32 x = anywhere(test), z = anywhere(test);
    const s32 far = test.chance(20) ? 12000 : 3000;
    const auto near_by = [&](s32 number) {
        if (test.chance(10)) return number;
        const s32 other = number + test.random_between(-far, far);
        const s32 ends = test.chance(20) ? other / SQUARE * SQUARE : other;       // right at a border
        return std::max(-(s32)MAP_HX + 1, std::min((s32)MAP_HX - 1, ends));
    };
    any_ground(test, x, z);
    set_place(test, from, x, test.random_between(-6000, 500), z);
    set_place(test, to, near_by(x), test.random_between(-4000, 500), near_by(z));
    test.argument(0, from);
    test.argument(1, to);
}

u32 any_follower(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    if (test.skipped()) return 0;
    const u32 one = things[0];
    const s32 x = anywhere(test), z = anywhere(test), y = test.random_between(-2000, 1000);
    any_ground(test, x, z);
    set_place(test, one + thing::POSITION, x, y, z);
    set_place(test, one + thing::BODY + body::POSITION, x + test.random_between(-200, 200), y - 100, z + test.random_between(-200, 200));
    test.set16(one + thing::ANGLES, any_16(test));
    test.set16(thing::facing.at(one), test.chance(80) ? test.random(FULL_TURN) : any_16(test));
    return one;
}

void any_numbers_of_camera(RoutineCase& test, u32 of) {
    for (const Field<s32>& number : {camera::back, camera::up, camera::back_wanted, camera::up_wanted}) test.set32(number.at(of), (u32)test.random_between(-20000, 5000));
    for (const u32 turn : {camera::turn.at(of), camera::turn_wanted.at(of)}) test.set32(turn, test.random(FULL_TURN));
    if (test.chance(20)) {
        test.set32(camera::back_wanted.at(of), (u32)camera::back(of));
        test.set32(camera::turn_wanted.at(of), test.random(8) * SQUARE);
        test.set32(camera::turn.at(of), test.random(8) * SQUARE);
    }
    test.set32(camera::tilt_wanted.at(of), test.random(FULL_TURN));
    test.set32(camera::speed.at(of), test.random(4097));
    test.set32(camera::turn_speed.at(of), test.random(4097));
    test.set32(camera::angle.at(of), test.random(camera::VIEWS));
    test.set32(camera::flags.at(of), test.random(4));
    test.set16(camera::about_x.at(of), (u32)test.random_between(-20000, 20000));
    test.set16(camera::about_z.at(of), (u32)test.random_between(-20000, 20000));
    test.set16(camera::shaking_steps.at(of), test.chance(50) ? 0 : 1 + test.random(20));
    test.set16(camera::shaking.at(of), test.chance(10) ? 0 : (u32)test.random_between(-300, 300));
    set_place(test, of + camera::POSITION, anywhere(test), test.random_between(-9000, 0), anywhere(test));
    set_place(test, of + camera::FOCUS, anywhere(test), test.random_between(-2000, 1000), anywhere(test));
    test.set16(of + camera::FOCUS + AFTER_PLACE, 0);
}

void any_step_of_camera(RoutineCase& test) {
    const u32 of = camera_of_test(), PAD = ra(0x8004A904u);
    const u32 followed = any_follower(test);
    if (test.skipped()) return;
    any_numbers_of_camera(test, of);
    const u32 mode = test.random(12);
    test.set32(camera::mode.at(of), mode);
    test.set32(camera::place.at(of), followed + thing::POSITION);
    test.set16(followed + thing::POSITION + AFTER_PLACE, 0);
    test.set32(PAD, test.random(65536));
    if (test.chance(30)) {                       // only a part of the map is played on
        test.set16(LEAST_X, (u32)test.random_between(-16384, 0));
        test.set16(LEAST_Z, (u32)test.random_between(-16384, 0));
        test.set16(END_X, (u32)test.random_between(0, 16384));
        test.set16(END_Z, (u32)test.random_between(0, 16384));
    }
    test.argument(0, of);
    test.argument(1, mode != camera::LOOKS_AT_FACE && test.chance(20) ? 0 : followed);
}

void any_look_at_face(RoutineCase& test) {
    const u32 of = camera_of_test();
    const u32 followed = any_follower(test);
    if (test.skipped()) return;
    any_numbers_of_camera(test, of);
    if (test.chance(20)) test.set32(camera::up_wanted.at(of), (u32)(-5120 + test.random_between(-1, 1)));   // as high as it goes
    const u32 middle = followed + thing::BODY + body::POSITION;
    if (test.chance(50)) set_place(test, of + camera::POSITION, position::x(middle), test.random_between(-6000, 0), position::z(middle));
    test.argument(0, of);
    test.argument(1, of + camera::FOCUS);
    test.argument(2, followed);
}

void any_mode(RoutineCase& test) {
    const u32 of = camera_of_test();
    any_numbers_of_camera(test, of);
    test.set32(camera::mode.at(of), test.random(12));
    test.argument(0, of);
    test.argument(1, test.random(12));
}

// ---------------------------------------------------------------- the pad and the whole view
const u32 ROUTINE_KEEP_TO_LESSON = ra(0x8011ABACu);
const u32 BUTTONS_OF_LESSON = ra(0x8011E3D4u), LESSON_LETS_WALK = ra(0x8011E3D8u);

bool is_tutorial_loaded() { return rec_lookup(ROUTINE_KEEP_TO_LESSON) != nullptr; }

void set_bytes(RoutineCase& test, const Field<u8>& first, u32 of, u32 one, u32 next) { test.set16(first.at(of), one | next << 8); }

u32 view_of_test() { return view_link::view(view_link_at(0)); }

// Whom the view follows: mostly the unit of its player, else another thing of the battle or no one
u32 any_followed(RoutineCase& test, u32 of) {
    if (test.chance(10)) {
        test.set32(view::unit.at(of), 0);
        return 0;
    }
    const u32 of_player = view::unit(of);
    const std::vector<u32> others = different_things(test, 1);
    if (test.skipped()) return 0;
    const u32 followed = of_player && test.chance(80) ? of_player : others[0];
    test.set32(view::unit.at(of), followed);
    return followed;
}

void any_motors(RoutineCase& test, u32 of, u32 followed) {
    const u32 VIBRATION = ra(0x8004A9C4u) + 28, CONTROLLERS = ra(0x8004A904u);
    const u32 pad = CONTROLLERS + view::pad(of) * controller::SIZE;
    test.set32(VIBRATION + view::player(of) * sizeof(u32), test.chance(80) ? 1 : test.random(3));
    const auto left = [&] { return test.chance(10) ? (u32)test.random_between(-3, 0) : test.chance(50) ? test.random(8) : test.random(256); };
    test.set32(controller::small_motor_steps.at(pad), left());
    test.set32(controller::big_motor_force.at(pad), left());
    set_bytes(test, controller::small_motor, pad, test.random(2), test.random(256));
    if (!followed) return;
    const auto asked = [&] { return test.chance(40) ? 0 : test.chance(50) ? test.random(8) : test.random(256); };
    set_bytes(test, unit::rumble, followed, asked(), asked());
}

void any_motors_of_view(RoutineCase& test) {
    const u32 of = view_of_test();
    const u32 followed = any_followed(test, of);
    any_motors(test, of, followed);
    test.argument(0, of);
}

void any_lesson(RoutineCase& test) {
    test.set16(BUTTONS_OF_LESSON, test.random(65536));
    test.set32(LESSON_LETS_WALK, test.random(2));
}

void any_controller(RoutineCase& test) {
    const u32 of = view_of_test(), pad = ra(0x8004A904u) + view::pad(of) * controller::SIZE;
    const u32 followed = any_followed(test, of);
    if (test.skipped()) return;
    any_motors(test, of, followed);
    test.set32(controller::buttons.at(pad), test.random(65536));
    const auto way = [&] { return test.chance(40) ? 128 + (u32)test.random_between(-50, 50) : test.random(256); };
    set_bytes(test, controller::stick_x, pad, way(), way());
    if (followed) test.set16(unit::scared_steps.at(followed), test.chance(50) ? 0 : test.chance(80) ? test.random(200) : test.random(65536));
    if (test.chance(10)) test.set32(view::camera.at(of), 0);
    else test.set16(camera::angles.at(camera_of_test(), 1), any_16(test));
    test.set32(setup::tutorial.at(MATCH_SETUP), is_tutorial_loaded() && test.chance(70));
    if (is_tutorial_loaded()) any_lesson(test);
    const u32 written_to = view::unit(of) ? view::unit(of) : camera_of_test();
    test.argument(0, of);
    test.argument(1, test.chance(10) ? 0 : written_to);
}

void any_lesson_and_buttons(RoutineCase& test) {
    if (!is_tutorial_loaded()) return test.skip();
    const u32 buttons = orders::buttons_held.at(view::unit(view_of_test()));
    any_lesson(test);
    test.set16(buttons, test.random(65536));
    test.argument(0, buttons);
}

void any_step_of_view(RoutineCase& test) {
    const u32 MATCH_STATE = ra(0x800C0480u), of = view_of_test();
    any_step_of_camera(test);
    any_part_of_screen(test);
    const u32 followed = any_followed(test, of);
    if (test.skipped()) return;
    any_motors(test, of, followed);
    test.set32(MATCH_STATE, 1 + test.random(3));   // it goes on, it is paused, it is being left
    const bool is_always_followed = camera::mode(camera_of_test()) == camera::LOOKS_AT_FACE;
    if (is_always_followed && !followed) return test.skip();
    if (followed) {
        const std::vector<u32> others = different_things(test, 1);
        const u32 vehicle = test.chance(50) ? others[0] : 0;
        test.set32(unit::vehicle.at(followed), vehicle);
        for (const u32 one : {followed, vehicle})
            if (one) test.set32(unit::body_flags.at(one), unit::body_flags(one) ^ (test.chance(50) ? unit::COMES_DOWN : 0));
        test.set32(unit::control.at(followed), test.random(3));
        test.set16(followed + thing::POSITION + AFTER_PLACE, 0);
    }
    if (test.chance(50)) test.set32(camera::mode.at(camera_of_test()), test.pick({camera::FROM_AFAR, camera::AT_THE_GROUND}));
    test.argument(0, view_link::picture(view_link_at(0)));
    test.argument(1, camera_of_test());
    test.argument(2, of);
}

void nothing(RoutineCase&) {}

// Never the last of them: the game takes one for each view
void some_parts_taken(RoutineCase& test) {
    const u32 taken = ra(0x800C05D0u);
    test.set16(taken, (mem_read16(taken) & 0xFF00u) | test.random(g_six ? 6 : 4));
}

void view_and_choice(RoutineCase& test) {
    const u32 of = view_of_test(), player = view::player(of);
    const u32 options = ra(0x8004A9C4u) + (g_six ? six_options(player) : 0);
    any_followed(test, of);
    test.argument(0, of);
    const u32 even = player & ~1u;                 // the choices are a byte each, set two at a time
    test.set16(options::behind_in_vehicle.at(options, even), test.random(2) | test.random(2) << 8);
    test.set16(options::camera_mode.at(options, even), test.random(4) | test.random(4) << 8);
}

void any_push(RoutineCase& test) {
    const u32 of = camera_of_test();
    test.set16(camera::flags.at(of), test.random(0x10000));
    test.set16(camera::about_x.at(of), (u32)test.random_between(-6000, 6000));
    test.set16(camera::about_z.at(of), (u32)test.random_between(-6000, 6000));
    test.argument(0, of);
    test.argument(1, (u32)test.random_between(-4096, 4096));
    test.argument(2, (u32)test.random_between(-4096, 4096));
    test.argument(3, test.pick({1u, 512u, 2048u, 6000u}));
}

const RoutineTests tests(OURS_VIEW, {
    {"clear_views", ra(0x800A0C18u), NO_ANSWER, nothing},
    {"clear_parts_of_screen", ra(0x800ACCC4u), NO_ANSWER, some_parts_taken},
    {"take_part_of_screen", ra(0x800ACCF8u), ANSWERS, some_parts_taken},
    {"begin_first_view", ra(0x8009F62Cu), NO_ANSWER, nothing},
    {"set_cameras_back", ra(0x800A1C48u), NO_ANSWER, nothing},
    {"take_camera", ra(0x800A1CA8u), ANSWERS, nothing},
    {"set_mode_of_player", ra(0x800A0AA0u), NO_ANSWER, view_and_choice},
    {"look_about", ra(0x800A29B8u), NO_ANSWER, any_push},
    {"set_matrices", ra(0x800A1CDCu), NO_ANSWER, any_camera, LEAVES_CAMERA},
    {"share_out_screen", ra(0x800AD180u), NO_ANSWER, any_share_of_screen},
    {"set_picture", ra(0x800ACE5Cu), NO_ANSWER, any_part_of_screen, LEAVES_CAMERA},
    {"cut_to_screen", ra(0x800ACD2Cu), NO_ANSWER, any_part_of_screen},
    {"set_sides", ra(0x800ACF08u), NO_ANSWER, any_part_of_screen},
    {"ball_outside", ra(0x800B17E8u), ANSWERS, any_ball},
    {"find_blocks_in_view", ra(0x800A75ECu), NO_ANSWER, any_view_of_map},
    {"set_camera_mode", ra(0x800A1F9Cu), NO_ANSWER, any_mode},
    {"step_camera", ra(0x800A2098u), NO_ANSWER, any_step_of_camera, LEAVES_CAMERA},
    {"aim_at_face", ra(0x800A2AD8u), NO_ANSWER, any_look_at_face},
    {"ground_height", ra(0x800AB6B0u), ANSWERS, any_place},
    {"is_on_map", ra(0x800ABCBCu), ANSWERS, place_on_map_or_not},
    {"is_ground_between", ra(0x800AC7B8u), ANSWERS, two_places},
    {"is_in_ground", ra(0x800ACABCu), ANSWERS, any_place},
    {"step_view", ra(0x800A3360u), NO_ANSWER, any_step_of_view, LEAVES_CAMERA},
    {"read_controller", ra(0x8009FDC8u), NO_ANSWER, any_controller},
    {"step_motors", ra(0x800A0078u), NO_ANSWER, any_motors_of_view},
    {"keep_to_lesson", ROUTINE_KEEP_TO_LESSON, ANSWERS, any_lesson_and_buttons},
});

}  // namespace
