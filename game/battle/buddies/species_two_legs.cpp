// species_two_legs.cpp - the rewrite, family OURS_SPECIES: animals on two legs, and the people of the missions: their steps
// and their blows. What they do as those on four legs do is in species_animals.cpp.
#include "species.h"
#include "game/battle/physics/bodies.h"

namespace species {
namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_LAST_MEETING = ra(0x800722A4u);     // (a unit): what one species does in its mission
const u32 SETUP = ra(0x8004B394u);                    // how the match was set up (setup)

constexpr u32 BOSS_MISSION_MAP = 4;
constexpr u32 QUIET = 53, MEETS_BOSS = 47, FLICKERS = 57;      // species, beside unit_type::BOSS

void cry(CPU* c, u32 one) {
    struct { u32 chance, loudness; } cries = {10, LOUDEST};    // of 4096
    const u32 species = type_number(one);
    if (species == QUIET) cries.chance = 5;
    if (species == unit_type::BOSS) cries.chance = 0;
    if (species == unit_type::BOSS && setup::map(SETUP) == BOSS_MISSION_MAP) cries = {500, 6500};
    if ((random_number() & 0xFFF) >= cries.chance) return;
    call_own(c, one, own_routine::SAY, ANIMAL_CRY, cries.loudness);
}

// In how many steps of the battle, one less than a power of 2, one that is hurt flickers once
u32 flickers_once_in(s32 left) {
    if (left < 11) return 0x38;                       // here the game sets none, and uses what its caller was counting with
    if (left < 22) return 0x1F;
    return left < 45 ? 0x3F : 0x7F;
}

// One that hides is seen while it stands on one kind of ground, and now and then once it is hurt. It should hide again after
// that, but the game forgets too soon that it was seen, and never does
void flicker(CPU* c, u32 one) {
    constexpr u16 SHOWS_ON = 3;                       // unit::ground
    constexpr u32 HURT_BELOW = 90, DYING_BELOW = 11;
    if (unit::vehicle(one)) return;
    if (unit::ground(one) == SHOWS_ON) {
        bodies::come_in_sight(c, one);
        biped::flags.set(one, biped::flags(one) | biped::IN_SIGHT);
        return;
    }
    biped::flags.set(one, biped::flags(one) & ~biped::IN_SIGHT);
    const s32 left = life_left(one);
    const u32 type = unit::type(one);
    if ((u32)left >= HURT_BELOW || !unit_type::sneaks(type)) return;
    if ((u32)left < DYING_BELOW) unit_type::sneaks.set(type, 0);      // from now on none of its species hides
    if (mem_read32(STEPS_NOW) & flickers_once_in(left) || !is_in_the_dark(one)) return;
    biped::flags.set(one, biped::flags(one) | biped::IN_SIGHT);
    bodies::come_in_sight(c, one);
}

void meet_boss(CPU* c, u32 one) {
    if (!unit::vehicle(one)) call_game(c, ROUTINE_LAST_MEETING, one);
}

// Without a weapon it is always ready to strike; with one, once that could shoot again
void get_ready(CPU* c, u32 one) {
    const u32 its_weapon = unit::in_hand(one);
    if (!its_weapon) set_flag(unit::state_flags, one, unit::AIM_ARRIVED | unit::AIM_POSSIBLE);
    else if (!call_game(c, ROUTINE_WEAPON_READY, its_weapon)) return;
    unit::state.set(one, unit::state(one) & ~unit::PRESS_USED);
}

}  // namespace

void step_on_two_legs(CPU* c, u32 one) {
    cry(c, one);
    if (type_number(one) == MEETS_BOSS) meet_boss(c, one);
    if (type_number(one) == FLICKERS) flicker(c, one);
    get_ready(c, one);
    call_game(c, ROUTINE_ROUND, one);
    meet_things_on_two_legs(c, one);
}

// Both hands at once
u32 two_strike(CPU* c, u32 one) {
    throw_both(c, one, hands_of(one), unit::UPPER);
    return activity::BLOW_1;
}

// The same, and it is heard
u32 two_strike_loud(CPU* c, u32 one) {
    throw_both(c, one, hands_of(one), unit::UPPER);
    say(c, one, STRIKES);
    return activity::BLOW_1;
}

// Both hands, both hands again, both feet, as far as it has moves for that. The game has blows without bones for one that has
// more than three; none has
u32 fighter_strike(CPU* c, u32 one) {
    constexpr u32 BLOWS = 3, KICK = 2;
    constexpr u32 MOVES[BLOWS] = {activity::BLOW_1, activity::BLOW_2, activity::KICK};
    const u32 moves_it_has = moveset::clips(unit_type::moves(unit::type(one)), moveset::KICK);
    if (is_late_for_next_blow(one) || unit::next_blow(one) >= moves_it_has) unit::next_blow.set(one, 0);
    if (!moves_it_has) return 0;
    const u32 which = unit::next_blow(one);
    hide_weapon(one);
    if (which < BLOWS) throw_both(c, one, which == KICK ? feet_of(one) : hands_of(one), which == KICK ? unit::LEGS : unit::UPPER);
    go_on_to_next_blow(one);
    return which < BLOWS ? MOVES[which] : 0;
}

// ---------------------------------------------------------------- still called by their addresses
u32 two_strike(CPU* c) { return two_strike(c, c->r[4]); }              // ENG 80069A8C, 8006A090
u32 two_strike_loud(CPU* c) { return two_strike_loud(c, c->r[4]); }    // ENG 80069C60
void two_step(CPU* c) { step_on_two_legs(c, c->r[4]); }                // ENG 8006B03C
void two_flicker(CPU* c) { flicker(c, c->r[4]); }                      // ENG 8006BE58
void two_meet_boss(CPU* c) { meet_boss(c, c->r[4]); }                  // ENG 8006BF84
u32 fighter_strike(CPU* c) { return fighter_strike(c, c->r[4]); }      // ENG 8006C100

}  // namespace species
