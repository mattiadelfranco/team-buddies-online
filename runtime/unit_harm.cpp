// unit_harm.cpp - the rewrite's units family: a unit's life, what takes from it and what gives it back, and how blows stun it.
#include "game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_HEAL = ra(0x80075FD0u);            // (a thing, how much life it gets back)
const u32 ROUTINE_UNTIE = ra(0x80074B50u);           // (who points, at what)
const u32 ROUTINE_BACK_IN_PLACE = ra(0x80076970u);   // (a unit): if it was launched it is not any more
const u32 ROUTINE_NEW_MARK = ra(0x80084314u);        // () -> a free place for a mark on the screen, 0 none
const u32 ROUTINE_SHOW_STAR = ra(0x8008DAC0u);       // (a mark, a unit, at what angle round its head)
const u32 STARS_OF_TEAMS = ra(0x8004B394u) + 50;     // how strong each of the first four teams is, a u16 each

// ---------------------------------------------------------------- the game's numbers
constexpr u32 HURT_SHOWN_STEPS = 250;                // ten seconds
constexpr s32 LIFE_UNIT = 64;                        // of unit::life_to_come
constexpr u32 STARS_EVERY = 6;                       // steps
constexpr u32 STARS_APART = 682;                     // six round its head, and a seventh just before the first again
constexpr u32 LET_FALL_SPEED = 80;

// Some types get better by themselves -> life in a step, in 64ths
s32 own_recovery(u32 type) {
    switch (type) {
    case 3: return 3;                                // medics
    case 41: return 6;
    case 58: case 59: case 60: case 61: return 175;
    }
    return 0;
}

void let_crate_fall(CPU* c, u32 buddy) {
    c->r[6] = LET_FALL_SPEED;
    c->r[7] = 0;
    call_own(c, unit::carries(buddy), own_routine::THROW, (u16)unit::facing(buddy));
    call_game(c, ROUTINE_UNTIE, buddy, unit::carries(buddy));
    unit::carries.set(buddy, 0);
    unit::holds_up.set(buddy, 0);
    clear_vector(buddy + unit::CARRIED_AT);
}

void stun(CPU* c, u32 buddy) {
    unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::STUNNED);
    unit::stunned_steps.set(buddy, unit_type::stun_steps(unit::type(buddy)));
    call_own(c, buddy, own_routine::NO_PUSH);
    unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::IN_AIR | unit::JUMPED);
    if (unit::carries(buddy) && call_own(c, buddy, own_routine::SORT) == SORT_BUDDY) let_crate_fall(c, buddy);
}

void come_round(CPU* c, u32 buddy) {
    unit::state_flags.set(buddy, unit::state_flags(buddy) & ~unit::STUNNED);
    unit::body_flags.set(buddy, unit::body_flags(buddy) & ~unit::SPUN);
    call_game(c, ROUTINE_BACK_IN_PLACE, buddy);
    unit::dizzy.set(buddy, 0);
}

void stay_stunned(CPU* c, u32 buddy) {
    const u16 left = (u16)(unit::stunned_steps(buddy) - 1);
    unit::stunned_steps.set(buddy, left);
    if (!left) come_round(c, buddy);
    else unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::SPUN);
    if (unit::stunned_steps(buddy) % STARS_EVERY) return;
    for (u32 angle = 0; angle <= (u32)ANGLE_MASK; angle += STARS_APART) {
        const u32 mark = call_game(c, ROUTINE_NEW_MARK);
        c->r[6] = angle;
        call_game(c, ROUTINE_SHOW_STAR, mark, buddy);
    }
}

}  // namespace

// ---------------------------------------------------------------- the routines
// ENG 8005B54C (unit, how much) -> 1: that was more than the life it had left. A strong team's units take less
bool unit_take_harm(CPU* c) {
    const u32 buddy = c->r[4];
    u32 harm = powerup_damage(buddy, c->r[5]);
    if (call_own(c, buddy, own_routine::SORT) == SORT_BUDDY) {
        const u32 number = team::number(unit::team(buddy)), stars = team_stars(number, mem_read16(STARS_OF_TEAMS + 2 * number));
        if (stars) harm /= stars + 1;
        if (stars && !harm) harm = 1;
    }
    const s16 hurt = (s16)(unit::hurt(buddy) + harm), life = unit::life(buddy);
    unit::hurt.set(buddy, hurt > life ? life : hurt);
    unit::hurt_shown.set(buddy, HURT_SHOWN_STEPS);
    c->r[2] = hurt > life;
    return true;
}

// ENG 8005D1EC (unit): one step of being dizzy: too much of it stuns the unit, a little wears off
bool unit_dizzy_step(CPU* c) {
    const u32 buddy = c->r[4], type = unit::type(buddy);
    if (unit::dizzy(buddy) >= unit_type::stun_limit(type) && !(unit::state_flags(buddy) & unit::STUNNED)) stun(c, buddy);
    if (unit::state_flags(buddy) & unit::STUNNED) stay_stunned(c, buddy);
    const u32 dizzy = unit::dizzy(buddy), recovery = unit_type::stun_recovery(type);
    unit::dizzy.set(buddy, (u16)(dizzy < recovery ? 0 : dizzy - recovery));
    return true;
}

// ENG 8005DA30 (unit): one step of its life: what is on its way to it or from it arrives, a whole one at a time
bool unit_life_step(CPU* c) {
    const u32 buddy = c->r[4];
    const s32 recovery = own_recovery(unit_type::number(unit::type(buddy)));
    unit::life_to_come.set(buddy, (s16)(unit::life_to_come(buddy) + recovery));
    while (unit::life_to_come(buddy) > LIFE_UNIT) {
        call_game(c, ROUTINE_HEAL, buddy, 1);
        unit::life_to_come.set(buddy, (s16)(unit::life_to_come(buddy) - LIFE_UNIT));
    }
    while (unit::life_to_come(buddy) < -LIFE_UNIT) {
        call_own(c, buddy, own_routine::TAKE_HARM, 1);
        unit::life_to_come.set(buddy, (s16)(unit::life_to_come(buddy) + LIFE_UNIT));
    }
    return true;
}
