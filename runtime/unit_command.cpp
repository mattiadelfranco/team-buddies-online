// unit_command.cpp - the rewrite's units family: who steers a unit, and what its button for shots (square) does when it
// does not shoot.
#include "game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_UNTIE = ra(0x80074B50u);           // (who points, at what)
const u32 ROUTINE_FIRE_VEHICLE = ra(0x800F4D78u);    // (vehicle, unit): if it is the unit at its gun, that shoots
const u32 ROUTINE_THROW_UNIT = ra(0x8005E174u);      // (unit, the one it holds up)
const u32 ROUTINE_GRAB = ra(0x8005B35Cu);            // (unit, another): that is the one it holds up now, 0 none
const u32 ROUTINE_TURN_BODY = ra(0x80081318u);       // (a body, three angles)
const u32 ROUTINE_SOUND = ra(0x800402E0u);           // (which, -> where, how loud)
const u32 ROUTINE_CLEAR_MIND = ra(0x800CCED8u);      // (a mind, 1: its paths too)
const u32 ROUTINE_SET_ATTITUDE = ra(0x800CCD58u);      // (a mind, an attitude, for how many steps)

// ---------------------------------------------------------------- the game's numbers
constexpr u32 NO_AMMUNITION_SOUND = 12, LOUDEST = 4095;
constexpr u32 THROW_SPEED = 80;
constexpr s32 THROW_UPWARDS = -60;

// the moves these begin, in the bits of unit::busy
constexpr u16 MOVE_LIFT = 0x0020;                    // it picks up what it now carries
constexpr u16 MOVE_BLOW = 0x1000;                    // a placed unit's: it strikes instead

// how the computer fights with a unit
constexpr u32 PLAIN_ATTITUDE = 0, PLAYERS_ATTITUDE = 5, ARMAGEDDON_ATTITUDE = 6;
constexpr u32 ATTITUDE_LASTS = 75;                     // three seconds
constexpr u32 ARMAGEDDON_BARREL = 11;                // the weapon that takes everyone near with it
constexpr u32 GUN_FRENZY = 65, SHIELD = 68;          // power-ups, as toys

// ---------------------------------------------------------------- with something in its arms
void forget_carried(u32 buddy) {
    unit::carries.set(buddy, 0);
    unit::holds_up.set(buddy, 0);
    clear_vector(buddy + unit::CARRIED_AT);
}

void throw_carried(CPU* c, u32 buddy) {
    const u32 carried = unit::carries(buddy);
    if (crate::flags(carried) & crate::BALL) crate::flags.set(carried, crate::flags(carried) | crate::LIT);
    c->r[6] = THROW_SPEED;
    c->r[7] = (u32)THROW_UPWARDS;
    call_own(c, carried, own_routine::THROW, (u16)unit::facing(buddy));
    call_game(c, ROUTINE_UNTIE, buddy, unit::carries(buddy));
    forget_carried(buddy);
}

// Straightens what it carries and puts it down -> the move for it
u16 put_down_carried(CPU* c, u32 buddy) {
    clear_vector(unit::carries(buddy) + unit::ANGLES);
    const u32 carried = unit::carries(buddy);
    call_game(c, ROUTINE_TURN_BODY, carried + thing::BODY, carried + unit::ANGLES);
    return (u16)call_own(c, buddy, own_routine::PUT_DOWN);
}

// ---------------------------------------------------------------- with its hands free
void use_up_press(u32 buddy) { unit::state.set(buddy, unit::state(buddy) | unit::PRESS_USED); }

void throw_held_unit(CPU* c, u32 buddy) {
    call_game(c, ROUTINE_THROW_UNIT, buddy, unit::grabbed(buddy));
    call_game(c, ROUTINE_GRAB, buddy, 0);
    use_up_press(buddy);
}

bool lacks_ammunition(u32 buddy) {
    if (!(unit::state_flags(buddy) & unit::ARMS_SHOWN)) return false;
    const u32 weapon = unit::in_hand(buddy);
    return weapon && unit::ammunition(buddy) < weapon_type::per_shot(weapon::type(weapon));
}

// It looks for a crate to pick up, unless its aim has just come back from a target: then the press is for a shot
u16 press_with_free_hands(CPU* c, u32 buddy) {
    if (!unit::grabbed(buddy) && !(unit::state(buddy) & unit::LOOKS_AHEAD) && call_own(c, buddy, own_routine::LIFT)) {
        use_up_press(buddy);
        return unit::carries(buddy) ? MOVE_LIFT : MOVE_BLOW;
    }
    if (unit::grabbed(buddy)) {
        throw_held_unit(c, buddy);
    } else if (lacks_ammunition(buddy)) {
        c->r[6] = LOUDEST;
        call_game(c, ROUTINE_SOUND, NO_AMMUNITION_SOUND, unit::x.at(buddy));
    }
    return 0;
}

// In the air a Buddy throws what it carries, on the ground it puts it down
u16 press_with_full_hands(CPU* c, u32 buddy) {
    use_up_press(buddy);
    if (unit::body_flags(buddy) & unit::IN_AIR && call_own(c, buddy, own_routine::SORT) == SORT_BUDDY) {
        throw_carried(c, buddy);
        return 0;
    }
    return put_down_carried(c, buddy);
}

// ---------------------------------------------------------------- who steers it
u32 weapon_number(u32 in_hand) { return in_hand ? (u32)weapon::number(weapon::type(in_hand)) : 0xFFFFFFFF; }

u32 attitude_for(u32 buddy) {
    if (weapon_number(unit::in_hand(buddy)) == ARMAGEDDON_BARREL) return ARMAGEDDON_ATTITUDE;
    const u32 powerup = powerup_slot(buddy, GUN_FRENZY, SHIELD);   // the port keeps more than one (powerup_set.cpp)
    return powerup == GUN_FRENZY || powerup == SHIELD ? mind::ON_THE_ATTACK : PLAIN_ATTITUDE;
}

void set_attitude(CPU* c, u32 its_mind, u32 attitude) {
    c->r[6] = ATTITUDE_LASTS;
    call_game(c, ROUTINE_SET_ATTITUDE, its_mind, attitude);
}

void give_to_computer(CPU* c, u32 buddy) {
    const u32 its_mind = buddy + unit::MIND;
    call_game(c, ROUTINE_CLEAR_MIND, its_mind, 1);
    const u32 attitude = attitude_for(buddy);
    set_attitude(c, its_mind, attitude);
    if (attitude != PLAIN_ATTITUDE) mind::attitude_given.set(its_mind, attitude);
}

void give_to_player(CPU* c, u32 buddy) {
    const u32 its_mind = buddy + unit::MIND;
    call_game(c, ROUTINE_CLEAR_MIND, its_mind, 1);
    set_attitude(c, its_mind, PLAYERS_ATTITUDE);
}

}  // namespace

// ---------------------------------------------------------------- the routines
// ENG 8005504C (unit, -> the moves of this step, 16 bits): its button for shots was pressed. What the press does besides
// shooting: a vehicle's gun, throwing or putting down what it carries, picking up a crate, throwing the unit it holds up.
bool unit_press_fire(CPU* c) {
    const u32 buddy = c->r[4], moves = c->r[5];
    if (const u32 the_vehicle = unit::vehicle(buddy)) {
        call_game(c, ROUTINE_FIRE_VEHICLE, the_vehicle, buddy);
        return true;
    }
    const u16 move = unit::carries(buddy) ? press_with_full_hands(c, buddy) : press_with_free_hands(c, buddy);
    if (move) mem_write16(moves, (u16)(mem_read16(moves) | move));
    return true;
}

// ENG 80057FB4 (unit, unit::BY_PLAYER, unit::BY_COMPUTER or 0): who steers it from now on
bool unit_set_control(CPU* c) {
    const u32 buddy = c->r[4], by = c->r[5];
    if (unit::control(buddy) && !by) {
        call_own(c, buddy, own_routine::LEAVE_CONTROL);
        return true;
    }
    unit::control.set(buddy, by);
    if (by == unit::BY_PLAYER) give_to_player(c, buddy);
    else if (by == unit::BY_COMPUTER) give_to_computer(c, buddy);
    return true;
}
