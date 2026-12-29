// unit_round.cpp - the rewrite's units family: all that a unit does in one step of the rules, from its own states over
// what it is told to do to its step over the ground and the move its body makes. Everything it calls is in the other
// unit_*.cpp files or still the game's.
//
// `moves` is what it is asked to do in this step (activity, a bit each): it is gathered on the way and handed to its body
// at the end.
#include "game/battle/crates/big_pad_routines.h"
#include "game/battle/input/input_routines.h"
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/stack_room.h"
#include "game/battle/memory/lists.h"
#include "game/battle/ai/minds.h"
#include "game/battle/camera/view_camera.h"
#include "game/battle/map/ground.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/vehicles/vehicles.h"
#include "game/battle/weapons/weapons.h"
#include "units.h"
#include <algorithm>
#include <cstdlib>
#include <initializer_list>

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_LIFE_STEP = ra(0x8005DA30u), ROUTINE_DIZZY_STEP = ra(0x8005D1ECu), ROUTINE_THROWN_STEP = ra(0x8005E2FCu); // (unit)
const u32 ROUTINE_GROUND_NORMAL = ra(0x800A9794u);   // (x, z, -> where to)
const u32 ROUTINE_NEW_MARK = ra(0x80084314u);        // () -> a free place for something small that is drawn, 0 none
const u32 ROUTINE_COLD = ra(0x8008D4ACu);            // (that place, a unit): cold comes off it
const u32 ROUTINE_HEIGHT_UNDER = ra(0x800AB6B0u);    // (-> a place) -> the ground's height there
const u32 ROUTINE_ZONES_AT = ra(0x800EC824u);        // (-> a place, -> where to list them) -> how many of the rules' zones it is in
const u32 ROUTINE_COUNT_IN_ZONE = ra(0x800EC964u);   // (a zone's sensor, unit)

const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)
const u32 STEPS_NOW = ra(0x800BDF98u);               // the steps of the rules since the battle began
const u32 BATTLE_WAITS = ra(0x800C0460u);            // 1: while its only player looks about
const u32 TOYS_OF_PILES = ra(0x8011A328u);           // -> the toy (toy) each thing to build gives, from number 1 on

// ---------------------------------------------------------------- the game's numbers
constexpr u32 SOUND_WEAPON_BUILT = 33, SOUND_VEHICLE_BUILT = 35, SOUND_BUDDY_BUILT = 36;
constexpr u32 TOY_BUDDY = 3;                         // toy::kind
constexpr u32 WALKER = 34;                           // a type of unit: slides nowhere and gets into nothing
constexpr u32 JUMPS_IN_AIR = 39;                     // the type that can jump again in the air
constexpr s32 STANDS_STILL = 64;                     // slower than this it stops at once
constexpr u16 STEPS_TO_COLD = 7;
constexpr u32 COLD_PUFFS = 3;
constexpr u32 PLENTY = 999;
constexpr u32 OUT_OF_CONTROL = unit::SPUN | unit::KNOCKED_OFF | unit::PLANTED;
constexpr s32 FULL_SIZE_AT = -3789;                  // LEAN_UP of a unit that has come back, it began at -3840
constexpr s32 COMES_BACK_ABOVE = 256;
constexpr u16 LAVA = 4;                              // unit::ground
constexpr s16 WHOLE = 4096;

constexpr u32 ORDERS = 576;                          // where in a unit what it is told to do begins

bool on_foot(u32 buddy) { return !unit::vehicle(buddy); }

void add_state(u32 buddy, u16 flag) { unit::state.set(buddy, unit::state(buddy) | flag); }
void drop_state(u32 buddy, u16 flag) { unit::state.set(buddy, unit::state(buddy) & (u16)~flag); }
void add_flag(u32 buddy, u32 flag) { unit::state_flags.set(buddy, unit::state_flags(buddy) | flag); }
void drop_flag(u32 buddy, u32 flag) { unit::state_flags.set(buddy, unit::state_flags(buddy) & ~flag); }

// ---------------------------------------------------------------- what goes on by itself
// Two seconds after its team's crates became something it says what that is, if no other has built since
void tell_toy(CPU* c, u32 buddy) {
    const u8 steps = unit::tell_toy_steps(buddy);
    if (!steps) return;
    const u32 its_team = unit::team(buddy);
    if (team::builder(its_team) != buddy) {
        unit::tell_toy_steps.set(buddy, 0);
        return;
    }
    unit::tell_toy_steps.set(buddy, steps - 1);
    if (steps > 1) return;
    const u32 its_toy = mem_read32(big_pad_toy(TOYS_OF_PILES + (team::build_item(its_team) - 1) * 4));   // more of them with pads of 3 x 3
    switch (toy::kind(its_toy)) {
    case toy::WEAPON: say(c, buddy, SOUND_WEAPON_BUILT); break;
    case toy::VEHICLE: say(c, buddy, SOUND_VEHICLE_BUILT); break;
    case TOY_BUDDY: say(c, buddy, SOUND_BUDDY_BUILT); break;
    }
}

void take_along_sound_and_camera(u32 buddy) {
    if (const u32 sound = unit::long_sound(buddy)) sounds::move(sound, buddy + unit::POSITION);
    const u32 its_view = unit::view(buddy);
    if (its_view && camera::mode(view::camera(its_view)) != camera::LOOKS_AT_FACE) view_ours::set_mode_of_player(its_view);
}

void die_a_step(CPU* c, u32 buddy) {
    if (!(unit::state_flags(buddy) & unit::DYING) || unit::effect_flags(buddy) & unit::TELEPORTS) return;
    call_own(c, buddy, own_routine::DYING_STEP);
    unit::colour.set(buddy, (u16)team::colour(unit::team(buddy)));
    if (unit::state_flags(buddy) & unit::REMOVED) bodies::drop_bell(c, buddy);
}

// All that a unit does while it is on its way by the teleport
void teleport_a_step(CPU* c, u32 buddy) {
    unit::body_flags.set(buddy, unit::body_flags(buddy) & ~(unit::MOVED | unit::TURNED | unit::ON_THING));
    bodies::step_unit_or_vehicle(c, buddy);
    if (unit_carries(buddy)) call_own(c, buddy, own_routine::HOLD_LOAD);
}

bool stands_too_steep(u32 buddy) {
    return terrain::is_too_steep(unit::x(buddy), unit::z(buddy)) && !unit::stands_on(buddy) &&
           !(unit::body_flags(buddy) & (unit::IN_AIR | unit::JUMPED)) && unit_type::number(unit::type(buddy)) != WALKER;
}

// A slow unit whose player does not steer it stands, on each axis by itself; not one on a slope too steep
void slide_or_stand(CPU* c, u32 buddy) {
    call_game(c, ROUTINE_GROUND_NORMAL, unit::x(buddy), unit::z(buddy), unit::slope_x.at(buddy));
    if (stands_too_steep(buddy)) {
        const bool spared = setup::cheats(SETUP) & setup::NO_SLIDING && unit::control(buddy) == unit::BY_PLAYER;
        if (spared) drop_flag(buddy, unit::SLIDING);
        else add_flag(buddy, unit::SLIDING);
        return;
    }
    drop_flag(buddy, unit::SLIDING);
    if (!unit::walk_x(buddy) && std::abs((s32)unit::speed_x(buddy)) < STANDS_STILL) unit::speed_x.set(buddy, 0);
    if (!unit::walk_z(buddy) && std::abs((s32)unit::speed_z(buddy)) < STANDS_STILL) unit::speed_z.set(buddy, 0);
}

void suffer_a_step(CPU* c, u32 buddy) {
    if (const u16 steps = unit::hurt_shown(buddy)) {
        unit::hurt_shown.set(buddy, steps - 1);
        call_own(c, buddy, own_routine::HURT_STEP);
    }
    bodies::step_flash(buddy);
    if (!(unit::body_flags(buddy) & unit::IN_ICE)) return;
    unit::ice_steps.set(buddy, unit::ice_steps(buddy) + 1);
    if (unit::ice_steps(buddy) < STEPS_TO_COLD) return;
    for (u32 i = 0; i < COLD_PUFFS; i++) call_game(c, ROUTINE_COLD, call_game(c, ROUTINE_NEW_MARK), buddy);
    unit::ice_steps.set(buddy, 0);
}

// ---------------------------------------------------------------- what it is told to do
void use_cheats(u32 buddy) {
    if (setup::cheats(SETUP) & setup::FULL_AMMUNITION) bodies::add_ammunition(buddy, PLENTY);
    if (setup::cheats(SETUP) & setup::ALWAYS_HEALTHY) bodies::heal(buddy, PLENTY);
    if (!(setup::cheats(SETUP) & setup::BASE_UNHURT) || !unit::team(buddy)) return;
    const u32 its_pad = team::pad(unit::team(buddy)), base = its_pad ? pad::base_thing(its_pad) : 0;
    if (base) bodies::heal(base, PLENTY);
}

struct Buttons { u16 held, pressed; };

// Its mind first, then its player's pad, which has the last word
Buttons take_orders(CPU* c, u32 buddy) {
    unit::buttons_pressed.set(buddy, (u16)~unit::buttons_held(buddy));   // those not held before, and below held now
    if (!(unit::state_flags(buddy) & unit::HELPLESS)) ai::think(c, buddy + unit::MIND);
    if (unit::control(buddy) == unit::BY_PLAYER && unit::view(buddy) && !(unit::state_flags(buddy) & unit::GONE)) {
        use_cheats(buddy);
        view_ours::read_controller(c, unit::view(buddy), buddy + ORDERS);
        buddy_pick_unit(buddy);                      // the port's click on a Buddy's bar (buddy_pick.cpp)
        mouse_aim_unit(buddy);                       // and its aiming with the mouse (battle_mouse.cpp)
    }
    if (unit::state_flags(buddy) & unit::JUST_BORN) unit::buttons_held.set(buddy, 0);
    unit::buttons_pressed.set(buddy, unit::buttons_pressed(buddy) & unit::buttons_held(buddy));
    return {unit::buttons_held(buddy), unit::buttons_pressed(buddy)};
}

// Its aim has just come back from a target it had: until its player lets go of the button it does not keep its facing
void end_look_ahead(u32 buddy, Buttons& buttons) {
    if (!(unit::state(buddy) & unit::LOOKS_AHEAD) || !on_foot(buddy)) return;
    if (buttons.held & unit::KEEP_FACING) buttons.held &= (u16)~unit::KEEP_FACING;
    else drop_state(buddy, unit::LOOKS_AHEAD);
}

void look_around(CPU* c, u32 buddy, const Buttons& buttons) {
    const bool holds_on = buttons.held & unit::KEEP_FACING && unit::target(buddy) && !(unit::state(buddy) & unit::FACES_FREELY);
    if (!holds_on && unit::control(buddy) == unit::BY_PLAYER) unit_pick_target(c, buddy);
    if (buttons.pressed & unit::NEXT_BUDDY) view::wants_next.set(unit::view(buddy), 1);
    if (on_foot(buddy) && unit_type::number(unit::type(buddy)) != WALKER) unit_look_for_seat(c, buddy);
    const u32 its_view = unit::view(buddy), its_camera = its_view ? view::camera(its_view) : 0;
    if (!its_camera) return;
    unit_look_about(buddy, its_camera, buttons.pressed, buttons.held);
}

// ---------------------------------------------------------------- its buttons
u16 jump(CPU* c, u32 buddy, const Buttons& buttons) {
    if (!(buttons.held & unit::JUMP_BUTTON) || !on_foot(buddy)) return 0;
    if (unit::body_flags(buddy) & OUT_OF_CONTROL || unit::state_flags(buddy) & unit::STUNNED) return 0;
    if (powerup_slot(buddy, toy::HEAVY_BOOTS) == toy::HEAVY_BOOTS) return 0;   // the port keeps more than one (powerup_set.cpp)
    if (unit::body_flags(buddy) & unit::IN_AIR && unit_type::number(unit::type(buddy)) != JUMPS_IN_AIR) return 0;
    return (u16)call_own(c, buddy, own_routine::HOP);
}

// The routine adds to moves in memory
u16 press_fire(CPU* c, u32 buddy, const Buttons& buttons, u16 moves) {
    if (!(buttons.pressed & (unit::FIRE_BUTTON | unit::USE_BUTTON)) || unit::body_flags(buddy) & unit::PLANTED) {
        unit::not_hit_steps.set(buddy, 0);
        return moves;
    }
    const StackRoom place(c, 8);
    mem_write16(place.address(), moves);
    unit_press_fire(c, buddy, place.address());
    return mem_read16(place.address());
}

// A weapon whose shot waits for its move is not fired again before that is over
bool is_busy_with_shot(u32 buddy, u32 in_hand) {
    const u32 attacks = activity::BLOWS | activity::SHOOT;
    return unit::busy(buddy, unit::UPPER) & attacks && weapon_type::flags(weapon::type(in_hand)) & weapon_type::WAITS_FOR_MOVE;
}

bool is_to_shoot(u32 buddy) {
    const u32 in_hand = unit::in_hand(buddy);
    return in_hand && weapon::flags(in_hand) & weapon::SHOWN && !is_busy_with_shot(buddy, in_hand) &&
           !(unit::state_flags(buddy) & unit::TARGET_IN_REACH) && !weapon::fires(in_hand);
}

u16 shoot(CPU* c, u32 buddy) {
    if (unit::state_flags(buddy) & unit::LOOKS_ABOUT || !weapons::may_fire(c, unit::in_hand(buddy)) ||
        unit::held_by(buddy)) return 0;
    bodies::fire(c, buddy);
    return activity::SHOOT;
}

u16 strike(CPU* c, u32 buddy) {
    if (unit::busy(buddy, unit::UPPER) & activity::ATTACKS_ABOVE || unit::busy(buddy, unit::LEGS) & activity::KICK) return 0;
    return on_foot(buddy) ? (u16)call_own(c, buddy, own_routine::BLOW) : 0;
}

// As long as the button is held: a shot, or a blow with a target in reach or without a weapon that could be used
u16 hold_fire(CPU* c, u32 buddy) {
    if (!(unit::state_flags(buddy) & unit::ARMS_SHOWN)) return 0;
    if (unit::state(buddy) & unit::PRESS_USED) {
        if (unit::control(buddy) == unit::BY_COMPUTER) {
            drop_state(buddy, unit::PRESS_USED);
            unit::not_hit_steps.set(buddy, 0);
        }
        return 0;
    }
    if (!on_foot(buddy)) drop_flag(buddy, unit::TARGET_IN_REACH);
    return is_to_shoot(buddy) ? shoot(c, buddy) : strike(c, buddy);
}

void let_go_of_fire(u32 buddy) {
    if (const u32 the_vehicle = unit::vehicle(buddy)) {
        vehicles_ours::stop_shooting(the_vehicle, buddy);
        return;
    }
    drop_state(buddy, unit::PRESS_USED);
    const u32 in_hand = unit::in_hand(buddy);
    if (in_hand && weapon::long_sound(in_hand)) weapon::sound_ends.set(in_hand, 1);
}

u16 act_with_free_hands(CPU* c, u32 buddy) {
    if (call_own(c, buddy, own_routine::OPEN_CRATE)) {
        add_state(buddy, unit::PRESS_USED);
        return 0;
    }
    const u32 near = unit::near_vehicle(buddy);
    if (near && !(unit::body_flags(buddy) & OUT_OF_CONTROL)) {
        unit_get_in(c, buddy, near, (u32)(s32)unit::near_seat(buddy));
    } else if (setup::versus(SETUP)) {
        unit_taunt(c, buddy);
    }
    return 0;
}

// The second button: a vehicle, a crate, the unit it holds up, or only a word to the others
u16 act(CPU* c, u32 buddy, const Buttons& buttons) {
    if (!(buttons.pressed & unit::ACT_BUTTONS) || unit::body_flags(buddy) & unit::PLANTED) return 0;
    if (!on_foot(buddy)) {
        unit_get_out(c, buddy);
        return 0;
    }
    const bool carries = unit_carries(buddy);
    if (unit::grabbed(buddy)) return (u16)call_own(c, buddy, own_routine::BLOW);
    if (!carries) return act_with_free_hands(c, buddy);
    const u32 carried = unit::carries(buddy);
    if (crate::flags(carried) & crate::BALL) crate::flags.set(carried, crate::flags(carried) | crate::LIT);
    return 0;
}

void note_free_facing(u32 buddy, const Buttons& buttons) {
    if (buttons.pressed & unit::KEEP_FACING && !unit::target(buddy)) add_state(buddy, unit::FACES_FREELY);
    if (!(buttons.held & unit::KEEP_FACING)) drop_state(buddy, unit::FACES_FREELY);
}

// ---------------------------------------------------------------- where it walks
bool is_steered(u32 buddy) { return unit::walk_x(buddy) || unit::walk_z(buddy); }

// It goes on looking where it looks: which of its four ways of walking that is
u16 walk_aside(CPU* c, u32 buddy) {
    constexpr u32 ASIDE = 412, ASIDE_ENDS = 1637;    // 36 and 144 degrees away from where it looks
    call_own(c, buddy, own_routine::SIDESTEP);
    const u32 to_left = ((u32)unit::facing(buddy) - unit::walk_angle(buddy)) & ANGLE_MASK;
    if (to_left >= ASIDE && to_left < ASIDE_ENDS) return activity::TO_LEFT;
    if (to_left >= HALF_TURN + ASIDE && to_left < HALF_TURN + ASIDE_ENDS) return activity::TO_RIGHT;
    if (unit_carries(buddy)) return activity::RUN_LADEN;
    // An original defect: a hair to its left this is nearly a whole turn, and it is shown walking backwards. The mouse's
    // aim, which often is there, puts that right for itself
    const u32 to_right = mouse_aim_step(buddy, ((u32)unit::walk_angle(buddy) - unit::facing(buddy)) & ANGLE_MASK);
    return to_right < ASIDE_ENDS ? activity::RUN : activity::BACKWARDS;
}

u16 walk_ahead(CPU* c, u32 buddy) {
    u16 move = 0;
    if (!(unit::effect_flags(buddy) & unit::KEEP_PUSH)) move = unit_carries(buddy) ? activity::RUN_LADEN : activity::RUN;
    call_own(c, buddy, own_routine::STEER);
    return move;
}

u16 walk(CPU* c, u32 buddy, const Buttons& buttons, u16 moves) {
    if (unit::body_flags(buddy) & OUT_OF_CONTROL || !on_foot(buddy) || unit::state_flags(buddy) & unit::CAUGHT ||
        unit::swollen(buddy)) return 0;
    const bool keeps_facing = buttons.held & unit::KEEP_FACING;
    if (keeps_facing && !(unit::state(buddy) & unit::FACES_FREELY)) unit_face_target(buddy);
    if (is_steered(buddy)) return keeps_facing ? walk_aside(c, buddy) : walk_ahead(c, buddy);
    call_own(c, buddy, own_routine::NO_PUSH);
    const bool shows_load = !moves || (keeps_facing && unit::grabbed(buddy));
    return unit_carries(buddy) && shows_load ? activity::STAND_LADEN : 0;
}

// ---------------------------------------------------------------- its step
void blink(u32 buddy) {
    const u16 steps = unit::blink_steps(buddy);
    if (!steps) return;
    const u16 left = steps - 1;
    unit::blink_steps.set(buddy, left);
    const bool seen = !left || left & 2;
    const u32 body = unit::body_flags(buddy);
    unit::body_flags.set(buddy, seen ? body | unit::SHOWN : body & ~unit::SHOWN);
}

void step(CPU* c, u32 buddy, bool fires) {
    mem_write32(buddy + unit::LAST_PLACE, mem_read32(buddy + unit::POSITION));
    mem_write32(buddy + unit::LAST_PLACE + 4, mem_read32(buddy + unit::POSITION + 4));
    blink(buddy);
    if (unit::swollen(buddy)) unit_swollen_step(c, buddy);
    if (on_foot(buddy) && !(unit::state_flags(buddy) & unit::CAUGHT) && !(unit::body_flags(buddy) & unit::PLANTED))
        unit_step(c, buddy);
    if (unit_type::sneaks(unit::type(buddy)) && !fires) bodies::fade_away(buddy);
    bodies::step_unit_or_vehicle(c, buddy);
    if (!on_foot(buddy)) return;
    if (unit::ground(buddy) != LAVA) drop_flag(buddy, unit::IN_LAVA);
    if (!unit::stands_on(buddy) && unit::ground(buddy)) unit_feel_ground(c, buddy);
}

// ---------------------------------------------------------------- its body
void move_body(CPU* c, u32 buddy, u16 moves, u16 held) {
    if (unit::body_flags(buddy) & unit::PLANTED) return;
    if (unit::state_flags(buddy) & unit::HELPLESS) moves = 0;
    unit_ask_moves(buddy, moves);
    unit_animate(c, buddy);
    held &= (u16)mouse_aim_pose(buddy);
    if (unit_carries(buddy)) {
        call_own(c, buddy, own_routine::HOLD_LOAD);
        if (const u32 target = unit::target(buddy)) {
            lists::watch_once_less(buddy, target);
            unit::target.set(buddy, 0);
            unit::aim_returns.set(buddy, 1);
        }
    }
    if (!(unit::state(buddy) & unit::FACES_FREELY)) call_own(c, buddy, own_routine::AIM, held & unit::KEEP_FACING ? 1 : 0);
}

void copy_turn(u32 from, u32 to) {
    constexpr u32 TURN_BYTES = 20;                   // 3 x 3 numbers of 16 bits, and the two bytes after them
    for (u32 i = 0; i < TURN_BYTES; i += 4) mem_write32(to + i, mem_read32(from + i));
}

// In a vehicle its body is turned as it is itself, and its arms are not tilted
void sit_straight(u32 buddy) {
    copy_turn(unit::turned.at(buddy, 0), unit::body_turn.at(buddy, 0));
    for (u32 row = 0; row < 3; row++)
        for (u32 column = 0; column < 3; column++) unit::aim_tilt.set(buddy, row * 3 + column, row == column ? WHOLE : 0);
}

void ride(u32 buddy) {
    if (on_foot(buddy)) return;
    sit_straight(buddy);
    if (const u32 in_hand = unit::in_hand(buddy)) copy_turn(unit::turned.at(buddy, 0), in_hand + weapon::TURN);
    drop_flag(buddy, unit::AIM_POSSIBLE | unit::AIM_ARRIVED | unit::TARGET_IN_REACH);
}

// One that comes back into the battle grows out of the ground, a little in each step, and hops up at the end
void come_back(CPU* c, u32 buddy) {
    unit::lean.set(buddy, unit::LEAN_UP, unit::lean(buddy, unit::LEAN_UP) + 1);
    if (unit::lean(buddy, unit::LEAN_UP) < FULL_SIZE_AT) return;
    unit::body_flags.set(buddy, unit::body_flags(buddy) & ~unit::PLANTED);
    unit::y.set(buddy, (s16)(call_game(c, ROUTINE_HEIGHT_UNDER, buddy + unit::POSITION) - COMES_BACK_ABOVE));
    unit::speed_y.set(buddy, 0);
    unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::JUMPED);
}

// Pulled out of shape its picture swings back like a spring that loses half its speed each time it passes the middle
void swing_back(u32 buddy, u32 axis) {
    constexpr s32 HARDNESS = 8, AT_REST = 32;
    s16 lean = unit::lean(buddy, axis), speed = unit::lean_speed(buddy, axis);
    if (!lean && !speed) return;
    const bool pulled = lean != 0, below = lean < 0;
    if (pulled) speed = (s16)(speed + (below ? std::max(-lean / HARDNESS, 1) : -std::max(lean / HARDNESS, 1)));
    lean = (s16)(lean + speed);
    const bool passed_middle = pulled && (below ? lean >= 0 : lean <= 0);
    if (passed_middle) speed /= 2;
    if (std::abs((s32)lean) < AT_REST && std::abs((s32)speed) < AT_REST) lean = speed = 0;
    unit::lean.set(buddy, axis, lean);
    unit::lean_speed.set(buddy, axis, speed);
}

// With the rocket boots it leans the way it goes; `sign` -1 takes that away again before the picture swings back
void lean_with_step(u32 buddy, s32 sign) {
    constexpr s32 STRENGTH = 16;
    if (powerup_slot(buddy, toy::ROCKET_BOOTS) != toy::ROCKET_BOOTS) return;
    const u32 before = buddy + unit::LAST_PLACE;
    const s32 way_x = unit::x(buddy) - position::x(before), way_z = unit::z(buddy) - position::z(before);
    unit::lean.set(buddy, unit::LEAN_X, (s16)(unit::lean(buddy, unit::LEAN_X) + sign * way_x * STRENGTH));
    unit::lean.set(buddy, unit::LEAN_Z, (s16)(unit::lean(buddy, unit::LEAN_Z) + sign * way_z * STRENGTH));
}

void shape_picture(CPU* c, u32 buddy) {
    if (unit::body_flags(buddy) & unit::PLANTED) return come_back(c, buddy);
    lean_with_step(buddy, -1);
    for (const u32 axis : {unit::LEAN_X, unit::LEAN_Z, unit::LEAN_UP}) swing_back(buddy, axis);
    lean_with_step(buddy, 1);
}

// The zones of the match's rules it is in, the last first. The game has room to list two; from the third on they are
// listed in the port's own place
void count_in_zones(CPU* c, u32 buddy) {
    const StackRoom room(c, 2 * 4);
    const u32 zones = room.address();
    for (u32 left = call_game(c, ROUTINE_ZONES_AT, buddy + unit::POSITION, zones) & 0xFFFF; left; left--)
        call_game(c, ROUTINE_COUNT_IN_ZONE, mem_read32(zone_here_place(zones, (left - 1) * 4)), buddy);
}

// ---------------------------------------------------------------- the whole of it
u16 use_buttons(CPU* c, u32 buddy, const Buttons& buttons) {
    u16 moves = jump(c, buddy, buttons);
    moves = press_fire(c, buddy, buttons, moves);
    if (buttons.held & unit::FIRE_BUTTON && !(unit::body_flags(buddy) & unit::PLANTED)) moves |= hold_fire(c, buddy);
    else let_go_of_fire(buddy);
    moves |= act(c, buddy, buttons);
    note_free_facing(buddy, buttons);
    return moves;
}

void one_round(CPU* c, u32 buddy) {
    tell_toy(c, buddy);
    take_along_sound_and_camera(buddy);
    if (!on_foot(buddy) && vehicle::off_map(unit::vehicle(buddy))) return sit_straight(buddy);

    const u32 body = unit::body_flags(buddy);
    if (!(body & (unit::JUMPED | unit::ON_FOOT)) && !(unit::state_flags(buddy) & unit::CAUGHT))
        unit::body_flags.set(buddy, body | unit::JUMPED | unit::ON_FOOT);
    die_a_step(c, buddy);
    for (const u32 routine : {ROUTINE_LIFE_STEP, ROUTINE_DIZZY_STEP, ROUTINE_THROWN_STEP}) call_game(c, routine, buddy);
    if (mem_read32(BATTLE_WAITS)) {
        unit_look_while_waiting(c, buddy);
        return;
    }
    if (unit::effect_flags(buddy) & unit::TELEPORTS) return teleport_a_step(c, buddy);
    slide_or_stand(c, buddy);
    suffer_a_step(c, buddy);

    Buttons buttons = take_orders(c, buddy);
    unit_hold_step(c, buddy, buttons.pressed);
    if (buttons.pressed) unit::last_press.set(buddy, mem_read32(STEPS_NOW));
    end_look_ahead(buddy, buttons);
    look_around(c, buddy, buttons);
    u16 moves = use_buttons(c, buddy, buttons);
    moves |= walk(c, buddy, buttons, moves);

    step(c, buddy, buttons.held & unit::FIRE_BUTTON);
    move_body(c, buddy, moves, buttons.held);
    ride(buddy);
    shape_picture(c, buddy);
    count_in_zones(c, buddy);
}

}  // namespace

// All it does in one step of the rules, except for what it bumps into (unit_turn, which calls this)
void unit_round(CPU* c, u32 buddy) {
    one_round(c, buddy);
    mouse_aim_unit_end(c);                           // a routine of ours has to do itself what the port hooks to its end
}

// ---------------------------------------------------------------- still called by their addresses
void unit_round(CPU* c) { unit_round(c, c->r[4]); }   // ENG 80055600
