// bodies_life.cpp - the rewrite, family OURS_BODIES (bodies.h): the life of a thing, the ammunition of a unit, how a thing
// flashes, and how the record of a unit or a vehicle ends.
#include "bodies.h"
#include "game/battle/items/items.h"
#include "game/battle/items/toys.h"
#include "game/battle/memory/lists.h"
#include <algorithm>

namespace bodies {

// ---------------------------------------------------------------- life
void heal(u32 one, s32 given) {
    const s32 hurt = thing::hurt(one);
    thing::hurt.set(one, (s16)(hurt < given ? 0 : hurt - given));
}

// One that has more than MOST of its own gets no more, and comes down to MOST when it is to have less
void change_whole_life(u32 one, s32 change) {
    constexpr s32 MOST = 300;
    const s32 life = thing::life(one);
    if (life >= MOST && change > 0) return;
    const s16 changed = change < 0 && life < -change ? (s16)0 : (s16)(life + change);
    thing::life.set(one, (s16)std::min<s32>(changed, MOST));
}

bool lose_life(u32 one, s32 lost) {
    const s32 life = thing::life(one), hurt = (s16)(thing::hurt(one) + lost);
    thing::hurt.set(one, (s16)std::min(life, hurt));
    return life < hurt;
}

namespace {
// A thing without a life of its own, or no thing at all (a crate that a vehicle opened has no one who did): what the console's
// division answers
s32 life_left(u32 one, s32 whole) {
    const s32 life = thing::life(one), left = life - thing::hurt(one);
    if (!life) return left < 0 ? 1 : -1;
    return left * whole / life;
}
}

s32 share_of_life(u32 one) { return life_left(one, 4096); }

s32 percent_of_life(u32 one) { return life_left(one, 100); }

// ---------------------------------------------------------------- ammunition
void use_ammunition(u32 one, u32 used) { unit::ammo.set(one, (u16)(unit::ammo(one) - used)); }

void add_ammunition(u32 one, u32 more) {
    constexpr u32 MOST = 500;
    const u16 sum = (u16)(unit::ammo(one) + more);
    unit::ammo.set(one, (u16)std::min<u32>(sum, MOST));
}

// ---------------------------------------------------------------- how it flashes
void begin_flash(u32 one, u32 which, u32 steps) {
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

void point_out(u32 one, u32 order, u32 steps) {
    switch (order) {                                 // the same numbers are counted for the results (team_counts.cpp)
    case 267: case 269: case 271: case 573: begin_flash(one, thing::TO_BE_DEFENDED, steps); break;
    case 261: case 263: begin_flash(one, thing::ORDERED_OTHERWISE, steps); break;
    default: begin_flash(one, thing::ORDERED, steps); break;
    }
}

u32 step_flash(u32 one) {
    constexpr u8 PAUSE = 2;                          // steps before the next flash::HURT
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

void set_ending(u32 one, u32 ending) {
    const u32 flags = unit::effect_flags(one);
    if ((flags & unit::ENDING) != unit::UNSEEN) unit::effect_flags.set(one, (flags & ~unit::ENDING) | ending);
}

void forget_touched(u32 one, u32 other) {
    if (thing::touched(one) == other) thing::touched.set(one, 0);
}

void drop_bell(CPU* c, u32 one) {
    constexpr u16 PACE = 20;
    constexpr s16 UPWARDS = -10560;
    if (!(thing::body_flags(one) & thing::HOLDS_BELL)) return;
    clear_flag(thing::body_flags, one, thing::HOLDS_BELL);
    const u32 bell = items::put(c, toys::numbered(toy::BELL), 0, one + thing::POSITION);
    if (!bell) return;
    thing::heading.set(bell, (u16)(random_number() & ANGLE_MASK));
    thing::pace.set(bell, PACE);
    item::speed_y.set(bell, UPWARDS);
}

void end_armed_thing(CPU* c, u32 one) {
    const u32 ROUTINES = ra(0x80053668u);   // the table of one that is no more than that
    thing::routines.set(one, ROUTINES);
    if (const u32 its_weapon = unit::in_hand(one)) {
        call_method(c, weapon::routines(its_weapon), shots::END, its_weapon, shots::END_FOR_GOOD);
        unit::in_hand.set(one, 0);
    }
    lists::end_thing(c, one);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/bodies.inc)
void heal(CPU* c) { heal(c->r[4], (s32)c->r[5]); }                                      // ENG 80075FD0
void change_whole_life(CPU* c) { change_whole_life(c->r[4], (s32)c->r[5]); }            // ENG 80075FF4
u32 lose_life(CPU* c) { return lose_life(c->r[4], (s32)c->r[5]); }                      // ENG 80076068
u32 share_of_life(CPU* c) { return (u32)share_of_life(c->r[4]); }                       // ENG 800768E4
u32 percent_of_life(CPU* c) { return (u32)percent_of_life(c->r[4]); }                   // ENG 80076914
void use_ammunition(CPU* c) { use_ammunition(c->r[4], c->r[5]); }                       // ENG 80077BC0
void add_ammunition(CPU* c) { add_ammunition(c->r[4], c->r[5]); }                       // ENG 80077BD4
void begin_flash(CPU* c) { begin_flash(c->r[4], (u32)(s16)c->r[5], c->r[6]); }          // ENG 80076790
void point_out(CPU* c) { point_out(c->r[4], c->r[5], c->r[6]); }                        // ENG 800767FC
u32 step_flash(CPU* c) { return step_flash(c->r[4]); }                                  // ENG 800768A0
void launch_over(CPU* c) { end_launch(c, c->r[4]); }                                    // ENG 80076970
void note_ending(CPU* c) { set_ending(c->r[4], c->r[5]); }                              // ENG 80078A50
void forget_touched(CPU* c) { forget_touched(c->r[4], c->r[5]); }                       // ENG 80076954
u32 always(CPU*) { return 1; }                                                          // ENG 8007620C: what a kind of thing answers that is always so
void drop_bell(CPU* c) { drop_bell(c, c->r[4]); }                                       // ENG 80076188
void end_armed_thing(CPU* c) { end_armed_thing(c, c->r[4]); }                            // ENG 800769EC
}  // namespace bodies
