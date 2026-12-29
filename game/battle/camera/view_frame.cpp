// view_frame.cpp - the rewrite, family OURS_VIEW: what a view takes in. From where its camera is and where it looks: how
// to turn and move the world for it, which part of the screen it has, and the four sides beyond which nothing is seen.
// Each routine here stands for one of the game's (recomp/view.inc) and leaves the same memory: the rules ask what is in
// view, so online play depends on every number.
#include "view_frame.h"
#include "game/battle/teams/teams.h"
#include "game/battle/buddies/units.h"
#include <algorithm>

namespace view_ours {
namespace {

using shots::Vector;

const u32 SCREEN_WIDE = ra(0x80046B2Cu), SCREEN_HIGH = ra(0x80046B2Eu);   // s16, in dots
constexpr s32 PICTURE_WIDE = 640, PICTURE_HIGH = 480;     // the dots of a screen on which they are square
constexpr u32 SIZE_PLUS_ONE = 0x1F8003F4u;                // of the view on the screen, two u16: what is drawn is cut there
constexpr u32 ONE_IN_EACH_HALF = 0x00010001u;
constexpr s32 QUARTER_TURN = 1024;

const u32 ROUTINE_MATRIX_OF_ANGLES = ra(0x800B1000u);     // (-> three angles, -> the 3 x 3 matrix to make of them)

// ---------------------------------------------------------------- the console's geometry unit
// What is drawn next finds the camera in its registers. It also works out the matrices' last part: it notes what each
// number loses as it is made whole (rec.h, "fine screen positions"), without which the 3D world trembles.
constexpr u32 CONTROL_TURN = 0, CONTROL_MOVE = 5, CONTROL_MIDDLE_X = 24, CONTROL_MIDDLE_Y = 25, CONTROL_DISTANCE = 26;
constexpr u32 WORDS_OF_TURN = 5;                          // nine numbers of 16 bits
constexpr u32 DATA_VECTOR = 9, DATA_RESULT = 25;
constexpr u32 COMMAND_TURN_VECTOR = 0x049E012u;
constexpr u32 NOTES_OF_DATA = FINE_GTE, NOTES_OF_CONTROL = FINE_GTE + 128;
constexpr u32 WORD_BYTES = 4;
constexpr u32 AXES = 3;

void load_turn(u32 the_matrix) {
    for (u32 i = 0; i < WORDS_OF_TURN; i++) gte_write_ctrl(CONTROL_TURN + i, mem_read32(the_matrix + i * WORD_BYTES));
}

void load_move(u32 the_matrix) {
    for (u32 axis = 0; axis < AXES; axis++) {
        const u32 from = matrix::move.at(the_matrix, axis);
        const u32 value = mem_read32(from);
        gte_write_ctrl(CONTROL_MOVE + axis, value);
        fine_copy(NOTES_OF_CONTROL + (CONTROL_MOVE + axis) * WORD_BYTES, from, value);
    }
}

// Moves the world so that the eye comes to its middle. The turn stays loaded.
void set_move(u32 the_matrix, const Vector& to_eye) {
    load_turn(the_matrix);
    gte_write_data(DATA_VECTOR, (u32)to_eye.x);
    gte_write_data(DATA_VECTOR + 1, (u32)to_eye.y);
    gte_write_data(DATA_VECTOR + 2, (u32)to_eye.z);
    gte_command(COMMAND_TURN_VECTOR);
    for (u32 axis = 0; axis < AXES; axis++) {
        const u32 to = matrix::move.at(the_matrix, axis);
        const u32 value = gte_read_data(DATA_RESULT + axis);
        mem_write32(to, value);
        fine_copy(to, NOTES_OF_DATA + (DATA_RESULT + axis) * WORD_BYTES, value);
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

void find_matrices(CPU* c, u32 the_camera) {
    {
        const shots::StackRoom room(c, position::SIZE);
        const u32 turned_back = room.address();
        position::x.set(turned_back, (s16)-camera::angles(the_camera, 0));
        position::y.set(turned_back, (s16)-camera::angles(the_camera, 1));
        position::z.set(turned_back, (s16)-camera::angles(the_camera, 2));
        call_game(c, ROUTINE_MATRIX_OF_ANGLES, turned_back, WORLD_TO_CAMERA);
    }
    const s32 squeezed[AXES] = {(s16)mem_read16(SCREEN_WIDE) * ONE / PICTURE_WIDE, (s16)mem_read16(SCREEN_HIGH) * ONE / PICTURE_HIGH, ONE};
    for (u32 i = 0; i < matrix::turn.count; i++) {
        const s32 row = (s16)squeezed[i / AXES];
        matrix::turn.set(WORLD_TO_PICTURE, i, (s16)within_16_bits((row * matrix::turn(WORLD_TO_CAMERA, i)) >> 12));
    }
    const u32 eye = the_camera + camera::POSITION;
    const Vector to_eye = {-position::x(eye), -position::y(eye), -position::z(eye)};
    set_move(WORLD_TO_CAMERA, to_eye);
    set_move(WORLD_TO_PICTURE, to_eye);
    // The game leaves the squeezed turn with the move that is not: whoever draws loads both anew
    load_move(WORLD_TO_CAMERA);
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
static void set_sides_of(CPU* c, u32 part) {
    const s32 half_across = view_picture::angle_across(part) / 2;
    const s32 half_down = view_picture::angle_down(part) / 2;
    set_side(LEFT, shots::sine(QUARTER_TURN - half_across), 0, shots::cosine(QUARTER_TURN - half_across));
    set_side(RIGHT, shots::sine(half_across - QUARTER_TURN), 0, shots::cosine(half_across - QUARTER_TURN));
    set_side(TOP, 0, -shots::sine(QUARTER_TURN - half_down), shots::cosine(QUARTER_TURN - half_down));
    set_side(BOTTOM, 0, -shots::sine(half_down - QUARTER_TURN), shots::cosine(half_down - QUARTER_TURN));
    set_side(BEHIND, 0, 0, -ONE);
    set_side(AHEAD, 0, 0, ONE);
    rt_hook_frustum_planes(c);   // the port's: a wide picture shows more to the left and to the right (gte.cpp)
}

void make_ready(CPU* c, u32 part) {
    cut_part(part);
    if (view_picture::flags(part) & view_picture::OFF_SCREEN) return;
    const u32 distance = view_picture::distance(part);
    mem_write32(SIZE_PLUS_ONE, view_picture::shown_size(part) + ONE_IN_EACH_HALF);
    mem_write16(DISTANCE_TO_PICTURE, (u16)distance);
    gte_write_ctrl(CONTROL_DISTANCE, distance);
    gte_write_ctrl(CONTROL_MIDDLE_X, (u32)(view_picture::wide(part) / 2) << 16);
    gte_write_ctrl(CONTROL_MIDDLE_Y, (u32)(view_picture::high(part) / 2) << 16);
    set_sides_of(c, part);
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
void set_matrices(CPU* c) { find_matrices(c, c->r[4]); }                                         // ENG 800A1CDC
void share_out_screen(CPU* c) { share_out_screen(c->r[4], c->r[5] != 0, (u8)c->r[6]); }          // ENG 800AD180
void set_picture(CPU* c) { make_ready(c, c->r[4]); }                                             // ENG 800ACE5C
void cut_to_screen(CPU* c) { cut_part(c->r[4]); }                                                // ENG 800ACD2C
void set_sides(CPU* c) { set_sides_of(c, c->r[4]); }                                             // ENG 800ACF08
u32 ball_outside(CPU* c) { return sides_outside(shots::vector_at(c->r[4]), (s32)c->r[5]); }      // ENG 800B17E8

} // namespace view_ours
