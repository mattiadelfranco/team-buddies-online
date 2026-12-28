// unit_list.cpp - the rewrite's units family: the round of all the units of a battle, once for every step of the
// rules, and the way through the list of the Buddies.
//
// The game keeps units in three lists: the Buddies, the units a level places (farmers, soldiers ...) and the animals.
// A list has a fixed row of places; the ones in use are chained by their numbers, so that one can be freed in the
// middle of the round.
#include "game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's lists
constexpr u32 LIST_END = 0xFFFF;                     // no more places
constexpr Field<u32> LIST_FIRST{8};                  // the number of the first place in use
constexpr Field<u16> LIST_FIRST_SHORT{8};            // the same, as the round reads the list of returns
constexpr Field<u32> LIST_NEXT{12};                  // -> for each place the number of the next, 16 bits each
const u32 BUDDY_LIST = ra(0x8010C230u), PLACED_LIST = ra(0x8010E6DCu), ANIMAL_LIST = ra(0x8010E6F4u), RETURN_LIST = ra(0x8010E70Cu);
const u32 BUDDIES_OF_GAME = ra(0x80110058u);         // where the Buddies are, unless the port has moved them
constexpr u32 PLACED_BYTES = 904, ANIMAL_BYTES = 960;

// a unit that died and is to come back: a place in the list of returns
namespace unit_return {
constexpr u32 SIZE = 16;
constexpr Field<s16> when{4};                        // the battle's clock at which it comes
}

// ---------------------------------------------------------------- the game's routines and places used here
constexpr Field<u32> TURN{116}, DIE{108}, END{12};   // in the table of a type's routines (unit::routines), 8 bytes each: what
                                                     // is added to the unit's address, then the routine
constexpr u32 FREE_ITS_PLACE = 3;                    // END's second argument: end it and free its place
const u32 BATTLE_CLOCK = ra(0x800BDF98u);
const u32 NO_CHATTER = ra(0x8004D934u);              // not 0: the units say nothing by themselves
const u32 ROUTINE_CHATTER = ra(0x800406ACu);         // () now and then a unit says something
const u32 ROUTINE_COUNT_KILL = ra(0x8007A8C4u);      // (the dead, the team that hit it last)
const u32 ROUTINE_REPLACE_STEERED = ra(0x800A0454u); // () a player whose Buddy is gone gets another one to steer
const u32 ROUTINE_BRING_BACK = ra(0x8005EDA0u);      // (a place in the list of returns)

u32 buddies_at() { return units_moved() ? units_at() : BUDDIES_OF_GAME; }

u32 next_in(u32 list, u32 place) { return mem_read16(LIST_NEXT(list) + place * 2); }

// Calls one of the routines of a unit's type
void call_own(CPU* c, u32 one, const Field<u32>& routine, u32 argument = 0) {
    const u32 routines = unit::routines(one);
    const s32 adjust = (s16)mem_read16(routine.at(routines) - 4);
    call_game(c, routine(routines), one + adjust, argument);
}

// The round of one unit: its turn, then its death once it has no life left, then the end of its place
void round_of(CPU* c, u32 one, u32 dying) {
    call_own(c, one, TURN);
    const s32 life_left = (s16)(unit::life(one) - unit::hurt(one));
    const u32 state = unit::state_flags(one);
    if (life_left > 0 && !(state & unit::GONE)) return;
    if (!(state & dying)) {
        call_own(c, one, DIE);
    } else if (state & unit::REMOVED) {
        call_game(c, ROUTINE_COUNT_KILL, one, unit::struck_by(one));
        call_own(c, one, END, FREE_ITS_PLACE);
    }
}

// `dying` says which flags tell that a unit's death has begun: a Buddy's removal is one, the others' is not
void round_of_list(CPU* c, u32 list, u32 first_unit, u32 unit_bytes, u32 dying) {
    u32 place = LIST_FIRST(list);
    while (place != LIST_END) {
        const u32 one = first_unit + place * unit_bytes;
        place = next_in(list, place);                // before its turn, which may free its place
        round_of(c, one, dying);
    }
}

void bring_back_the_dead(CPU* c) {
    const u32 now = mem_read32(BATTLE_CLOCK);
    u32 place = LIST_FIRST_SHORT(RETURN_LIST);
    while (place != LIST_END) {
        const u32 waiting = unit_returns_at() + place * unit_return::SIZE;
        place = next_in(RETURN_LIST, place);
        if ((u32)(s32)unit_return::when(waiting) < now) call_game(c, ROUTINE_BRING_BACK, waiting);
    }
}

u32 buddy_in(u32 place) { return buddies_at() + place * unit::SIZE; }

u32 first_buddy() {
    const u32 place = LIST_FIRST(BUDDY_LIST);
    return place == LIST_END ? 0 : buddy_in(place);
}

}  // namespace

// GAME 800E399C (): the round of all units, once a step
bool units_round(CPU* c) {
    if (!mem_read32(NO_CHATTER)) call_game(c, ROUTINE_CHATTER);
    round_of_list(c, BUDDY_LIST, buddies_at(), unit::SIZE, unit::GONE);
    call_game(c, ROUTINE_REPLACE_STEERED);
    round_of_list(c, PLACED_LIST, NPC_UNITS, PLACED_BYTES, unit::DYING);
    round_of_list(c, ANIMAL_LIST, animals_at(), ANIMAL_BYTES, unit::DYING);
    bring_back_the_dead(c);
    return true;
}

// GAME 800E38E8 () -> the first Buddy of the list, 0 none
bool units_first(CPU* c) {
    c->r[2] = first_buddy();
    return true;
}

// GAME 800E3D7C (unit) -> the Buddy after it, the first again after the last, or when asked with 0
bool units_next(CPU* c) {
    const u32 buddy = c->r[4];
    const u32 place = buddy ? next_in(BUDDY_LIST, unit::list_place(buddy)) : LIST_END;
    c->r[2] = place == LIST_END ? first_buddy() : buddy_in(place);
    return true;
}
