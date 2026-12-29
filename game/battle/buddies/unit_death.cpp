// unit_death.cpp - the rewrite's units family: a unit's death, and what falls from its hands.
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/memory/lists.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/crates/crates.h"
#include "game/battle/rules/rules.h"
#include "game/battle/vehicles/vehicles.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_TOY_COMES_OUT = ra(0x800704B4u);   // (toy, for which unit, -> where): the thing it made, 0 when there was no room
const u32 USUAL_TEMPERATURE = ra(0x800B57C8u);       // in degrees
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)

// ---------------------------------------------------------------- the game's numbers
constexpr s32 A_DEGREE = 64;                         // of unit::warmth
constexpr u32 BOAST_WITHIN = 25, LONG_AGO = 255;     // steps
constexpr u32 COMES_BACK = 52, COMES_BACK_WHILE = 81; // a type of unit, and what of its mission must still be going on
constexpr u32 LEFT_WHEN_BACK = 10;                   // of unit::hurt
constexpr u32 ARMAGEDDON_BARREL = 11;                // the weapon that takes everyone near with it: it stays
constexpr s32 AMMO_IN_A_BOX = 50;
constexpr u32 AMMO_BOX = (u32)-2;                    // as crates::toy_of_pile takes it: no pile gives it
constexpr u32 BOX_PACE = 30;
constexpr s32 BOX_UPWARDS = -4800;
constexpr u32 DEATH_SOUND = 2, DEATH_VOICE = 32;
constexpr u32 LAST_UNIT_COUNTS_ON_MAP = 7;           // and in every Domination battle

void let_attacker_boast(CPU* c, u32 buddy) {
    const u32 attacker = unit::last_attacker(buddy);
    if (unit::attack_age(buddy) < BOAST_WITHIN) {
        unit::attack_age.set(buddy, LONG_AGO);
        const u32 team = unit::team(buddy);
        if (unit::team(attacker) != team && setup::versus(SETUP)) {
            unit_boast_of_death(c, attacker, (u8)unit::attack_voice(buddy));
        }
    }
    lists::watch_once_less(buddy, unit::last_attacker(buddy));
    unit::last_attacker.set(buddy, 0);
}

// One type of a mission's units does not die while something else goes on
bool comes_back(u32 buddy) {
    const u32 type = unit::type(buddy);
    return unit_type::number(type) == COMES_BACK && vehicles_ours::is_there_one(COMES_BACK_WHILE) && unit_type::warmth_kept(type);
}

void come_back(u32 buddy) {
    unit::warmth.set(buddy, (s16)(mem_read32(USUAL_TEMPERATURE) * A_DEGREE));
    if ((s16)(unit::life(buddy) - unit::hurt(buddy)) <= 0) unit::hurt.set(buddy, LEFT_WHEN_BACK);
}

void throw_out_ammo_box(CPU* c, u32 buddy) {
    const u32 toy = crates::toy_of_pile(AMMO_BOX, true);
    const u32 box = call_game(c, ROUTINE_TOY_COMES_OUT, toy, 0, unit::x.at(buddy));
    if (!box) return;
    unit::walk_angle.set(box, (u16)(maths::random_number() & ANGLE_MASK));   // it flies as anything that moves does
    unit::pace.set(box, BOX_PACE);
    unit::speed_y.set(box, (s16)BOX_UPWARDS);
}

// What is left in its weapon comes out as well, a box for every fifty
void drop_weapon(CPU* c, u32 buddy) {
    const u32 weapon = unit::in_hand(buddy);
    if (weapon::number(weapon::type(weapon)) == ARMAGEDDON_BARREL) {
        weapon::countdown.set(weapon, 0);
        return;
    }
    bodies::drop_weapon(c, buddy, true);
    if (unit::ammo(buddy) < AMMO_IN_A_BOX / 2) return;
    maths::random_number();                    // the game draws a number here and does not use it
    for (s32 boxes = 0; boxes < (unit::ammo(buddy) + AMMO_IN_A_BOX / 2) / AMMO_IN_A_BOX; boxes++) throw_out_ammo_box(c, buddy);
}

void count_beaten_team(CPU* c, u32 buddy) {
    const u32 team = unit::team(buddy), struck_by = unit::struck_by(buddy);
    if (team::alive(team) != 1 || !struck_by) return;
    if (!setup::has(SETUP, battle_trait::HELD_ZONES) && setup::map(SETUP) != LAST_UNIT_COUNTS_ON_MAP) return;
    if (team::number(team) != team::number(struck_by)) rules::hand_zones_over(c, team::number(team), team::number(struck_by));
}

}  // namespace

// It has no life left. What it held falls, those who did it are told, and its end begins
void unit_die(CPU* c, u32 buddy) {
    if (unit::state_flags(buddy) & unit::DYING) return;
    if (unit::grabbed(buddy)) grab(c, buddy, 0);
    if (unit::last_attacker(buddy)) let_attacker_boast(c, buddy);
    if (comes_back(buddy)) {
        come_back(buddy);
        return;
    }
    unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::DYING);
    bodies::come_in_sight(c, buddy);
    unit::speed_x.set(buddy, 0);
    unit::speed_y.set(buddy, 0);
    unit::speed_z.set(buddy, 0);
    if (unit::in_hand(buddy)) drop_weapon(c, buddy);
    sounds::play(DEATH_SOUND, unit::x.at(buddy));
    say(c, buddy, DEATH_VOICE);
    count_beaten_team(c, buddy);
    unit_burst(c, buddy);
}

// ---------------------------------------------------------------- still called by their addresses
void unit_die(CPU* c) { unit_die(c, c->r[4]); }   // ENG 80061440
