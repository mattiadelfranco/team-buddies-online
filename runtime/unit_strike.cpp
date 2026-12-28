// unit_strike.cpp - the rewrite's units family: a blow with bare hands, as it begins.
#include "game_records.h"
#include "units.h"

namespace {

const u32 ROUTINE_TAKE_PLACE = ra(0x80106E34u);      // () -> a free place of the list of shots
const u32 ROUTINE_MAKE_BLOW = ra(0x8010D284u);       // (that place, 1) -> the blow, a kind of shot
const u32 STEPS_NOW = ra(0x800BDF98u);               // the steps of the rules since the battle began
const u32 LIST_OF_SHOTS = ra(0x801198F8u);           // (game_list)

constexpr u32 BLOWS_IN_A_ROW = 126;                  // steps: one later than this begins with the first hand again
constexpr u32 STRIKING_VOICE = 59;

}  // namespace

bool is_late_for_next_blow(u32 one) { return mem_read32(STEPS_NOW) - unit::held_since(one) >= BLOWS_IN_A_ROW; }

void note_time_of_blow(u32 one) { unit::held_since.set(one, mem_read32(STEPS_NOW)); }

void throw_blow(CPU* c, u32 one, u32 bone, u32 its_part) {
    if (game_list::used(LIST_OF_SHOTS) >= shots_most()) return;
    const u32 blow = call_game(c, ROUTINE_MAKE_BLOW, call_game(c, ROUTINE_TAKE_PLACE), 1);
    if (!blow) return;
    c->r[6] = bone;
    c->r[7] = its_part;
    call_own(c, blow, own_routine::LAUNCH, one);
}

// ENG 8005D0B0 (unit) -> which move it strikes with (activity), its two hands in turn
bool unit_strike(CPU* c) {
    const u32 buddy = c->r[4];
    if (is_late_for_next_blow(buddy)) unit::next_blow.set(buddy, 0);
    if (moveset::clips(unit_type::moves(unit::type(buddy)), moveset::KICK) < 2) unit::next_blow.set(buddy, 0);
    const u32 which = unit::next_blow(buddy);
    const u32 move = which == 0 ? activity::BLOW_1 : which == 1 ? activity::BLOW_2 : 0;
    throw_blow(c, buddy, unit::striking_bones(buddy, 0), unit::UPPER);
    say(c, buddy, STRIKING_VOICE);
    unit::next_blow.set(buddy, unit::next_blow(buddy) ^ 1);
    note_time_of_blow(buddy);
    c->r[2] = move;
    return true;
}
