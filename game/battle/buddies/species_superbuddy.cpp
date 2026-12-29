// species_superbuddy.cpp - the rewrite, family OURS_SPECIES: the superbuddy, which rises out of its crates, flies up instead
// of jumping and holds what it carries in one hand.
#include "species.h"

namespace species {
namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_UNIT_IN_VIEW = ra(0x80079E54u);     // (a team) -> its unit that a view follows, 0 none
const u32 ROUTINE_SET_CAMERA_MODE = ra(0x800A1F9Cu);  // (a camera, camera::Mode)

constexpr u32 TRAIL = 0;                              // an effect
constexpr s32 FLIES_UP_TO = 768;                      // over the ground, as it arrives

s32 height_over_ground(CPU* c, u32 one) { return (s32)call_game(c, ROUTINE_GROUND_HEIGHT, unit::x.at(one)) - unit::y(one); }

// ---------------------------------------------------------------- its way into the battle
// The view of its team shows it from the ground on, until its player does something: then that goes back to whom they steer
void show_arrival(CPU* c, u32 superbuddy, u32 followed) {
    constexpr u32 WAITS = 6;                          // steps, again and again
    constexpr u16 COUNTS = 0xDFFF;                    // all the buttons but one of unit::ACT_BUTTONS
    const u32 its_view = unit::view(followed);
    if (!(unit::state_flags(superbuddy) & unit::HELPLESS)) {
        unit::y.set(superbuddy, (s16)call_game(c, ROUTINE_GROUND_HEIGHT, unit::x.at(superbuddy)));
        set_flag(unit::state_flags, superbuddy, unit::HELPLESS);
        call_game(c, ROUTINE_SET_CAMERA_MODE, view::camera(its_view), camera::LOOKS_AT_FACE);
        follow_in_view(c, its_view, superbuddy);
    } else if (unit::buttons_pressed(followed) & COUNTS || unit::walk_x(followed) || unit::walk_z(followed)) {
        view_goes_back(c, followed);
    } else {
        view::wait_steps.set(its_view, WAITS);
    }
}

void rise(CPU* c, u32 superbuddy) {
    constexpr s32 TURNS = 256, RISES = 20;            // in a step
    const u32 its_body = superbuddy + unit::BODY;
    unit::speed_y.set(superbuddy, 0);
    set_flag(unit::body_flags, superbuddy, unit::SPUN);
    clear_flag(unit::body_flags, superbuddy, unit::ON_FOOT);
    unit::facing.set(superbuddy, (s16)((unit::facing(superbuddy) + TURNS) & ANGLE_MASK));
    unit::y.set(superbuddy, (s16)(unit::y(superbuddy) - RISES));

    const StackRoom at_its_feet(c, position::SIZE);
    const u32 place = at_its_feet.address();
    shots::copy_place(place, its_body + body::POSITION);
    position::y.set(place, (s16)(position::y(place) + body::pillar_height(its_body) / 2));
    call_game(c, ROUTINE_EFFECT_AT, TRAIL, place);
}

void shout_once(CPU* c, u32 superbuddy) {
    constexpr s16 HIGH_UP = -256;                     // up is negative
    constexpr u32 SHOUT = 31;
    if (unit::y(superbuddy) >= HIGH_UP || unit::has_shouted(superbuddy)) return;
    say(c, superbuddy, SHOUT);
    unit::has_shouted.set(superbuddy, 1);
}

}  // namespace

// ENG 80066578 (superbuddy on its way into the battle) -> 1: it is in it. High enough it lets itself fall.
// When its team has no unit in view the game does not say that it has arrived; it is in the battle all the same
u32 superbuddy_arrive(CPU* c) {
    const u32 superbuddy = c->r[4];
    if (height_over_ground(c, superbuddy) > FLIES_UP_TO) {
        clear_flag(unit::body_flags, superbuddy, unit::SPUN);
        call_game(c, ROUTINE_BACK_IN_PLACE, superbuddy);
        clear_flag(unit::state_flags, superbuddy, unit::JUST_BORN | unit::HELPLESS);
        set_flag(unit::body_flags, superbuddy, unit::JUMPED);
        const u32 followed = call_game(c, ROUTINE_UNIT_IN_VIEW, unit::team(superbuddy));
        if (!followed) return 0;
        view_goes_back_from(c, superbuddy, followed);
        return 1;
    }
    if (const u32 followed = call_game(c, ROUTINE_UNIT_IN_VIEW, unit::team(superbuddy))) show_arrival(c, superbuddy, followed);
    rise(c, superbuddy);
    shout_once(c, superbuddy);
    return 0;
}

// ENG 80066498 (superbuddy): its step. It never falls faster than it can glide
void superbuddy_step(CPU* c) {
    constexpr s16 FALLS_AT_MOST = 5120;
    const u32 superbuddy = c->r[4];
    const bool flies = !unit::vehicle(superbuddy) && !(unit::effect_flags(superbuddy) & unit::TELEPORTS) &&
                       !(unit::state_flags(superbuddy) & unit::JUST_BORN);
    if (flies && unit::speed_y(superbuddy) > FALLS_AT_MOST) unit::speed_y.set(superbuddy, FALLS_AT_MOST);
    call_game(c, ROUTINE_TURN, superbuddy);
}

// ENG 80066DCC (superbuddy) -> not 0: it goes up, and which move its legs do (activity). Each push is as strong as a jump at
// the ground and less and less up to the height a jump reaches; higher than that it only breaks its fall
u32 superbuddy_hop(CPU* c) {
    constexpr s32 STEPS_TOGETHER = 10, WHOLE = 128, SLOW_FALL = 63, PUSHED_UP = 632;
    constexpr u32 FLIES = 1;                          // no move of its own
    const u32 superbuddy = c->r[4];
    const s32 jump = unit_type::jump(unit::type(superbuddy)), jump_squared = jump * jump;
    const s32 room_above = jump_squared / 2 - height_over_ground(c, superbuddy) * STEPS_TOGETHER;
    const s32 share = jump_squared ? room_above * WHOLE / jump_squared : 0;
    const s32 speed = unit::speed_y(superbuddy);
    if (share > 0) unit::speed_y.set(superbuddy, (s16)(speed + share * jump));
    else if (speed < 0) unit::speed_y.set(superbuddy, (s16)(speed / 2 < -SLOW_FALL ? speed / 2 : 0));
    unit::thrown_y.set(superbuddy, (u16)(unit::thrown_y(superbuddy) - PUSHED_UP));
    set_flag(unit::body_flags, superbuddy, unit::IN_AIR | unit::JUMPED);
    clear_flag(unit::body_flags, superbuddy, unit::ON_THING | unit::ON_FOOT);

    u32 move = 0;
    if (unit::speed_x(superbuddy) || unit::speed_z(superbuddy)) move = FLIES;
    // the game means its height here, and takes how far it is from the middle of the map
    else if (unit::x(superbuddy) >= (s32)call_game(c, ROUTINE_GROUND_HEIGHT, unit::x.at(superbuddy))) move = activity::JUMP;
    say(c, superbuddy, EFFORT);
    return move;
}

// ENG 800669E4 (superbuddy that carries something): puts that in its hand
void superbuddy_hold_load(CPU* c) {
    hide_load_while_looking(c->r[4]);
    hold_load(c, c->r[4], IN_ONE_HAND);
}

// ENG 80066518 and 80066FE4 (superbuddy or ghost): it dies, and what it has in its hands is gone with it
void die_with_weapon(CPU* c) {
    const u32 one = c->r[4];
    if (const u32 its_weapon = unit::in_hand(one)) {
        end_for_good(c, its_weapon);
        unit::in_hand.set(one, 0);
    }
    call_game(c, ROUTINE_DIE, one);
}

}  // namespace species
