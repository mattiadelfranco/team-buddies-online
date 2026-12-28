// unit_hold.cpp - the rewrite's units family: a unit that catches another and holds it up, how that one gets free, and what
// becomes of it when it is thrown.
#include "game_records.h"
#include "units.h"
#include <cstdlib>

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_TIE = ra(0x800725A4u), ROUTINE_UNTIE = ra(0x80074B50u); // (who points, at what)
const u32 ROUTINE_IS_ALLY = ra(0x800799C0u);         // (a team, a unit) -> not 0: the unit is of a team on its side
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);        // (x, z) -> the angle of that direction
const u32 ROUTINE_BACK_IN_PLACE = ra(0x80076970u);   // (a unit): if it was launched it is not any more
const u32 ROUTINE_SHOW_AGAIN = ra(0x800779A8u);      // (a thing): it was invisible and comes in sight in a ring of puffs
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800A91BCu);   // (-> a place) -> the ground's height there
const u32 ROUTINE_BODY_SIZE = ra(0x80081428u);       // (a body) -> how big it is across
const u32 ROUTINE_RANDOM = ra(0x80020984u);
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);       // () -> a free place for a spark, 0 none
const u32 ROUTINE_SHOW_SPARK = ra(0x80087574u);      // (a spark, -> from where, -> to where, how bright, how long, 0)
const u32 ROUTINE_CLEAR_MIND = ra(0x800CCED8u);      // (a mind, 1: its paths too)
const u32 ROUTINE_SET_ATTITUDE = ra(0x800CCD58u);    // (a mind, an attitude, for how many steps)
const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type)
const u32 STEPS_NOW = ra(0x800BDF98u);               // the steps of the rules since the battle began

// ---------------------------------------------------------------- the game's numbers
constexpr u32 LET_FALL_SPEED = 80;                   // a crate, when the one that carried it is caught
constexpr s32 LET_FALL_UPWARDS = -60;
constexpr u32 LIGHT_THROW_STRENGTH = 100;            // how fast the types below fly, whoever throws them
constexpr u32 SWOLLEN_MORE = 256;                    // pumped up more than this a unit flies further from a medic's hands
constexpr u32 STARTLED_ATTITUDE = 1, STARTLED_STEPS = 75;
constexpr u32 HOLD_STEPS = 76;                       // three seconds, then the one that is held up gets free
constexpr u32 LUCKY_BELOW = 21;                      // of 4096: the computer's units get free by chance
constexpr u32 THROWN_STEPS = 38;                     // so long sparks or spinning last
constexpr u32 SPIN = 450;                            // the angle of one step
constexpr u32 DIZZY_UNIT = 64;                       // a type's stun_limit is counted in these here
constexpr u32 CAUGHT_VOICE = 60;
constexpr u32 JUMP_BUTTON = 0x04;                    // a press of it does not count as doing something while it holds one up

// types of unit
constexpr u32 COMMANDO = 0, OTHER_COMMANDO = 36, MEDIC = 3, OTHER_MEDIC = 41, SUPERBUDDY = 5, OTHER_SUPERBUDDY = 39;
constexpr u32 CYBORG = 31, OTHER_CYBORG = 38;
constexpr u32 CRIES_WHEN_CAUGHT = 58, ALSO_CRIES_WHEN_CAUGHT = 22;

u32 type_number(u32 buddy) { return unit_type::number(unit::type(buddy)); }

// Eight types fly further than others, and think anew when they are let go
bool is_light(u32 type) {
    switch (type) {
    case 13: case 22: case 26: case 32: case 58: case 59: case 60: case 61: return true;
    }
    return false;
}

void set_flags(const Field<u32>& flags, u32 buddy, u32 on, u32 off = 0) { flags.set(buddy, (flags(buddy) & ~off) | on); }

// ---------------------------------------------------------------- caught and let go
void let_crate_fall(CPU* c, u32 buddy) {
    fling_carried(c, buddy, LET_FALL_SPEED, LET_FALL_UPWARDS);
    call_game(c, ROUTINE_UNTIE, buddy, unit::carries(buddy));
    unit::carries.set(buddy, 0);
    unit::holds_up.set(buddy, 0);
}

void stop(u32 buddy) {
    clear_vector(unit::speed_x.at(buddy));
    clear_vector(unit::thrown_x.at(buddy));
    unit::pace.set(buddy, 0);
}

u32 strength_of_throw(u32 holder, u32 held) {
    u32 strength = unit_type::throw_strength(unit::type(holder));
    if (!(unit::body_flags(holder) & unit::IN_AIR) && is_light(type_number(held))) strength = LIGHT_THROW_STRENGTH;
    const u32 swollen = unit::swollen(held), type = type_number(holder);
    if (swollen > SWOLLEN_MORE && (type == MEDIC || type == OTHER_MEDIC)) strength = strength * swollen >> 9;
    return strength;
}

// It flies off the way its holder looks
void fly_from_hands(u32 holder, u32 held) {
    const Flat ahead = direction_at((u32)unit::facing(holder));
    const u32 strength = strength_of_throw(holder, held);
    unit::thrown_x.set(held, (u16)((strength * (u32)ahead.x) >> 11));
    unit::thrown_y.set(held, (u16)(0 - strength));
    unit::thrown_z.set(held, (u16)((strength * (u32)ahead.z) >> 11));
    mem_write32(held + unit::ANGLES, mem_read32(holder + unit::ANGLES));
    mem_write32(held + unit::ANGLES + 4, mem_read32(holder + unit::ANGLES + 4));
    set_flags(unit::body_flags, held, unit::IN_AIR | unit::JUMPED | unit::SPUN);
}

void think_anew(CPU* c, u32 buddy) {
    call_game(c, ROUTINE_CLEAR_MIND, buddy + unit::MIND, 1);
    c->r[6] = STARTLED_STEPS;
    call_game(c, ROUTINE_SET_ATTITUDE, buddy + unit::MIND, STARTLED_ATTITUDE);
}

void set_free(CPU* c, u32 buddy, u32 old_holder) {
    unit::struggle.set(buddy, 0);
    set_flags(unit::state_flags, buddy, 0, unit::CAUGHT | unit::HELPLESS);
    set_flags(unit::body_flags, buddy, unit::ON_FOOT | unit::JUMPED);
    if (old_holder) fly_from_hands(old_holder, buddy);
    if (is_light(type_number(buddy))) think_anew(c, buddy);
}

// Who holds it up from now on, 0: nobody, it is let go. Whom it held up itself is let go in any case
void set_holder(CPU* c, u32 buddy, u32 holder) {
    if (holder && unit::carries(buddy)) let_crate_fall(c, buddy);
    const u32 old_holder = unit::held_by(buddy);
    stop(buddy);
    if (old_holder) call_game(c, ROUTINE_UNTIE, buddy, old_holder);
    if (holder) {
        set_flags(unit::state_flags, buddy, unit::CAUGHT | unit::HELPLESS);
        call_game(c, ROUTINE_TIE, buddy, holder);
        set_flags(unit::body_flags, buddy, 0, unit::ON_FOOT);
    } else {
        set_free(c, buddy, old_holder);
    }
    unit::held_by.set(buddy, holder);
    if (const u32 its_own = unit::grabbed(buddy)) {
        set_holder(c, its_own, 0);
        call_game(c, ROUTINE_UNTIE, buddy, unit::grabbed(buddy));
        unit::grabbed.set(buddy, 0);
    }
    unit::held_since.set(buddy, mem_read32(STEPS_NOW));
}

void cry(CPU* c, u32 buddy) {
    const u32 type = (u16)type_number(buddy);
    if (type != CRIES_WHEN_CAUGHT && type != ALSO_CRIES_WHEN_CAUGHT) return;
    say(c, buddy, CAUGHT_VOICE);
}

}  // namespace

// It catches the other, 0 none, and lets go the one it had
void grab(CPU* c, u32 buddy, u32 other) {
    const u32 before = unit::grabbed(buddy);
    if (other == before) return;
    if (unit_type::never_grabs(unit::type(buddy))) other = 0;
    if (other && (other == unit::held_by(buddy) || unit::state_flags(other) & unit::CAUGHT)) return;
    if (before) {
        set_holder(c, before, 0);
        call_game(c, ROUTINE_UNTIE, buddy, unit::grabbed(buddy));
    }
    if (other && !(unit::state_flags(other) & unit::GONE)) {
        call_game(c, ROUTINE_TIE, buddy, other);
        set_holder(c, other, buddy);
        cry(c, other);
    } else {
        other = 0;
        unit::gait_number.set(buddy, 0);
    }
    unit::grabbed.set(buddy, other);
    unit::held_since.set(buddy, mem_read32(STEPS_NOW));
}

namespace {

// ---------------------------------------------------------------- getting free
void break_free(CPU* c, u32 buddy) {
    set_flags(unit::body_flags, buddy, unit::JUMPED);
    grab(c, unit::held_by(buddy), 0);
    set_flags(unit::state_flags, buddy, 0, unit::CAUGHT);
}

void struggle_of_computer(CPU* c, u32 buddy) {
    const bool lucky = (call_game(c, ROUTINE_RANDOM) & ANGLE_MASK) < LUCKY_BELOW;
    if (!lucky || unit::state_flags(buddy) & unit::STUNNED) return;
    grab(c, unit::held_by(buddy), 0);
    set_flags(unit::state_flags, buddy, 0, unit::CAUGHT);
    set_flags(unit::body_flags, buddy, unit::JUMPED);
}

void lose_ground(u32 buddy) {
    if (const u32 so_far = unit::struggle(buddy)) unit::struggle.set(buddy, so_far - 1);
}

// Its player frees it by pressing buttons fast enough; nothing helps while a medic pumps it up
void struggle_of_player(CPU* c, u32 buddy, bool presses) {
    const u32 holder = unit::held_by(buddy), now = mem_read32(STEPS_NOW);
    if (now - unit::held_since(buddy) >= HOLD_STEPS) {
        break_free(c, buddy);
        return;
    }
    const bool is_pumped = type_number(holder) == MEDIC && unit::busy(holder, unit::UPPER) == activity::BLOW_2;
    if (is_pumped) return;
    const u32 since_press = now - unit::last_press(buddy), pause = unit_type::struggle_pause(unit::type(holder));
    if (presses && since_press < pause) {
        if (unit::struggle(buddy) < unit_type::struggle_presses(unit::type(buddy))) unit::struggle.set(buddy, unit::struggle(buddy) + 1);
        else break_free(c, buddy);
    } else if (presses || since_press > pause) {
        lose_ground(buddy);
    }
}

// ---------------------------------------------------------------- thrown
u32 harm_of_throw(u32 buddy) { return unit_type::blow_damage(mem_read32(UNIT_TYPES + 4 * unit::thrown_by_type(buddy))); }

void mark_thrown(CPU* c, u32 buddy, u32 how, u32 by_type) {
    set_flags(unit::body_flags, buddy, 0, unit::SPUN);
    call_game(c, ROUTINE_BACK_IN_PLACE, buddy);
    unit::thrown_how.set(buddy, how);
    unit::thrown_by_type.set(buddy, by_type);
    unit::thrown_since.set(buddy, mem_read32(STEPS_NOW));
}

// A superbuddy gives it a push of its own besides
void push_away(CPU* c, u32 thrower, u32 thrown) {
    const s16 x = (s16)map_sub16((u16)unit::x(thrown), (u16)unit::x(thrower));
    const s16 z = (s16)map_sub16((u16)unit::z(thrown), (u16)unit::z(thrower));
    const Flat away = direction_at(call_game(c, ROUTINE_ANGLE_OF, (u32)(s32)x, (u32)(s32)z));
    const s32 strength = unit_type::blow_damage(unit::type(thrower));
    unit::thrown_x.set(thrown, (u16)(unit::thrown_x(thrown) + (product(strength, away.x) >> 6)));
    unit::thrown_z.set(thrown, (u16)(unit::thrown_z(thrown) + (product(strength, away.z) >> 6)));
}

// Friends are thrown without harm, and so is one with a shield
void throw_unit(CPU* c, u32 thrower, u32 thrown) {
    const u32 its_team = unit::team(thrown);
    if (its_team == unit::team(thrower) || call_game(c, ROUTINE_IS_ALLY, its_team, thrower)) return;
    if ((s16)powerup_slot(thrown, SHIELD) == SHIELD) return;
    u32 how = 0;
    switch (type_number(thrower)) {
    case COMMANDO: case OTHER_COMMANDO:              // he slams it down
        how = unit::THROWN_DOWN;
        set_holder(c, thrown, thrower);
        set_holder(c, thrown, 0);
        break;
    case CYBORG: case OTHER_CYBORG:
        how = unit::THROWN_IN_SPARKS;
        break;
    case SUPERBUDDY: case OTHER_SUPERBUDDY:
        push_away(c, thrower, thrown);
        how = unit::THROWN_SPINNING;
        break;
    }
    mark_thrown(c, thrown, how, type_number(thrower));
}

// ---------------------------------------------------------------- what being thrown does to it, step by step
void hit_ground(CPU* c, u32 buddy) {
    if (unit::y(buddy) < (s32)call_game(c, ROUTINE_GROUND_HEIGHT, unit::x.at(buddy))) return;   // up is negative
    if (!is_unharmed(buddy)) call_own(c, buddy, own_routine::TAKE_HARM, harm_of_throw(buddy));
    unit::thrown_how.set(buddy, 0);
}

// A place at the edge of a body, `radius` from its middle. The game shifts by a number it meant to add for rounding, the
// other half of the direction, so the place is not where it should be; only a spark is drawn there
void write_spark_end(u32 place, u32 buddy, s32 radius, u32 angle, s32 height_share) {
    const Flat way = direction_at(angle);
    const u32 shift = (u32)(product(radius, way.z) + 12) & 31;
    const u32 its_body = buddy + unit::BODY;
    const s32 aside = product(radius, way.x);
    position::x.set(place, (s16)(body::x(its_body) + ((aside >> shift) >> 12)));
    position::y.set(place, (s16)(unit::y(buddy) - std::abs(way.x) / height_share));
    position::z.set(place, (s16)(body::z(its_body) + (((s32)(0u - (u32)aside) >> shift) >> 12)));
    mem_write16(place + 6, 0);
}

void show_spark(CPU* c, u32 buddy) {
    constexpr u32 FIFTH = 16, SIXTH = 20;            // where a routine finds what does not fit in the registers
    constexpr u32 BRIGHT = 75, LASTS = 2, NARROW = 0x2FF;
    constexpr s32 AROUND = 64, FROM_HEIGHT = 128, TO_HEIGHT = 8;
    const s32 radius = (s16)(call_game(c, ROUTINE_BODY_SIZE, buddy + unit::BODY) + AROUND);
    c->r[29] -= 2 * position::SIZE;
    const u32 from = c->r[29], to = from + position::SIZE;
    const u32 angle = call_game(c, ROUTINE_RANDOM) & ANGLE_MASK;
    const u32 other_angle = angle + (call_game(c, ROUTINE_RANDOM) & NARROW);
    const u32 spark = call_game(c, ROUTINE_NEW_SPARK);
    write_spark_end(to, buddy, radius, angle, TO_HEIGHT);
    write_spark_end(from, buddy, radius, other_angle, FROM_HEIGHT);
    mem_write32(c->r[29] - STACK_FOR_CALL + FIFTH, LASTS);
    mem_write32(c->r[29] - STACK_FOR_CALL + SIXTH, 0);
    c->r[6] = to;
    c->r[7] = BRIGHT;
    call_game(c, ROUTINE_SHOW_SPARK, spark, from);
    c->r[29] += 2 * position::SIZE;
}

bool is_over(u32 buddy) { return mem_read32(STEPS_NOW) - unit::thrown_since(buddy) >= THROWN_STEPS; }

// It loses life at every step, and at the end it is as dizzy as can be
void suffer_sparks(CPU* c, u32 buddy) {
    const bool unharmed = is_unharmed(buddy);
    if (is_over(buddy)) {
        unit::thrown_how.set(buddy, 0);
        if (!unharmed) unit::dizzy.set(buddy, (u16)(unit_type::stun_limit(unit::type(buddy)) * DIZZY_UNIT));
    }
    if (!unharmed) unit::life_to_come.set(buddy, (s16)(unit::life_to_come(buddy) - (s32)harm_of_throw(buddy)));
    show_spark(c, buddy);
}

void spin(CPU* c, u32 buddy) {
    if (is_over(buddy)) {
        unit::thrown_how.set(buddy, 0);
        set_flags(unit::body_flags, buddy, 0, unit::SPUN);
        call_game(c, ROUTINE_BACK_IN_PLACE, buddy);
        call_own(c, buddy, own_routine::NO_PUSH);
        return;
    }
    const s16 facing = (s16)((u32)(unit::facing(buddy) + SPIN) & ANGLE_MASK);
    unit::facing.set(buddy, facing);
    unit::facing_wanted.set(buddy, facing);
    set_flags(unit::body_flags, buddy, unit::SPUN);
}

// ---------------------------------------------------------------- pulled from afar
// Its picture leans the way it is pulled, and a hard pull moves the unit too
void pull(CPU* c, u32 buddy, u32 to, u32 strength) {
    constexpr u32 MOVES_IT = 3801;
    const auto apart = [](s32 from, s32 place) { return (s32)(s16)map_sub16((u32)from, (u32)place); };   // on a big map it could overflow
    const s32 x = apart(unit::x(buddy), position::x(to)), y = apart(unit::y(buddy), position::y(to)), z = apart(unit::z(buddy), position::z(to));
    const Flat away = direction_at(call_game(c, ROUTINE_ANGLE_OF, (u32)x, (u32)z));
    const s16 lean_x = (s16)(product((s32)strength, away.x) >> 12), lean_z = (s16)(product((s32)strength, away.z) >> 12);
    unit::lean.set(buddy, unit::LEAN_X, lean_x);
    unit::lean.set(buddy, unit::LEAN_Z, lean_z);
    if (strength < MOVES_IT) return;
    unit::thrown_x.set(buddy, (u16)(unit::thrown_x(buddy) - lean_x));
    unit::thrown_y.set(buddy, (u16)(unit::thrown_y(buddy) - y));
    unit::thrown_z.set(buddy, (u16)(unit::thrown_z(buddy) - lean_z));
}

}  // namespace

// ---------------------------------------------------------------- the routines
// ENG 8005B09C (unit, another): that one holds it up from now on, 0: it is let go and flies from the hands of the one that did
bool unit_set_holder(CPU* c) {
    set_holder(c, c->r[4], c->r[5]);
    return true;
}

// ENG 8005B35C (unit, another): it catches that one and holds it up, 0: it lets go the one it has
bool unit_grab(CPU* c) {
    grab(c, c->r[4], c->r[5]);
    return true;
}

// ENG 8005D3F0 (unit, the buttons its player has just pressed): one step of holding up another, or of being held up
bool unit_hold_step(CPU* c) {
    const u32 buddy = c->r[4], pressed = c->r[5], held = unit::grabbed(buddy);
    if (held && unit::state_flags(held) & unit::DYING) {
        grab(c, buddy, 0);
    } else if (unit::state_flags(buddy) & unit::CAUGHT) {
        call_game(c, ROUTINE_SHOW_AGAIN, buddy);
        const u32 control = unit::control(buddy);
        if (control == unit::BY_COMPUTER) struggle_of_computer(c, buddy);
        else if (control == unit::BY_PLAYER) struggle_of_player(c, buddy, pressed != 0);
    } else if (held && pressed & ~JUMP_BUTTON) {
        unit::held_since.set(buddy, mem_read32(STEPS_NOW));
    }
    return true;
}

// ENG 8005E174 (unit, the one it throws): what the throw does to that one, which depends on who throws
bool unit_throw(CPU* c) {
    throw_unit(c, c->r[4], c->r[5]);
    return true;
}

// ENG 8005E71C (unit, one of unit::THROWN_..., the type of who threw it)
bool unit_mark_thrown(CPU* c) {
    mark_thrown(c, c->r[4], c->r[5], c->r[6]);
    return true;
}

// ENG 8005E2FC (unit): one step of what being thrown does to it
bool unit_thrown_step(CPU* c) {
    const u32 buddy = c->r[4];
    switch (unit::thrown_how(buddy)) {
    case unit::THROWN_DOWN: hit_ground(c, buddy); break;
    case unit::THROWN_IN_SPARKS: suffer_sparks(c, buddy); break;
    case unit::THROWN_SPINNING: spin(c, buddy); break;
    }
    return true;
}

// ENG 8005E780 (unit, -> to where, how hard): something pulls it
bool unit_pull(CPU* c) {
    pull(c, c->r[4], c->r[5], c->r[6]);
    return true;
}
