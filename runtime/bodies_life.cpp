// bodies_life.cpp - the rewrite, family OURS_BODIES (bodies.h): the life of a thing, the ammunition of a unit, how a thing
// flashes, and how the record of a unit or a vehicle ends.
#include "bodies.h"
#include <algorithm>

namespace bodies {

// ---------------------------------------------------------------- life
// ENG 80075FD0: a thing gets life back. in: the thing, how much
void heal(CPU* c) {
    const u32 one = c->r[4];
    const s32 given = (s32)c->r[5], hurt = thing::hurt(one);
    thing::hurt.set(one, (s16)(hurt < given ? 0 : hurt - given));
}

// ENG 80075FF4 (a thing, how much, may be below 0): it has that much more life when unhurt, up to MOST. One that has more than
// MOST of its own gets no more, and comes down to MOST when it is to have less
void change_whole_life(CPU* c) {
    constexpr s32 MOST = 300;
    const u32 one = c->r[4];
    const s32 change = (s32)c->r[5], life = thing::life(one);
    if (life >= MOST && change > 0) return;
    const s16 changed = change < 0 && life < -change ? (s16)0 : (s16)(life + change);
    thing::life.set(one, (s16)std::min<s32>(changed, MOST));
}

// ENG 80076068: a thing loses life. in: the thing, how much. out: 1 when it has lost all of it
u32 lose_life(CPU* c) {
    const u32 one = c->r[4];
    const s32 life = thing::life(one), hurt = (s16)(thing::hurt(one) + (s32)c->r[5]);
    thing::hurt.set(one, (s16)std::min(life, hurt));
    return life < hurt;
}

namespace {
s32 life_left(u32 one, s32 whole) { return (thing::life(one) - thing::hurt(one)) * whole / thing::life(one); }
}

// ENG 800768E4: how much of its life a thing has left, of 4096. in: the thing
u32 share_of_life(CPU* c) { return (u32)life_left(c->r[4], 4096); }

// ENG 80076914: the same in hundredths
u32 percent_of_life(CPU* c) { return (u32)life_left(c->r[4], 100); }

// ---------------------------------------------------------------- ammunition
// ENG 80077BC0. in: the thing, how much it has used
void use_ammunition(CPU* c) { unit::ammo.set(c->r[4], (u16)(unit::ammo(c->r[4]) - c->r[5])); }

// ENG 80077BD4. in: the thing, how much more it gets
void add_ammunition(CPU* c) {
    constexpr u32 MOST = 500;
    const u16 sum = (u16)(unit::ammo(c->r[4]) + c->r[5]);
    unit::ammo.set(c->r[4], (u16)std::min<u32>(sum, MOST));
}

// ---------------------------------------------------------------- how it flashes
namespace {
void flash(u32 one, u32 which, u32 steps) {
    constexpr u32 LONGER = 8, FOR_EVER = 255;
    if (which == 0) {
        thing::flash_steps.set(one, 0);
    } else if (which == thing::HURT) {
        // it waits for the end of a flash of this kind, and for the pause after it, which has steps and no kind
        const u32 now = thing::flash(one);
        if (now == thing::HURT || (!now && thing::flash_steps(one))) return;
        thing::flash_steps.set(one, (u8)(steps + 1));
    } else {
        thing::flash_steps.set(one, (u8)(which == thing::SOOT ? FOR_EVER : steps + LONGER));
    }
    thing::flash.set(one, (u8)which);
}
}

// ENG 80076790: a thing begins to flash. in: the thing, in which way (thing::flash), for how many steps more than usual
void begin_flash(CPU* c) { flash(c->r[4], (u32)(s16)c->r[5], c->r[6]); }

// ENG 800767FC: an order is about a thing: it flashes, to attack it in one way and to defend it in another.
// in: the thing, the order, for how many steps more than usual
void point_out(CPU* c) {
    const u32 one = c->r[4], order = c->r[5], steps = c->r[6];
    switch (order) {                                 // the same numbers are counted for the results (team_counts.cpp)
    case 267: case 269: case 271: case 573: flash(one, thing::TO_BE_DEFENDED, steps); break;
    case 261: case 263: flash(one, thing::ORDERED_OTHERWISE, steps); break;
    default: flash(one, thing::ORDERED, steps); break;
    }
}

// ENG 800768A0: a step of a flash. in: the thing. out: how many are left
u32 step_flash(CPU* c) {
    constexpr u8 PAUSE = 2;                          // steps before the next flash::HURT
    const u32 one = c->r[4];
    const u8 left = thing::flash_steps(one);
    if (!left) return 0;
    thing::flash_steps.set(one, (u8)(left - 1));
    if (left == 1) {
        if (thing::flash(one) == thing::HURT) thing::flash_steps.set(one, PAUSE);
        thing::flash.set(one, 0);
    }
    return thing::flash_steps(one);
}

// ---------------------------------------------------------------- how it stands, and how it goes
void end_launch(CPU* c, u32 one) {
    if (!(thing::body_flags(one) & unit::LAUNCHED)) return;
    if (kind_of_thing(c, one) == KIND_UNIT) set_flag(unit::effect_flags, one, unit::JUST_SENT);
    clear_flag(thing::body_flags, one, unit::LAUNCHED);
}

// ENG 80076970. in: the thing
void launch_over(CPU* c) { end_launch(c, c->r[4]); }

void set_ending(u32 one, u32 ending) {
    const u32 flags = unit::effect_flags(one);
    if ((flags & unit::ENDING) != unit::UNSEEN) unit::effect_flags.set(one, (flags & ~unit::ENDING) | ending);
}

// ENG 80078A50. in: the thing, how it would go if it died now
void note_ending(CPU* c) { set_ending(c->r[4], c->r[5]); }

// ENG 80076954: a thing is no more. in: who may have bumped into it, that thing
void forget_touched(CPU* c) {
    if (thing::touched(c->r[4]) == c->r[5]) thing::touched.set(c->r[4], 0);
}

// ENG 8007620C: what a kind of thing answers that is always so. out: 1
u32 always(CPU*) { return 1; }

// ENG 80076188: in a battle for bells, a unit that is gone leaves the one it had, which flies off anywhere. in: the unit
void drop_bell(CPU* c) {
    const u32 ROUTINE_TOY_NUMBERED = ra(0x8007409Cu); // (which) -> toy
    constexpr u16 PACE = 20;
    constexpr s16 UPWARDS = -10560;
    const u32 one = c->r[4];
    if (!(thing::body_flags(one) & thing::HOLDS_BELL)) return;
    clear_flag(thing::body_flags, one, thing::HOLDS_BELL);
    const u32 bell = call_game(c, ROUTINE_PUT_ITEM, call_game(c, ROUTINE_TOY_NUMBERED, toy::BELL), 0, one + thing::POSITION);
    if (!bell) return;
    thing::heading.set(bell, (u16)(random_number(c) & ANGLE_MASK));
    thing::pace.set(bell, PACE);
    item::speed_y.set(bell, UPWARDS);
}

// ENG 800769EC: the end of what a unit and a vehicle have in common: the weapon goes with them, and the thing they are.
// in: the record, what else to do (shots::FREE_ITS_PLACE)
void end_armed_thing(CPU* c) {
    const u32 ROUTINE_END_THING = ra(0x800758DCu), ROUTINES = ra(0x80053668u);   // the table of one that is no more than that
    const u32 one = c->r[4], flags = c->r[5];
    thing::routines.set(one, ROUTINES);
    if (const u32 its_weapon = unit::in_hand(one)) {
        call_method(c, weapon::routines(its_weapon), shots::END, its_weapon, shots::END_FOR_GOOD);
        unit::in_hand.set(one, 0);
    }
    call_game(c, ROUTINE_END_THING, one, flags);
}
}  // namespace bodies
