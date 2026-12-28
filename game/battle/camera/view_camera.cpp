// view_camera.cpp - the rewrite, family OURS_VIEW: how a view's camera moves. In each of its modes it has a place it looks
// at (its focus) and wants to be so far behind that, so high over it and on a certain side of it; a step brings it a part
// of the way there. The rules ask what a view sees and a shaking camera takes random numbers, so online play depends on it.
#include "view_camera.h"
#include "game/console/psx.h"
#include "game/battle/buddies/units.h"
#include "view_frame.h"
#include <algorithm>

namespace view_ours {
namespace {

using shots::Vector;

const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);     // (x, z) -> the angle of that direction
const u32 PAD_OF_PLAYER_1 = ra(0x8004A904u);      // u32, PAD_UP and the like
constexpr s32 WHOLE_TURN = 4096;
constexpr s32 VIEW_APART = WHOLE_TURN / camera::VIEWS;
constexpr s32 AHEAD_OF_UNIT = 1024;               // the camera looks at a place so far from it

constexpr Vector NOWHERE = {0, 0, 0};

// v turned by an angle and then moved, as the console's geometry unit works it out
Vector turned_and_moved(const Vector& v, u32 angle, const Vector& by) {
    const Flat way = direction_at(angle);
    const s32 x = (s16)v.x, y = (s16)v.y, z = (s16)v.z;
    return {clamp_16(by.x + ((way.z * x + way.x * z) >> 12)), clamp_16(by.y + y), clamp_16(by.z + ((way.z * z - way.x * x) >> 12))};
}

// The same turn and move in the console's geometry unit, for the next thing that is drawn
void load_turn_and_move(u32 angle, const Vector& by) {
    constexpr u32 ONE_IN_MATRIX = 4096, LOW_HALF = 0xFFFF;
    const Flat way = direction_at(angle);
    const u32 rows[] = {(u32)way.z & LOW_HALF, (u32)way.x & LOW_HALF, ONE_IN_MATRIX, (u32)-way.x & LOW_HALF, (u32)way.z & LOW_HALF};
    u32 control = 0;                              // its first five registers are the turn, two numbers each; then comes the move
    for (const u32 numbers : rows) gte_write_ctrl(control++, numbers);
    for (const s32 number : {by.x, by.y, by.z}) gte_write_ctrl(control++, (u32)number);
}

// On a big map a place can stand past the edge, at the one number of 16 bits that cannot be negated: one more, then
Vector kept_negatable(const Vector& v) {
    if (!MAP_BIG) return v;
    return {std::max(v.x, -32767), std::max(v.y, -32767), std::max(v.z, -32767)};
}

s32 bound(u32 of) { return (s16)mem_read16(of); }

// ---------------------------------------------------------------- the modes
// Where it looks at a unit's face, from in front of it. When the ground is in the way there, or the place is off the map,
// it is the unit that turns.
Vector look_at_face(CPU* c, u32 the_camera, u32 followed, Picture picture) {
    constexpr u32 TURN_OF_UNIT = 64;
    constexpr s32 HIGHEST = -5120, UP = 256;
    const auto turn_unit = [&] {
        const s16 facing = (s16)((unit::facing(followed) + TURN_OF_UNIT) & ANGLE_MASK);
        unit::facing.set(followed, facing);
        unit::facing_wanted.set(followed, facing);
    };
    const u32 facing = (u32)unit::facing(followed) & ANGLE_MASK;
    const Vector stands = shots::vector_at(followed + thing::BODY + body::POSITION);
    const Vector ahead = turned_and_moved({0, 0, AHEAD_OF_UNIT}, facing, stands);
    // The game's mistake: it meant (0, 0, -1024), but the first two are still those of the place ahead
    const Vector behind = turned_and_moved({ahead.x, ahead.y, -AHEAD_OF_UNIT}, facing, stands);

    const s32 least_x = bound(LEAST_X), end_x = bound(END_X), least_z = bound(LEAST_Z), end_z = bound(END_Z);
    const bool behind_is_played_on = behind.x < end_x && behind.x > least_x && behind.z < end_z && behind.z > least_z;
    if (behind_is_played_on) {
        const bool looks_uphill = height_under(behind) < height_under(ahead);
        // and another: the last of these was to be about z
        const bool ahead_is_off = ahead.x > end_x || ahead.x < least_x || ahead.z > end_z || ahead.x < least_z;
        if (looks_uphill || ahead_is_off) turn_unit();
    }
    camera::turn_wanted.set(the_camera, (facing + HALF_TURN) & ANGLE_MASK);
    camera::flags.set(the_camera, camera::GOES_AT_ONCE);

    if (const std::optional<Vector> ground = ground_between(shots::vector_at(the_camera + camera::POSITION), stands)) {
        if (picture == IS_DRAWN) {
            // The game shows it with the unit's turn and place still loaded and not the camera's, so on the screen it is
            // anywhere but there
            load_turn_and_move(facing, stands);
            show_ground_in_way(c, *ground);
        }
        if (camera::up_wanted(the_camera) < HIGHEST) turn_unit();
        else camera::up_wanted.set(the_camera, camera::up_wanted(the_camera) - UP);
    }
    return ahead;
}

// Flown with the pad of player 1, for whoever made the game: nothing sets this mode
void fly(u32 the_camera) {
    constexpr s32 TURN = 16, RISE = 16, PART_OF_STEP = 16;
    const u32 pad = mem_read32(PAD_OF_PLAYER_1);
    const auto change = [](u32 number, s32 by) { mem_write16(number, (u16)(mem_read16(number) + by)); };
    const auto by_buttons = [&](u32 less, u32 more, u32 number, s32 by) {
        if (pad & less) change(number, -by);
        else if (pad & more) change(number, by);
    };
    const u32 eye = the_camera + camera::POSITION;
    by_buttons(PAD_LEFT, PAD_RIGHT, camera::angles.at(the_camera, 1), TURN);
    by_buttons(PAD_TRIANGLE, PAD_CROSS, camera::angles.at(the_camera, 0), TURN);
    by_buttons(PAD_L1, PAD_L2, position::y.at(eye), RISE);
    const Flat ahead = direction_at((u32)camera::angles(the_camera, 1));
    by_buttons(PAD_UP, PAD_DOWN, position::x.at(eye), -(ahead.x / PART_OF_STEP));
    by_buttons(PAD_UP, PAD_DOWN, position::z.at(eye), -(ahead.z / PART_OF_STEP));
}

// What a mode makes of a step
struct Aim {
    Vector focus;               // what it is to look at
    bool moves = true;          // whether it goes after that at all
};

Aim aim(CPU* c, u32 the_camera, u32 followed, Picture picture) {
    // With nothing to follow it keeps the focus it has. With something, a mode without a word on it leaves none.
    Aim to = {followed ? NOWHERE : shots::vector_at(the_camera + camera::FOCUS)};
    const auto look_from_chosen_side = [&] { camera::turn_wanted.set(the_camera, camera::angle(the_camera) * VIEW_APART); };
    const u32 mode = camera::mode(the_camera);
    switch (mode) {
    case camera::FROM_AFAR:
    case camera::FROM_ABOVE:
        look_from_chosen_side();
        if (followed) to.focus = shots::vector_at(followed + thing::POSITION);
        break;
    case camera::FROM_FAR_ABOVE:
        camera::turn_wanted.set(the_camera, 0);
        if (followed) to.focus = shots::vector_at(followed + thing::POSITION);
        break;
    case camera::FROM_BEHIND:
        if (!followed) break;
        to.focus = kept_negatable(turned_and_moved({0, 0, AHEAD_OF_UNIT}, thing::facing(followed), shots::vector_at(followed + thing::POSITION)));
        camera::turn_wanted.set(the_camera, (u32)(s32)(s16)thing::facing(followed));
        break;
    case camera::FLOWN:
        fly(the_camera);
        to.moves = false;
        break;
    case camera::STANDS_STILL:
        to.moves = false;
        break;
    case camera::AT_THE_GROUND:
        look_from_chosen_side();
        if (!followed) break;
        to.focus = shots::vector_at(followed + thing::POSITION);
        to.focus.y = height_under(to.focus);
        break;
    case camera::LOOKS_AT_PLACE:
        shots::clear_flag(camera::flags, the_camera, camera::GOES_AT_ONCE);
        to.focus = shots::vector_at(camera::place(the_camera));
        break;
    case camera::LOOKS_AT_FACE:
        to.focus = look_at_face(c, the_camera, followed, picture);
        break;
    default: break;
    }
    return to;
}

// ---------------------------------------------------------------- one step
// The player looks about: the focus is so far from where it would be, and no farther than the map is played on
s32 looked_about(s32 focus, const Field<s16>& by, u32 the_camera, s32 least, s32 end) {
    const s32 wanted = focus + by(the_camera);
    const s32 kept = wanted < least ? least : wanted > end ? end : wanted;
    if (kept != wanted) by.set(the_camera, (s16)(kept - focus));
    return (s16)kept;
}

s32 part_of_way(s32 from, s32 to, s32 speed) { return product(to - from, speed) >> 12; }

// The camera's numbers go a part of the way to what it wants
void glide(u32 the_camera, const Vector& to) {
    const s32 speed = camera::speed(the_camera);
    const u32 at = the_camera + camera::FOCUS;
    const Vector focus = shots::vector_at(at);
    shots::write_vector(at, {focus.x + part_of_way(focus.x, to.x, speed), focus.y + part_of_way(focus.y, to.y, speed), focus.z + part_of_way(focus.z, to.z, speed)});
    const auto go = [&](const Field<s32>& number, const Field<s32>& wanted) {
        number.set(the_camera, number(the_camera) + part_of_way(number(the_camera), wanted(the_camera), speed));
    };
    go(camera::back, camera::back_wanted);
    go(camera::up, camera::up_wanted);

    const s32 turn = camera::turn(the_camera);
    s32 wanted = (s32)camera::turn_wanted(the_camera);
    if (turn == wanted) return;
    if (wanted - turn > HALF_TURN) wanted -= WHOLE_TURN;           // the other way round is shorter
    else if (turn - wanted > HALF_TURN) wanted += WHOLE_TURN;
    camera::turn.set(the_camera, (turn + part_of_way(turn, wanted, camera::turn_speed(the_camera))) & ANGLE_MASK);
}

// or they are at once what it wants
void go_at_once(u32 the_camera, u32 followed, const Vector& to) {
    shots::write_vector(the_camera + camera::FOCUS, to);
    camera::back.set(the_camera, camera::back_wanted(the_camera));
    camera::up.set(the_camera, camera::up_wanted(the_camera));
    camera::turn.set(the_camera, (s32)camera::turn_wanted(the_camera));
    camera::tilt.set(the_camera, followed ? (s32)(s16)mem_read16(followed + thing::ANGLES) : camera::tilt_wanted(the_camera));
    shots::clear_flag(camera::flags, the_camera, camera::GOES_AT_ONCE);
}

// Its eye and its angles, from what it looks at and how far from that it is
void put_eye(CPU* c, u32 the_camera) {
    const u32 eye = the_camera + camera::POSITION;
    shots::copy_place(the_camera + camera::LAST_POSITION, eye);
    shots::copy_place(the_camera + camera::LAST_ANGLES, camera::angles.at(the_camera, 0));
    const s32 up = camera::up(the_camera), back = camera::back(the_camera);
    const u32 turn = (u32)camera::turn(the_camera);
    shots::write_vector(eye, kept_negatable(turned_and_moved({0, up, -back}, turn, shots::vector_at(the_camera + camera::FOCUS))));
    const u32 tilt = shots::call_game(c, ROUTINE_ANGLE_OF, (u32)up, (u32)back);
    camera::tilt.set(the_camera, (s32)tilt);
    shots::set(camera::angles, the_camera, {(s32)tilt, (s32)turn, 0});
}

void shake(CPU* c, u32 the_camera) {
    constexpr s32 PART_OF_ANGLE = 2;              // as a shift
    const u16 steps = camera::shaking_steps(the_camera);
    if (!steps) return;
    camera::shaking_steps.set(the_camera, (u16)(steps - 1));
    const s32 size = (s16)camera::shaking(the_camera);
    if (!size) return;
    const auto either_way = [&] { return (s32)shots::random_number(c) % size - size / 2; };
    const u32 eye = the_camera + camera::POSITION;
    for (const Field<s16>& number : {position::x, position::y, position::z}) number.set(eye, (s16)(number(eye) + either_way()));
    camera::angles.set(the_camera, 2, (s16)(camera::angles(the_camera, 2) + (either_way() >> PART_OF_ANGLE)));
}

// How a mode wants the camera to be
struct Manner { s32 speed, back, up; };           // both speeds: 4096 is at once

} // namespace

void move_camera(CPU* c, u32 the_camera, u32 followed, Picture picture) {
    Aim to = aim(c, the_camera, followed, picture);
    const s32 least_x = bound(LEAST_X), end_x = bound(END_X), least_z = bound(LEAST_Z), end_z = bound(END_Z);
    if (camera::flags(the_camera) & camera::LOOKS_ABOUT) {
        to.focus.x = looked_about(to.focus.x, camera::about_x, the_camera, least_x, end_x);
        to.focus.z = looked_about(to.focus.z, camera::about_z, the_camera, least_z, end_z);
    }
    to.focus.x = std::max(std::min(to.focus.x, end_x), least_x);
    to.focus.z = std::max(std::min(to.focus.z, end_z), least_z);
    if (to.moves) {
        if (camera::flags(the_camera) & camera::GOES_AT_ONCE) go_at_once(the_camera, followed, to.focus);
        else glide(the_camera, to.focus);
        put_eye(c, the_camera);
    }
    shake(c, the_camera);
    find_matrices(c, the_camera);
}

void set_mode(u32 of, u32 mode) {
    if (camera::mode(of) == mode) return;
    camera::last_mode.set(of, camera::mode(of));
    camera::mode.set(of, mode);
    const auto wants = [&](const Manner& manner) {
        camera::speed.set(of, manner.speed);
        camera::turn_speed.set(of, manner.speed);
        camera::back_wanted.set(of, manner.back);
        camera::up_wanted.set(of, manner.up);
        camera::zero_48.set(of, 0);
        if (mode != camera::LOOKS_AT_FACE) camera::turn_wanted.set(of, 0);
    };
    switch (mode) {
    case camera::FROM_AFAR:
    case camera::LOOKS_AT_PLACE: wants({1024, 4480, -4480}); break;
    case camera::FROM_BEHIND: wants({682, 3840, -2560}); break;
    case camera::FROM_ABOVE:
    case camera::FROM_ABOVE_WITHOUT_AIM: wants({1024, 1600, -7040}); break;
    case camera::LOOKS_AT_FACE: wants({1024, 3200, -1920}); break;
    case camera::FROM_FAR_ABOVE: wants({1024, 0, -19200}); break;
    case camera::FLOWN:
        shots::write_vector(of + camera::POSITION, NOWHERE);
        shots::set(camera::angles, of, NOWHERE);
        break;
    default: break;
    }
}

// ---------------------------------------------------------------- the game's routines
// ENG 800A1F9C (a camera, camera::Mode)
void set_camera_mode(CPU* c) { set_mode(c->r[4], c->r[5]); }

// ENG 800A2098 (a camera, what it follows or 0): one step of it
void step_camera(CPU* c) { move_camera(c, c->r[4], c->r[5], IS_DRAWN); }

// ENG 800A2AD8 (a camera, -> where to write what it is to look at, the unit it follows)
void aim_at_face(CPU* c) {
    const u32 to = c->r[5];
    shots::write_vector(to, look_at_face(c, c->r[4], c->r[6], IS_DRAWN));
}

} // namespace view_ours
