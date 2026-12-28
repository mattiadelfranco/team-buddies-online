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
const u32 ROUTINE_SHOW_PAIN = ra(0x8008D1DCu);       // (a mark, a unit, which of the four round its head, how much of it)
const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the battle is decided
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)

// ---------------------------------------------------------------- the game's numbers
constexpr u32 HURT_SHOWN_STEPS = 250;                // ten seconds
constexpr s32 LIFE_UNIT = 64;                        // of unit::life_to_come
constexpr u32 STARS_EVERY = 6;                       // steps
constexpr u32 STARS_APART = 682;                     // six round its head, and a seventh just before the first again
constexpr u32 LET_FALL_SPEED = 80;
constexpr s32 LITTLE_LIFE = 50;                      // with less than this left it shows its pain,
constexpr u32 PAIN_EVERY = 17;                       // so many steps apart
constexpr u32 PAIN_MARKS = 4;
constexpr s32 PAIN_MOST = 31;                        // of ROUTINE_SHOW_PAIN
constexpr u32 PAIN_VOICE = 47;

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
    fling_carried(c, buddy, LET_FALL_SPEED, 0);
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

void show_pain(CPU* c, u32 buddy, s32 life_left) {
    const u16 how_much = (u16)(PAIN_MOST - (life_left >> 1));
    for (u32 which = 0; which < PAIN_MARKS; which++) {
        const u32 mark = call_game(c, ROUTINE_NEW_MARK);
        c->r[6] = which;
        c->r[7] = how_much;
        call_game(c, ROUTINE_SHOW_PAIN, mark, buddy);
    }
}

}  // namespace

// ---------------------------------------------------------------- the routines
// ENG 8005B54C (unit, how much) -> 1: that was more than the life it had left. A strong team's units take less
bool unit_take_harm(CPU* c) {
    const u32 buddy = c->r[4];
    u32 harm = powerup_damage(buddy, c->r[5]);
    if (call_own(c, buddy, own_routine::SORT) == SORT_BUDDY) {
        const u32 number = team::number(unit::team(buddy)), stars = team_stars(number, setup::stars(SETUP, number));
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

// ENG 80056978 (unit): one step of having little life left: now and then it moans, and marks of pain fly from its head
bool unit_pain_step(CPU* c) {
    const u32 buddy = c->r[4];
    const s32 life_left = (s16)(unit::life(buddy) - unit::hurt(buddy));
    if (life_left >= LITTLE_LIFE || unit::state_flags(buddy) & unit::DYING || mem_read32(RULES_ARE_DONE)) {
        unit::hurt_shown.set(buddy, 0);
        return true;
    }
    unit::pain_steps.set(buddy, (u16)(unit::pain_steps(buddy) + 1));
    if (unit::pain_steps(buddy) < PAIN_EVERY) return true;
    show_pain(c, buddy, life_left);
    unit::pain_steps.set(buddy, 0);
    say(c, buddy, PAIN_VOICE);
    return true;
}
