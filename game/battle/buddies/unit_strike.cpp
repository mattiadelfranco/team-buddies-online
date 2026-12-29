// unit_strike.cpp - the rewrite's units family: a blow with bare hands, as it begins.
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/weapons/shots.h"
#include "units.h"

namespace {

const u32 ROUTINE_MAKE_BLOW = ra(0x8010D284u);       // (that place, 1) -> the blow, a kind of shot
const u32 ROUTINE_MAKE_STUNNING_BLOW = ra(0x8010DD74u); // the same: one for whoever cannot defend himself any more
const u32 STEPS_NOW = ra(0x800BDF98u);               // the steps of the rules since the battle began
const u32 LIST_OF_SHOTS = ra(0x801198F8u);           // (game_list)

constexpr u32 BLOWS_IN_A_ROW = 126;                  // steps: one later than this begins with the first hand again
constexpr u32 STRIKING_VOICE = 59;
constexpr u32 SWISH = 25, SWISH_LOUDNESS = 2048;     // a sound

// A free place of the list and a blow in it, 0 when there is none
u32 new_blow(CPU* c, u32 routine) {
    if (game_list::used(LIST_OF_SHOTS) >= shots_most()) return 0;
    return call_game(c, routine, shots::take_place(), 1);
}

// It moves with this bone of its body for as long as the move of that part lasts
void launch_blow(CPU* c, u32 blow, u32 one, u32 bone, u32 part) {
    call_own(c, blow, own_routine::LAUNCH, one, bone, part);
}

// ---------------------------------------------------------------- a Buddy's blows
struct Blow { u32 move, first_bone, part; };         // it strikes with this bone and the next

// One hand after the other, and then a kick if it has any
Blow blow_of(u32 number) {
    constexpr u32 HANDS = 0, FEET = 2;
    switch (number) {
    case 0: return {activity::BLOW_1, HANDS, unit::UPPER};
    case 1: return {activity::BLOW_2, HANDS, unit::UPPER};
    case 2: return {activity::KICK, FEET, unit::LEGS};
    }
    return {0, HANDS, unit::UPPER};                  // no Buddy has two kicks: here the game's bones are whatever was in memory
}

// It begins again after a pause, after its last kick, and against someone who only stands there
bool begins_again(u32 buddy) {
    if (is_late_for_next_blow(buddy)) return true;
    if (unit::next_blow(buddy) > (s32)moveset::clips(unit_type::moves(unit::type(buddy)), moveset::KICK) - 1) return true;
    return unit::state_flags(buddy) & unit::TARGET_STUNNED;
}

void upgrade(u32 blow) {
    if (blow) shot::state.set(blow, shot::state(blow) | shot::UPGRADED);   // the game writes even where there is none
}

}  // namespace

bool is_late_for_next_blow(u32 one) { return mem_read32(STEPS_NOW) - unit::held_since(one) >= BLOWS_IN_A_ROW; }

void hide_weapon(u32 one) {
    if (const u32 in_hand = unit::in_hand(one)) weapon::flags.set(in_hand, weapon::flags(in_hand) & ~weapon::SHOWN);
}

void note_time_of_blow(u32 one) { unit::held_since.set(one, mem_read32(STEPS_NOW)); }

void throw_blow(CPU* c, u32 one, u32 bone, u32 its_part) {
    if (const u32 blow = new_blow(c, ROUTINE_MAKE_BLOW)) launch_blow(c, blow, one, bone, its_part);
}

// -> which move it strikes with (activity), its two hands in turn
u32 unit_strike(CPU* c, u32 buddy) {
    if (is_late_for_next_blow(buddy)) unit::next_blow.set(buddy, 0);
    if (moveset::clips(unit_type::moves(unit::type(buddy)), moveset::KICK) < 2) unit::next_blow.set(buddy, 0);
    const u32 which = unit::next_blow(buddy);
    const u32 move = which == 0 ? activity::BLOW_1 : which == 1 ? activity::BLOW_2 : 0;
    throw_blow(c, buddy, unit::striking_bones(buddy, 0), unit::UPPER);
    say(c, buddy, STRIKING_VOICE);
    unit::next_blow.set(buddy, unit::next_blow(buddy) ^ 1);
    note_time_of_blow(buddy);
    return move;
}

// The same for a unit of the teams -> which move it strikes with (activity): two blows with its hands, then a kick
u32 unit_strike_in_turn(CPU* c, u32 buddy) {
    if (begins_again(buddy)) unit::next_blow.set(buddy, 0);
    const Blow now = blow_of(unit::next_blow(buddy));
    sounds::play(SWISH, unit::x.at(buddy), SWISH_LOUDNESS);
    hide_weapon(buddy);
    unit::not_hit_steps.set(buddy, (u16)(unit::not_hit_steps(buddy) + 1));

    const u32 routine = unit::state_flags(buddy) & unit::TARGET_STUNNED ? ROUTINE_MAKE_STUNNING_BLOW : ROUTINE_MAKE_BLOW;
    const u32 first = new_blow(c, routine), second = new_blow(c, routine);
    if (first) launch_blow(c, first, buddy, unit::striking_bones(buddy, now.first_bone), now.part);
    if (first && second) launch_blow(c, second, buddy, unit::striking_bones(buddy, now.first_bone + 1), now.part);
    if (powerup_slot(buddy, toy::GUN_FRENZY) == toy::GUN_FRENZY) {
        upgrade(first);
        upgrade(second);
    }
    unit::next_blow.set(buddy, (u16)(unit::next_blow(buddy) + 1));
    note_time_of_blow(buddy);
    return now.move;
}

// ---------------------------------------------------------------- still called by their addresses
u32 unit_strike(CPU* c) { return unit_strike(c, c->r[4]); }   // ENG 8005D0B0
u32 unit_strike_in_turn(CPU* c) { return unit_strike_in_turn(c, c->r[4]); }   // ENG 800627E0
