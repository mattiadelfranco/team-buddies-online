// unit_list.cpp - the rewrite's units family: the round of all the units of a battle, once for every step of the
// rules, and the way through the list of the Buddies.
//
// Where the units are kept and what is in the lists: unit_places.h.
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/unit_places.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
constexpr u32 FREE_ITS_PLACE = 3;                    // own_routine::END's second argument: end it and free its place
const u32 BATTLE_CLOCK = ra(0x800BDF98u);
const u32 NO_CHATTER = ra(0x8004D934u);              // not 0: the units say nothing by themselves
const u32 ROUTINE_CHATTER = ra(0x800406ACu);         // () now and then a unit says something
const u32 ROUTINE_COUNT_KILL = ra(0x8007A8C4u);      // (the dead, the team that hit it last)
const u32 ROUTINE_REPLACE_STEERED = ra(0x800A0454u); // () a player whose Buddy is gone gets another one to steer
const u32 ROUTINE_BRING_BACK = ra(0x8005EDA0u);      // (a place in the list of returns)

// The round of one unit: its turn, then its death once it has no life left, then the end of its place
void round_of(CPU* c, u32 one, u32 dying) {
    call_own(c, one, own_routine::TURN);
    const s32 life_left = (s16)(unit::life(one) - unit::hurt(one));
    const u32 state = unit::state_flags(one);
    if (life_left > 0 && !(state & unit::GONE)) return;
    if (!(state & dying)) {
        call_own(c, one, own_routine::DIE);
    } else if (state & unit::REMOVED) {
        call_game(c, ROUTINE_COUNT_KILL, one, unit::struck_by(one));
        call_own(c, one, own_routine::END, FREE_ITS_PLACE);
    }
}

// `dying` says which flags tell that a unit's death has begun: a Buddy's removal is one, the others' is not
//
// The game's round keeps the list's address in s3, and by a fault of its own the computer's aim looks at that register
// (GAME 800CDF60, ai_aim.cpp), so it is there in ours too.
void round_of_list(CPU* c, const UnitPlaces& places, u32 dying) {
    const u32 S3 = 19;
    const u32 before = c->r[S3];
    c->r[S3] = places.first;
    u32 place = game_list::first(places.list);
    while (place != game_list::END) {
        const u32 one = places.at(place);
        place = places.next(place);                  // before its turn, which may free its place
        round_of(c, one, dying);
    }
    c->r[S3] = before;
}

void bring_back_the_dead(CPU* c) {
    const UnitPlaces places = return_places();
    const u32 now = mem_read32(BATTLE_CLOCK);
    u32 place = game_list::first(places.list);
    while (place != game_list::END) {
        const u32 waiting = places.at(place);
        place = places.next(place);
        if ((u32)(s32)unit_return::when(waiting) < now) call_game(c, ROUTINE_BRING_BACK, waiting);
    }
}

}  // namespace

// GAME 800E399C (): the round of all units, once a step
void units_round(CPU* c) {
    if (!mem_read32(NO_CHATTER)) call_game(c, ROUTINE_CHATTER);
    round_of_list(c, buddy_places(), unit::GONE);
    call_game(c, ROUTINE_REPLACE_STEERED);
    round_of_list(c, placed_unit_places(), unit::DYING);
    round_of_list(c, animal_unit_places(), unit::DYING);
    bring_back_the_dead(c);
}
