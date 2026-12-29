// unit_end.cpp - the rewrite's units family: how a unit's record is made and unmade, one part of it after the other, and
// what it forgets when something else is gone.
//
// The game builds a unit on what all things have, then on what all that walks has. A record that is made or unmade has the
// table of routines of the part it has just then, so that nobody asks it for what is not there.
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/lists.h"
#include "game/battle/models/figures.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_BODY_BEGIN = ra(0x8007CBACu);      // (a body)
const u32 ROUTINE_MAKE_MIND = ra(0x800CCA4Cu);       // (a mind): without orders
const u32 ROUTINE_END_MIND = ra(0x800CCF9Cu);        // (a mind, flags)
const u32 KEEPS_ITS_MEMORY = 2;                      // of those flags: a mind is a part of its unit
const u32 ROUTINE_END_THING = ra(0x800769ECu);       // (a thing, flags): with the weapon in its hands
const u32 ROUTINE_THING_FORGETS = ra(0x80076954u);   // (a thing, another that is no more)
const u32 ROUTINE_LEAVE_TEAM = ra(0x80078D8Cu);      // (a team, a unit): out of its members
const u32 ROUTINE_LEAVE_VIEWS = ra(0x800A0130u);     // (a unit): no view follows it any more
const u32 ROUTINE_FREE_PLACE = ra(0x800E3770u);      // (a unit): its place in the list of units
const u32 ROUTINE_GET_OUT = ra(0x80057D94u);         // (a unit): of its vehicle

const u32 WALKER_ROUTINES = ra(0x80051C94u);         // own_routine of anything that walks and thinks,
const u32 BUDDY_ROUTINES = ra(0x80051E34u);          // of a unit of the teams,
const u32 COMMON_ROUTINES = ra(0x80051F5Cu);         // and of a species that has nothing of its own

constexpr u8 LONG_AGO = 255;                         // of unit::attack_age

void stop_sound(u32 sound) {
    if (sound) sounds::stop(sound);
}

// ---------------------------------------------------------------- forgetting
void forget_as_walker(CPU* c, u32 buddy, u32 gone) {
    if (unit::target(buddy) == gone) {
        unit::target.set(buddy, 0);
        unit::aim_returns.set(buddy, 1);
    }
    if (unit::carries(buddy) == gone) unit::carries.set(buddy, 0);
    if (unit::stands_on(buddy) == gone) unit::stands_on.set(buddy, 0);
    if (unit::vehicle(buddy) == gone) call_game(c, ROUTINE_GET_OUT, buddy);
    if (unit::grabbed(buddy) == gone) {
        unit::grabbed.set(buddy, 0);
        unit::gait_number.set(buddy, 0);
    }
    if (unit::held_by(buddy) == gone) {
        unit::held_by.set(buddy, 0);
        unit::state_flags.set(buddy, unit::state_flags(buddy) & ~unit::CAUGHT);
    }
    call_game(c, ROUTINE_THING_FORGETS, buddy, gone);
}

void forget_as_buddy(u32 buddy, u32 gone) {
    if (unit::carries(buddy) == gone) clear_vector(buddy + unit::CARRIED_AT);
    for (u32 hand = 0; hand < unit::lost_hands.count; hand++)
        if (unit::lost_hands(buddy, hand) == gone) unit::lost_hands.set(buddy, hand, 0);
    if (unit::robbed_by(buddy) == gone) unit::robbed_by.set(buddy, 0);
    if (unit::last_attacker(buddy) == gone) {
        unit::last_attacker.set(buddy, 0);
        unit::attack_age.set(buddy, LONG_AGO);
    }
}

// ---------------------------------------------------------------- unmaking
void end_picture(u32 buddy) {
    if (!unit::skeleton(buddy)) return;
    free_picture(unit::skeleton(buddy));
    unit::skeleton.set(buddy, 0);
}

void end_as_buddy(CPU* c, u32 buddy) {
    unit::routines.set(buddy, BUDDY_ROUTINES);
    end_picture(buddy);
    lists::take_out_of_battle(c, buddy);
    stop_sound(unit::shield_sound(buddy));
    call_game(c, ROUTINE_LEAVE_VIEWS, buddy);
    unit_end_as_walker(c, buddy, false);
}

}  // namespace

void free_picture(u32 picture) {
    figure::model.set(picture, 0);
    if (figure::bones(picture)) {
        figures::give_back_bones(figure::bones(picture));
        figure::bones.set(picture, 0);
    }
    figures::give_back_figure(picture);
}

// A unit with nothing in it yet, a place in one of the lists of units -> the same
u32 unit_make_bare(CPU* c, u32 buddy) {
    lists::make_bare(buddy);
    call_game(c, ROUTINE_BODY_BEGIN, buddy + unit::BODY);
    call_game(c, ROUTINE_MAKE_MIND, buddy + unit::MIND);
    unit::routines.set(buddy, BUDDY_ROUTINES);
    return buddy;
}

// The end of what it has as something that walks and thinks
void unit_end_as_walker(CPU* c, u32 buddy, bool free_place) {
    unit::routines.set(buddy, WALKER_ROUTINES);
    if (unit::team(buddy)) call_game(c, ROUTINE_LEAVE_TEAM, unit::team(buddy), buddy);
    stop_sound(unit::long_sound(buddy));
    call_game(c, ROUTINE_END_MIND, buddy + unit::MIND, KEEPS_ITS_MEMORY);
    call_game(c, ROUTINE_END_THING, buddy, free_place);
}

// The end of a unit of the teams. free_place: its place in the list can be taken again
void unit_end(CPU* c, u32 buddy, bool free_place) {
    end_as_buddy(c, buddy);
    if (free_place) call_game(c, ROUTINE_FREE_PLACE, buddy);
}

// The same for the common species. The thing has left before the second time: that does nothing
void unit_end_common(CPU* c, u32 buddy, bool free_place) {
    unit::routines.set(buddy, COMMON_ROUTINES);
    end_picture(buddy);
    lists::take_out_of_battle(c, buddy);
    end_as_buddy(c, buddy);
    if (free_place) call_game(c, ROUTINE_FREE_PLACE, buddy);
}

// Something is no more: with nothing that a unit of the teams can point with does it still point at it
void unit_forget(CPU* c, u32 buddy, u32 gone) {
    forget_as_buddy(buddy, gone);
    forget_as_walker(c, buddy, gone);
}

// ---------------------------------------------------------------- still called by their addresses
// 1 of the flags the old form of an end is given: the record's place can be taken again
static bool frees_place(u32 flags) { return (flags & 1) != 0; }
u32 unit_make_bare(CPU* c) { return unit_make_bare(c, c->r[4]); }   // ENG 8005EF4C
void unit_end(CPU* c) { unit_end(c, c->r[4], frees_place(c->r[5])); }   // ENG 8005F368
void unit_end_common(CPU* c) { unit_end_common(c, c->r[4], frees_place(c->r[5])); }   // ENG 800651B0
void unit_forget(CPU* c) { unit_forget(c, c->r[4], c->r[5]); }   // ENG 8005F450
void unit_end_as_walker(CPU* c) { unit_end_as_walker(c, c->r[4], frees_place(c->r[5])); }   // ENG 80054834
void unit_leave(CPU* c) { lists::take_out_of_battle(c, c->r[4]); }   // ENG 8005F430: it leaves the battlefield as any thing does
void unit_forget_as_walker(CPU* c) { forget_as_walker(c, c->r[4], c->r[5]); }   // ENG 80059818
