// unit_death.cpp - the rewrite's units family: a unit's death, and what falls from its hands.
#include "game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_UNTIE = ra(0x80074B50u);           // (who points, at what)
const u32 ROUTINE_BOAST_OF_DEATH = ra(0x80061B20u);  // (a unit, with which voice, the number of the team of whom it killed)
const u32 ROUTINE_IS_GOING_ON = ra(0x800F29ECu);     // (a number of the mission's) -> 0: no
const u32 ROUTINE_SHOW_AGAIN = ra(0x800779A8u);      // (a thing): it was invisible and comes in sight in a ring of puffs
const u32 ROUTINE_LET_WEAPON_GO = ra(0x80077EC8u);   // (a unit, 1: it dies)
const u32 ROUTINE_RANDOM = ra(0x80020984u);
const u32 ROUTINE_TOY_FOR = ra(0x800EA494u);         // (which one, 1) -> the toy
const u32 ROUTINE_TOY_COMES_OUT = ra(0x800704B4u);   // (toy, for which unit, -> where): the thing it made, 0 when there was no room
const u32 ROUTINE_SOUND = ra(0x800402E0u);           // (which, -> where, how loud)
const u32 ROUTINE_TEAM_BEATEN = ra(0x800EDA7Cu);     // (the number of a team, of the team that beat it)
const u32 ROUTINE_SET_OFF_DEATH = ra(0x80064678u);   // (a unit): how its end is seen
const u32 USUAL_TEMPERATURE = ra(0x800B57C8u);       // in degrees
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)

// ---------------------------------------------------------------- the game's numbers
constexpr s32 A_DEGREE = 64;                         // of unit::warmth
constexpr u32 BOAST_WITHIN = 25, LONG_AGO = 255;     // steps
constexpr u32 COMES_BACK = 52, COMES_BACK_WHILE = 81; // a type of unit, and what of its mission must still be going on
constexpr u32 LEFT_WHEN_BACK = 10;                   // of unit::hurt
constexpr u32 ARMAGEDDON_BARREL = 11;                // the weapon that takes everyone near with it: it stays
constexpr s32 AMMO_IN_A_BOX = 50;
constexpr s32 AMMO_BOX = -2;                         // as ROUTINE_TOY_FOR takes it
constexpr u32 BOX_PACE = 30;
constexpr s32 BOX_UPWARDS = -4800;
constexpr u32 DEATH_SOUND = 2, DEATH_VOICE = 32;
constexpr s16 LAST_TEAM_BATTLE = 3;                  // setup::battle_type
constexpr u32 LAST_TEAM_MAP = 7;

void let_attacker_boast(CPU* c, u32 buddy) {
    const u32 attacker = unit::last_attacker(buddy);
    if (unit::attack_age(buddy) < BOAST_WITHIN) {
        unit::attack_age.set(buddy, LONG_AGO);
        const u32 team = unit::team(buddy);
        if (unit::team(attacker) != team && setup::versus(SETUP)) {
            c->r[6] = team::number(team);
            call_game(c, ROUTINE_BOAST_OF_DEATH, attacker, unit::attack_voice(buddy));
        }
    }
    call_game(c, ROUTINE_UNTIE, buddy, unit::last_attacker(buddy));
    unit::last_attacker.set(buddy, 0);
}

// One type of a mission's units does not die while something else goes on
bool comes_back(CPU* c, u32 buddy) {
    const u32 type = unit::type(buddy);
    return unit_type::number(type) == COMES_BACK && call_game(c, ROUTINE_IS_GOING_ON, COMES_BACK_WHILE) && unit_type::swing_kept(type);
}

void come_back(u32 buddy) {
    unit::warmth.set(buddy, (s16)(mem_read32(USUAL_TEMPERATURE) * A_DEGREE));
    if ((s16)(unit::life(buddy) - unit::hurt(buddy)) <= 0) unit::hurt.set(buddy, LEFT_WHEN_BACK);
}

void throw_out_ammo_box(CPU* c, u32 buddy) {
    const u32 toy = call_game(c, ROUTINE_TOY_FOR, (u32)AMMO_BOX, 1);
    c->r[6] = unit::x.at(buddy);
    const u32 box = call_game(c, ROUTINE_TOY_COMES_OUT, toy, 0);
    if (!box) return;
    unit::walk_angle.set(box, (u16)(call_game(c, ROUTINE_RANDOM) & ANGLE_MASK));   // it flies as anything that moves does
    unit::pace.set(box, BOX_PACE);
    unit::speed_y.set(box, (s16)BOX_UPWARDS);
}

// What is left in its weapon comes out as well, a box for every fifty
void drop_weapon(CPU* c, u32 buddy) {
    const u32 weapon = unit::in_hand(buddy);
    if (weapon::number(weapon::type(weapon)) == ARMAGEDDON_BARREL) {
        weapon::bits_188.set(weapon, 0);
        return;
    }
    call_game(c, ROUTINE_LET_WEAPON_GO, buddy, 1);
    if (unit::ammo(buddy) < AMMO_IN_A_BOX / 2) return;
    call_game(c, ROUTINE_RANDOM);                    // the game draws a number here and does not use it
    for (s32 boxes = 0; boxes < (unit::ammo(buddy) + AMMO_IN_A_BOX / 2) / AMMO_IN_A_BOX; boxes++) throw_out_ammo_box(c, buddy);
}

void count_beaten_team(CPU* c, u32 buddy) {
    const u32 team = unit::team(buddy), struck_by = unit::struck_by(buddy);
    if (team::alive(team) != 1 || !struck_by) return;
    if (setup::battle_type(SETUP) != LAST_TEAM_BATTLE && setup::map(SETUP) != LAST_TEAM_MAP) return;
    if (team::number(team) != team::number(struck_by)) call_game(c, ROUTINE_TEAM_BEATEN, team::number(team), team::number(struck_by));
}

}  // namespace

// ---------------------------------------------------------------- the routine
// ENG 80061440 (unit): it has no life left. What it held falls, those who did it are told, and its end begins
bool unit_die(CPU* c) {
    const u32 buddy = c->r[4];
    if (unit::state_flags(buddy) & unit::DYING) return true;
    if (unit::grabbed(buddy)) grab(c, buddy, 0);
    if (unit::last_attacker(buddy)) let_attacker_boast(c, buddy);
    if (comes_back(c, buddy)) {
        come_back(buddy);
        return true;
    }
    unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::DYING);
    call_game(c, ROUTINE_SHOW_AGAIN, buddy);
    unit::speed_x.set(buddy, 0);
    unit::speed_y.set(buddy, 0);
    unit::speed_z.set(buddy, 0);
    if (unit::in_hand(buddy)) drop_weapon(c, buddy);
    c->r[6] = LOUDEST;
    call_game(c, ROUTINE_SOUND, DEATH_SOUND, unit::x.at(buddy));
    say(c, buddy, DEATH_VOICE);
    count_beaten_team(c, buddy);
    call_game(c, ROUTINE_SET_OFF_DEATH, buddy);
    return true;
}
