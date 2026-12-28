// view_controller.cpp - the rewrite, family OURS_VIEW: a player's pad, as the view it plays in has it. What the player
// asks for becomes what the unit is told to do (orders). The stick means "up the screen", so it is turned by where the
// view's camera is: that makes the camera a part of the rules, and online every machine must have it in the same place.
#include "game/battle/weapons/shots.h"
#include "game/battle/teams/teams.h"
#include "game/battle/buddies/units.h"
#include "view_camera.h"
#include "view_frame.h"
#include <algorithm>

namespace view_ours {
namespace {

using shots::Vector;

const u32 CONTROLLERS = ra(0x8004A904u);          // a row for each of the console's pads (namespace controller)
const u32 VIBRATION = ra(0x8004A9C4u) + 28;       // in the options, a u32 for each player
constexpr u32 VIBRATION_ON = 1;

u32 controller_of(u32 view) { return CONTROLLERS + view::pad(view) * controller::SIZE; }

bool wants_vibration(u32 player) {
    const u32 row = VIBRATION + player * sizeof(u32);
    const u32 of_six = g_six ? six_options(player) : 0;   // the port's: players 5 and 6 have theirs elsewhere (six.cpp)
    return mem_read32(row + of_six) == VIBRATION_ON;
}

// ---------------------------------------------------------------- the buttons
u16 buttons_of_game(u32 view, u32 pad) {
    constexpr u32 BUTTONS_OF_GAME = 14;
    const u32 held = controller::buttons(pad), table = view::buttons(view);
    u16 buttons = 0;
    for (u32 i = 0; i < BUTTONS_OF_GAME; i++)
        if (held & mem_read16(table + i * sizeof(u16))) buttons |= (u16)(1u << i);
    return buttons;
}

// ---------------------------------------------------------------- the stick
// How far it is pushed one way, nothing near its middle; pushed to its end it comes to about view_ours::ONE
s32 pushed(s32 from_middle) {
    constexpr s32 NOTHING_UNTIL = 48, TO_FULL_SPEED = 51;
    if (from_middle < 0) return std::min(from_middle + NOTHING_UNTIL, 0) * TO_FULL_SPEED;
    return std::max(from_middle - NOTHING_UNTIL, 0) * TO_FULL_SPEED;
}

Vector stick_of(u32 pad) {
    constexpr s32 MIDDLE = 128;
    return {pushed(controller::stick_x(pad) - MIDDLE), 0, pushed(MIDDLE - controller::stick_y(pad))};
}

bool is_scared(CPU* c, u32 followed) {
    return call_own(c, followed, own_routine::SORT) == SORT_BUDDY && unit::scared_steps(followed) != 0;
}

void read_stick(CPU* c, u32 view, u32 pad, u32 to) {
    const u32 followed = view::unit(view), its_camera = view::camera(view);
    Vector stick = stick_of(pad);
    s32 astray = 0;
    // One that runs about in fright goes another way with every step, wherever its player pushes; left alone it walks slowly
    if (followed && is_scared(c, followed)) {
        constexpr s32 SLOWLY = 127, TURN_IN_STEP = 64;
        astray = unit::scared_steps(followed) * TURN_IN_STEP;
        if (stick.x == 0 && stick.z == 0) stick.x = SLOWLY;
    }
    orders::pad_x.set(to, (s16)stick.x);
    orders::pad_z.set(to, (s16)stick.z);
    if (its_camera) stick = shots::turned_around(stick, camera::angles(its_camera, 1) + astray);
    orders::walk_x.set(to, (s16)stick.x);
    orders::walk_z.set(to, (s16)stick.z);
}

// ---------------------------------------------------------------- the tutorial
// A lesson lets the player do only what it is about
const u32 BUTTONS_OF_LESSON = ra(0x8011E3D4u);    // u16, those that do something
const u32 LESSON_LETS_WALK = ra(0x8011E3D8u);     // not 0: it does

// -> whether the unit has to stay where it is
bool keep_buttons_to_lesson(const Field<u16>& buttons, u32 of) {
    buttons.set(of, buttons(of) & mem_read16(BUTTONS_OF_LESSON));
    if (mem_read32(LESSON_LETS_WALK)) return false;
    return !(buttons(of) & unit::LOOK_ABOUT);     // the stick that looks about is the one that walks
}

} // namespace

void run_motors(u32 view) {
    constexpr s32 LEAST_FORCE = 5, LESS_IN_STEP = 4;
    if (!wants_vibration(view::player(view))) return;
    const u32 pad = controller_of(view), followed = view::unit(view);
    s32 steps = controller::small_motor_steps(pad), force = controller::big_motor_force(pad);
    if (steps != 0) steps--;
    force = force < LEAST_FORCE ? 0 : force - LESS_IN_STEP;
    if (followed) {
        steps = std::max<s32>(steps, unit::rumble_steps(followed));
        force = std::max<s32>(force, unit::rumble(followed));
        unit::rumble_steps.set(followed, 0);
        unit::rumble.set(followed, 0);
    }
    controller::small_motor_steps.set(pad, steps);
    controller::big_motor_force.set(pad, force);
    controller::small_motor.set(pad, steps != 0);
    controller::big_motor.set(pad, (u8)force);
}

// ---------------------------------------------------------------- the game's routines
// ENG 800A0078 (a view)
void step_motors(CPU* c) { run_motors(c->r[4]); }

// ENG 8009FDC8 (a view, -> where to write what its unit is told to do; 0: only the pad's motors)
void read_controller(CPU* c) {
    const u32 view = c->r[4], to = c->r[5];
    run_motors(view);
    if (!to) return;
    const u32 pad = controller_of(view);
    orders::buttons_held.set(to, buttons_of_game(view, pad));
    read_stick(c, view, pad, to);
    if (setup::tutorial(MATCH_SETUP) && keep_buttons_to_lesson(orders::buttons_held, to)) {
        orders::walk_x.set(to, 0);
        orders::walk_z.set(to, 0);
    }
}

// TUTO 8011ABAC (-> the buttons held, u16) -> 1: the unit has to stay where it is
u32 keep_to_lesson(CPU* c) {
    constexpr Field<u16> BUTTONS{0};
    return keep_buttons_to_lesson(BUTTONS, c->r[4]);
}

} // namespace view_ours
