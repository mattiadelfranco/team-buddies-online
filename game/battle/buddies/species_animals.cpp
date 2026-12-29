// species_animals.cpp - the rewrite, family OURS_SPECIES: what animals on four legs and on two do alike. The game has most of
// it twice, once for each: here it is once, with what differs. And what more than one of the species_*.cpp needs.
#include "game/battle/sounds/battle_sounds.h"
#include "species.h"

namespace species {
namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_PLACE_AHEAD = ra(0x800AB83Cu);      // (a unit, -> a place to write, an angle): so far in front of it that a crate fits
const u32 ROUTINE_CRATE_AT = ra(0x8006C4C8u);         // (-> a place) -> the crate there, 0 none
const u32 ROUTINE_PUT_DOWN_AT = ra(0x800ABA10u);      // (a unit, -> the place its load would come down at)
const u32 ROUTINE_TAKE_CRATE = ra(0x800E6904u);       // (a crate, a unit)
const u32 ROUTINE_PUT_CRATE = ra(0x800E69D0u);        // (a crate, -> where) -> how it went
const u32 ROUTINE_OPEN_CRATE = ra(0x800E6CB4u);       // (a crate, who opened it)
const u32 ROUTINE_SHOW_SPARK = ra(0x80087574u);       // (a small effect, -> from where, -> to where, size, steps, 0)

constexpr s32 TO_THE_SIDE = 512;                      // an eighth of a turn

void place_ahead(CPU* c, u32 one, u32 place, s32 aside) { call_game(c, ROUTINE_PLACE_AHEAD, one, place, (u32)aside); }

}  // namespace

// ---------------------------------------------------------------- what several of them ask
u32 crate_ahead(CPU* c, u32 one, s32 aside) {
    const StackRoom place(c, position::SIZE);
    place_ahead(c, one, place.address(), aside);
    return call_game(c, ROUTINE_CRATE_AT, place.address());
}

bool first_crate_ahead(CPU* c, u32 one, bool (*is_wanted)(u32 crate), u32& found) {
    for (const s32 aside : {0, -TO_THE_SIDE, TO_THE_SIDE}) {
        found = crate_ahead(c, one, aside);
        if (found && is_wanted(found)) return true;
    }
    return false;
}

void put_load_away(CPU* c, u32 one) {
    call_game(c, ROUTINE_UNTIE, one, unit::carries(one));
    unit::carries.set(one, 0);
}

u32 pose_file_of(u32 one) { return mem_read32(POSE_FILES + 4 * moveset::poses(unit_type::moves(unit::type(one)))); }

void show_spark(CPU* c, u32 from, u32 to, u32 size, u32 steps) {
    const u32 spark = call_game(c, ROUTINE_NEW_SPARK);
    call_game(c, ROUTINE_SHOW_SPARK, {spark, from, to, size, steps, 0});
}

// ---------------------------------------------------------------- blows
void throw_both(CPU* c, u32 one, Bones bones, u32 its_part) {
    throw_blow(c, one, bones.first, its_part);
    throw_blow(c, one, bones.second, its_part);
}

void go_on_to_next_blow(u32 one) {
    unit::next_blow.set(one, unit::next_blow(one) + 1);
    note_time_of_blow(one);
}

// ---------------------------------------------------------------- picking a crate up
namespace {

bool lies_still(u32 a_crate) { return !(crate::state(a_crate) & crate::LOOSE) && !(crate::flags(a_crate) & crate::PARACHUTE); }

// Why an animal can't take a crate, 0 it can. The game answers with the very number that its last question came to, and an
// animal on two legs passes it on: who asked takes that for a yes. One on four says no
u32 why_not(u32 a_crate) {
    if (!a_crate) return 0;
    if (crate::sides(a_crate) != crate::SINGLE) return crate::SINGLE;
    if (const u32 loose = crate::state(a_crate) & crate::LOOSE) return loose;
    return crate::flags(a_crate) & crate::PARACHUTE;
}

struct Find { u32 crate, refusal; };                  // the crate to take, 0 none, and then why not the last it looked at
Find find_crate_to_take(CPU* c, u32 one) {
    u32 found = 0;
    first_crate_ahead(c, one, [](u32 a_crate) { return !why_not(a_crate); }, found);
    if (!found) return {0, 0};
    if (const u32 reason = why_not(found)) return {0, reason};
    if (const u32 black = crate::flags(found) & crate::BLACK) return {0, black};
    return {found, 0};
}

void take(CPU* c, u32 one, u32 a_crate) {
    call_game(c, ROUTINE_TAKE_CRATE, a_crate, one);
    call_game(c, ROUTINE_TIE, one, a_crate);
    unit::carries.set(one, a_crate);
}

u32 clip_of(CPU* c, u32 one, u32 which, u32 category) {
    return call_game(c, ROUTINE_FIND_CLIP, unit_type::moves(unit::type(one)), which, category);
}

// It carries the crate as a small ball, and is helpless while it eats it
void take_on_back(CPU* c, u32 one, u32 a_crate) {
    take(c, one, a_crate);
    body::shape.set(a_crate + crate::BODY, body::BALL);
    quadruped::bite_frame.set(one, (u16)(clip::last(clip_of(c, one, 0, moveset::LADEN)) - 1));
    if (quadruped::deeds(one) & quadruped::EATS_CRATES) set_flag(unit::state_flags, one, unit::HELPLESS);
}

void throw_ahead(CPU* c, u32 one, u32 a_crate) {
    const u32 speed = unit_type::top_speed_carrying(unit::type(one));
    call_own(c, a_crate, own_routine::THROW, (u16)unit::facing(one), speed, (u32)-(s32)(s16)speed);
}

}  // namespace

// On four legs: whether it has taken the crate in front of it, or thrown it
bool four_lift(CPU* c, u32 one) {
    if (!quadruped::can_carry(one)) return false;
    const u32 found = find_crate_to_take(c, one).crate;
    if (!found) return false;
    if (quadruped::deeds(one) & quadruped::THROWS_CRATES) throw_ahead(c, one, found);
    else take_on_back(c, one, found);
    return true;
}

// On two legs -> not 0: it has taken the crate in front of it, or found one it can't take (why_not)
u32 two_lift(CPU* c, u32 one) {
    if (!biped::can_carry(one)) return 0;
    const Find find = find_crate_to_take(c, one);
    if (!find.crate) return find.refusal;
    take(c, one, find.crate);
    return 1;
}

// On four legs: it puts the crate it carries down in front of it, from as high as it has it
void four_put_down(CPU* c, u32 one) {
    const u32 load = unit::carries(one);
    const StackRoom room(c, position::SIZE);
    place_ahead(c, one, room.address(), 0);
    position::y.set(room.address(), unit::y(load));
    call_game(c, ROUTINE_UNTIE, one, load);
    call_game(c, ROUTINE_PUT_CRATE, load, room.address());
    unit::carries.set(one, 0);
}

// On two legs -> how that went
u32 two_put_down(CPU* c, u32 one) {
    const u32 load = unit::carries(one);
    const StackRoom room(c, position::SIZE);
    call_game(c, ROUTINE_PUT_DOWN_AT, one, room.address());
    position::y.set(room.address(), unit::y(load));
    call_game(c, ROUTINE_UNTIE, one, load);
    const u32 answer = call_game(c, ROUTINE_PUT_CRATE, load, room.address());
    unit::carries.set(one, 0);
    unit::holds_up.set(one, 0);
    return answer;
}

// ---------------------------------------------------------------- what they do with the action button
// Whether there is a crate in front of it
bool sniff_crate(CPU* c, u32 one) { return crate_ahead(c, one, 0) != 0; }

// Whether it has tossed the crate in front of it up into the air. The game means the crate to be off the ground too, and
// says so of the animal
bool toss_crate(CPU* c, u32 one) {
    constexpr s16 PUSH = 200, UPWARDS = -12800, LIFTED = 512;
    const u32 found = crate_ahead(c, one, 0);
    if (!found) return false;
    crate::push.set(found, PUSH);
    thing::heading.set(found, 0);
    crate::speed_y.set(found, UPWARDS);
    crate::y.set(found, (s16)(crate::y(found) - LIFTED));
    set_flag(unit::body_flags, one, unit::JUMPED);
    return true;
}

// Whether it has smashed the crate in front of it. Nothing comes out
bool smash_crate(CPU* c, u32 one) {
    const u32 found = crate_ahead(c, one, 0);
    if (!found) return false;
    end_for_good(c, found);
    return true;
}

// On four legs: whether it has done with the crate in front of it what its species does
bool four_use_crate(CPU* c, u32 one) {
    const u16 deeds = quadruped::deeds(one);
    if (deeds & quadruped::SNIFFS) return sniff_crate(c, one);
    if (deeds & quadruped::TOSSES) return toss_crate(c, one);
    if (deeds & quadruped::SMASHES) return smash_crate(c, one);
    return false;
}

// The same on two legs, by its own table of routines -> what that answers
u32 two_use_crate(CPU* c, u32 one) {
    switch (biped::action(one)) {
    case biped::OPENS: return call_own(c, one, own_routine::OPEN_AS_ANIMAL);
    case biped::TOSSES: return call_own(c, one, own_routine::TOSS_AS_ANIMAL);
    case biped::SMASHES: return call_own(c, one, own_routine::SMASH_AS_ANIMAL);
    }
    return 0;
}

// On two legs: whether it has opened the crate, or the pile, in front of it
bool two_open_crate(CPU* c, u32 one) {
    u32 found = 0;
    if (!first_crate_ahead(c, one, [](u32 a_crate) { return !crate::holder(a_crate) && lies_still(a_crate); }, found)) return false;
    call_game(c, ROUTINE_OPEN_CRATE, found, one);
    end_for_good(c, found);
    return true;
}

// ---------------------------------------------------------------- a step aside
namespace {

void sidestep(u32 one, s16 pace, s32 angle) {
    unit::pace.set(one, pace);
    unit::walk_angle.set(one, (u16)((unit::facing(one) + angle) & ANGLE_MASK));
}
constexpr s32 A_QUARTER = 1024;
constexpr s16 PACE_ON_FOUR = 6, PACE_ON_TWO = 10;     // a Buddy's is 15

}  // namespace

// ---------------------------------------------------------------- dying
namespace {

void drop_load(CPU* c, u32 one) {
    constexpr u32 FLIES = 256;
    if (!unit::carries(one)) return;
    fling_carried(c, one, FLIES, -(s32)FLIES);
    put_load_away(c, one);
    unit::holds_up.set(one, 0);
}

void play_death(u32 one, u32 its_clip) {
    for (u32 part = 0; part < unit::PARTS; part++) {
        unit::walk.set(one, part, 0);
        unit::clip.set(one, part, its_clip);
        unit::frame_first.set(one, part, clip::first(its_clip));
        unit::frame.set(one, part, clip::first(its_clip));
        unit::frame_last.set(one, part, clip::last(its_clip));
        unit::busy.set(one, part, activity::IDLE);
    }
}

// What both kinds do; -> the move it dies with, 0 it has none
u32 begin_to_die(CPU* c, u32 one) {
    say(c, one, ANIMAL_DIES);
    call_own(c, one, own_routine::NO_PUSH);
    clear_vector(unit::thrown_x.at(one));
    drop_load(c, one);
    return clip_of(c, one, 0, moveset::DEATH);
}

}  // namespace

// On four legs: without a move for that it is gone at once
void four_die(CPU* c, u32 one) {
    if (is_dying(one)) return;
    if (const u32 cry = unit::said(one)) sounds::stop(cry);
    const u32 its_clip = begin_to_die(c, one);
    clear_vector(unit::speed_x.at(one));
    if (its_clip) play_death(one, its_clip);
    set_flag(unit::state_flags, one, unit::HELPLESS | unit::DYING | (its_clip ? 0 : unit::REMOVED));
}

// On two legs: without a move for that it goes on as it went, and keeps its weapon
void two_die(CPU* c, u32 one) {
    constexpr u16 PART_OF_IT = 86, OTHER_PART_OF_IT = 87;    // weapons that no one else can have
    if (is_dying(one)) return;
    const u32 its_clip = begin_to_die(c, one);
    set_flag(unit::state_flags, one, unit::HELPLESS | unit::DYING);
    if (!its_clip) return;
    play_death(one, its_clip);
    unit::speed_x.set(one, 0);
    unit::speed_y.set(one, 0);
    unit::speed_z.set(one, 0);
    const u32 its_weapon = unit::in_hand(one);
    if (!its_weapon) return;
    const u16 number = weapon::number(weapon::type(its_weapon));
    if (number != PART_OF_IT && number != OTHER_PART_OF_IT) return;
    end_for_good(c, its_weapon);
    unit::in_hand.set(one, 0);
}

// ---------------------------------------------------------------- still called by their addresses
u32 four_lift(CPU* c) { return four_lift(c, c->r[4]); }                         // ENG 800678BC
u32 four_put_down(CPU* c) { four_put_down(c, c->r[4]); return 0; }              // ENG 80067ABC
u32 four_use_crate(CPU* c) { return four_use_crate(c, c->r[4]); }               // ENG 80067B14
u32 sniff_crate(CPU* c) { return sniff_crate(c, c->r[4]); }                     // ENG 80067B78
u32 toss_crate(CPU* c) { return toss_crate(c, c->r[4]); }                       // ENG 80067BA4, 8006AF30
u32 smash_crate(CPU* c) { return smash_crate(c, c->r[4]); }                     // ENG 80067C18, 8006AFA4
void four_step_left(CPU* c) { sidestep(c->r[4], PACE_ON_FOUR, -A_QUARTER); }    // ENG 80067C78
void four_step_right(CPU* c) { sidestep(c->r[4], PACE_ON_FOUR, A_QUARTER); }    // ENG 80067C94
void four_die(CPU* c) { four_die(c, c->r[4]); }                                 // ENG 80069264
u32 two_lift(CPU* c) { return two_lift(c, c->r[4]); }                           // ENG 8006AB3C
u32 two_put_down(CPU* c) { return two_put_down(c, c->r[4]); }                   // ENG 8006ACB4
u32 two_use_crate(CPU* c) { return two_use_crate(c, c->r[4]); }                 // ENG 8006AD08
u32 two_open_crate(CPU* c) { return two_open_crate(c, c->r[4]); }               // ENG 8006ADC8
void two_step_left(CPU* c) { sidestep(c->r[4], PACE_ON_TWO, -A_QUARTER); }      // ENG 8006B004
void two_step_right(CPU* c) { sidestep(c->r[4], PACE_ON_TWO, A_QUARTER); }      // ENG 8006B020
void two_die(CPU* c) { two_die(c, c->r[4]); }                                   // ENG 8006B71C

}  // namespace species
