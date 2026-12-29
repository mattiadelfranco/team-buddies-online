// view_frame.cpp - the rewrite, family OURS_VIEW: what a view takes in. From where its camera is and where it looks: how
// to turn and move the world for it, which part of the screen it has, and the four sides beyond which nothing is seen.
// Each routine here stands for one of the game's (recomp/view.inc) and leaves the same memory: the rules ask what is in
// view, so online play depends on every number.
#include "view_frame.h"
#include "game/battle/maths/matrices.h"
#include "game/battle/teams/teams.h"
#include "game/battle/buddies/units.h"
#include "wide_picture.h"
#include <algorithm>

namespace view_ours {
namespace {

using shots::Vector;

const u32 SCREEN_WIDE = ra(0x80046B2Cu), SCREEN_HIGH = ra(0x80046B2Eu);   // s16, in dots
constexpr s32 PICTURE_WIDE = 640, PICTURE_HIGH = 480;     // the dots of a screen on which they are square
constexpr u32 SIZE_PLUS_ONE = 0x1F8003F4u;                // of the view on the screen, two u16: what is drawn is cut there
constexpr u32 ONE_IN_EACH_HALF = 0x00010001u;
constexpr s32 QUARTER_TURN = 1024;
constexpr u32 AXES = 3;

// Moves the world so that the eye comes to its middle, once it is turned
void set_move(u32 the_matrix, const Vector& to_eye) {
    for (u32 axis = 0; axis < AXES; axis++) {
        const auto turned = [&](u32 column) { return matrix::turn(the_matrix, axis * AXES + column); };
        const s64 moved = (s64)turned(0) * to_eye.x + (s64)turned(1) * to_eye.y + (s64)turned(2) * to_eye.z;
        matrix::move.set(the_matrix, axis, (s32)(moved >> 12));
    }
}

// ---------------------------------------------------------------- the four sides
void set_side(Side which, s32 x, s32 y, s32 z) {
    const u32 side = SIDES_OF_VIEW + which * view_side::SIZE;
    view_side::x.set(side, (s16)x);
    view_side::y.set(side, (s16)y);
    view_side::z.set(side, (u16)z);
}

s32 within_16_bits(s32 number) { return std::clamp(number, -32768, 32767); }

} // namespace

void find_matrices(u32 the_camera) {
    const auto turned_back = [the_camera](u32 axis) { return -camera::angles(the_camera, axis); };
    maths::write_matrix(WORLD_TO_CAMERA, maths::turning({turned_back(0), turned_back(1), turned_back(2)}));
    const s32 squeezed[AXES] = {(s16)mem_read16(SCREEN_WIDE) * ONE / PICTURE_WIDE, (s16)mem_read16(SCREEN_HIGH) * ONE / PICTURE_HIGH, ONE};
    for (u32 i = 0; i < matrix::turn.count; i++) {
        const s32 row = (s16)squeezed[i / AXES];
        matrix::turn.set(WORLD_TO_PICTURE, i, (s16)within_16_bits((row * matrix::turn(WORLD_TO_CAMERA, i)) >> 12));
    }
    const u32 eye = the_camera + camera::POSITION;
    const auto back = [](s16 from_middle) { return (s16)-from_middle; };   // in 16 bits, as a place is kept
    const Vector to_eye = {back(position::x(eye)), back(position::y(eye)), back(position::z(eye))};
    set_move(WORLD_TO_CAMERA, to_eye);
    set_move(WORLD_TO_PICTURE, to_eye);
}

// Cuts a part of the screen to the screen. Once it was off the screen it stays so, until someone else puts the flag out.
static void cut_part(u32 part) {
    const s32 screen_wide = (s16)mem_read16(SCREEN_WIDE);
    const s32 screen_high = (s16)mem_read16(SCREEN_HIGH);
    s32 left = view_picture::left(part);
    s32 top = view_picture::top(part);
    s32 wide = view_picture::wide(part);
    s32 high = view_picture::high(part);
    if (left >= screen_wide || top >= screen_high) {
        view_picture::flags.set(part, view_picture::flags(part) | view_picture::OFF_SCREEN);
        return;
    }
    const auto cut = [](s32& from, s32& size, s32 screen) {
        if (from < 0) {
            size += from;
            from = 0;
        } else if (from + size > screen) {
            size = screen - from;
        }
    };
    cut(left, wide, screen_wide);
    cut(top, high, screen_high);
    view_picture::flags.set(part, view_picture::flags(part) & view_picture::OFF_SCREEN);
    view_picture::shown_left.set(part, (s16)left);
    view_picture::shown_top.set(part, (s16)top);
    view_picture::shown_wide.set(part, (s16)wide);
    view_picture::shown_high.set(part, (s16)high);
}

// The four sides, from how wide and how high the camera sees
static void set_sides_of(u32 part) {
    const s32 half_across = view_picture::angle_across(part) / 2;
    const s32 half_down = view_picture::angle_down(part) / 2;
    set_side(LEFT, shots::sine(QUARTER_TURN - half_across), 0, shots::cosine(QUARTER_TURN - half_across));
    set_side(RIGHT, shots::sine(half_across - QUARTER_TURN), 0, shots::cosine(half_across - QUARTER_TURN));
    set_side(TOP, 0, -shots::sine(QUARTER_TURN - half_down), shots::cosine(QUARTER_TURN - half_down));
    set_side(BOTTOM, 0, -shots::sine(half_down - QUARTER_TURN), shots::cosine(half_down - QUARTER_TURN));
    set_side(BEHIND, 0, 0, -ONE);
    set_side(AHEAD, 0, 0, ONE);
    wide_picture::open_sides();   // the port's: a wide picture shows more to the left and to the right
}

void make_ready(u32 part) {
    cut_part(part);
    if (view_picture::flags(part) & view_picture::OFF_SCREEN) return;
    mem_write32(SIZE_PLUS_ONE, view_picture::shown_size(part) + ONE_IN_EACH_HALF);
    mem_write16(DISTANCE_TO_PICTURE, (u16)view_picture::distance(part));
    set_sides_of(part);
}

// Two players have one half over the other, three or four a quarter each. The halves and quarters are a dot short, which stays
// black between them
void share_out_screen(u32 part, bool players_share_it, u32 which) {
    struct Lens { s16 across, down; u32 distance; };
    constexpr Lens WHOLE{512, 417, 772}, HALF{768, 312, 514}, QUARTER{384, 312, 514};
    constexpr u32 TWO_PLAYERS = 1, MOST_PLAYERS = 3;          // setup::screens
    const u32 screens = players_share_it ? setup::screens(MATCH_SETUP) : (u32)setup::ONE_VIEW;
    const s32 screen_wide = (s16)mem_read16(SCREEN_WIDE), screen_high = (s16)mem_read16(SCREEN_HIGH);
    s32 left = 0, top = 0, wide = screen_wide, high = screen_high;
    Lens lens = WHOLE;
    if (screens == TWO_PLAYERS) {
        top = which == 0 ? 0 : screen_high / 2;
        high = screen_high / 2 - 1;
        lens = HALF;
    } else if (screens > TWO_PLAYERS && screens <= MOST_PLAYERS) {
        left = which % 2 * (screen_wide / 2);
        top = which / 2 * (screen_high / 2);
        wide = screen_wide / 2 - 1;
        high = screen_high / 2 - 1;
        lens = QUARTER;
    }
    view_picture::left.set(part, (s16)left);
    view_picture::top.set(part, (s16)top);
    view_picture::wide.set(part, (s16)wide);
    view_picture::high.set(part, (s16)high);
    view_picture::angle_across.set(part, lens.across);
    view_picture::angle_down.set(part, lens.down);
    view_picture::distance.set(part, lens.distance);
}

Eye::Eye(u32 the_matrix) {
    for (u32 i = 0; i < matrix::turn.count; i++) turn_[i] = matrix::turn(the_matrix, i);
    for (u32 i = 0; i < matrix::move.count; i++) move_[i] = matrix::move(the_matrix, i);
}

Vector Eye::sees(const Vector& place) const {
    const auto along = [&](u32 axis) {
        const s32* const row = turn_ + axis * AXES;
        const s64 turned = (s64)row[0] * place.x + (s64)row[1] * place.y + (s64)row[2] * place.z;
        return (s32)(((s64)move_[axis] * ONE + turned) >> 12);
    };
    return {along(0), along(1), along(2)};
}

Picture::Picture(u32 part_of_screen)
    : eye_(WORLD_TO_PICTURE), distance_((u16)view_picture::distance(part_of_screen)),
      middle_x_(view_picture::wide(part_of_screen) / 2), middle_y_(view_picture::high(part_of_screen) / 2) {}

Dot Picture::shows(const Vector& place) const {
    constexpr s64 A_DOT = 0x10000;                            // what a dot is divided in,
    constexpr s64 MOST_DOTS_A_UNIT = 2 * A_DOT - 1;           // and how large what is near is seen at the most
    constexpr s32 FARTHEST_SEEN = 65535;
    constexpr s64 LEAST_DOT = -1024, MOST_DOT = 1023;
    const Vector seen = eye_.sees(place), aside = within_16_bits(seen);
    const s64 ahead = std::clamp(seen.z, 0, FARTHEST_SEEN);
    const s64 dots_a_unit = distance_ < 2 * ahead ? std::min((distance_ * 2 * A_DOT / ahead + 1) / 2, MOST_DOTS_A_UNIT) : MOST_DOTS_A_UNIT;
    const auto dot = [&](s64 from_middle, s64 middle) {
        return (s32)std::clamp((from_middle + middle * A_DOT) >> 16, LEAST_DOT, MOST_DOT);
    };
    return {dot(wide_picture::narrowed(dots_a_unit * aside.x), middle_x_), dot(dots_a_unit * aside.y, middle_y_)};
}

Vector within_16_bits(const Vector& v) { return {within_16_bits(v.x), within_16_bits(v.y), within_16_bits(v.z)}; }

u32 sides_outside(const Vector& middle, s32 radius) {
    u32 outside = 0;
    for (u32 which = LEFT; which < SIDES_THAT_COUNT; which++) {
        const u32 side = SIDES_OF_VIEW + which * view_side::SIZE;
        const s64 inwards = (s64)view_side::x(side) * middle.x + (s64)view_side::y(side) * middle.y + (s64)(s16)view_side::z(side) * middle.z;
        const s32 how_far = (s32)std::clamp<s64>(inwards >> 12, -32768, 32767);
        if (how_far + radius < 0) outside |= 1u << which;
    }
    return outside;
}

// ---------------------------------------------------------------- still called by their addresses (recomp/view.inc)
void set_matrices(CPU* c) { find_matrices(c->r[4]); }                                            // ENG 800A1CDC
void share_out_screen(CPU* c) { share_out_screen(c->r[4], c->r[5] != 0, (u8)c->r[6]); }          // ENG 800AD180
void set_picture(CPU* c) { make_ready(c->r[4]); }                                                // ENG 800ACE5C
void cut_to_screen(CPU* c) { cut_part(c->r[4]); }                                                // ENG 800ACD2C
void set_sides(CPU* c) { set_sides_of(c->r[4]); }                                                // ENG 800ACF08
u32 ball_outside(CPU* c) { return sides_outside(shots::vector_at(c->r[4]), (s32)c->r[5]); }      // ENG 800B17E8

} // namespace view_ours
