// unit_end.cpp - the rewrite's units family: how a unit's record is made and unmade, one part of it after the other, and
// what it forgets when something else is gone.
//
// The game builds a unit on what all things have, then on what all that walks has. A record that is made or unmade has the
// table of routines of the part it has just then, so that nobody asks it for what is not there.
#include "game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_WATCHER_BEGIN = ra(0x80074AB0u);   // (a record): one that nobody watches
const u32 ROUTINE_BODY_BEGIN = ra(0x8007CBACu);      // (a body)
const u32 ROUTINE_MAKE_MIND = ra(0x800CCA4Cu);       // (a mind): without orders
const u32 ROUTINE_END_MIND = ra(0x800CCF9Cu);        // (a mind, flags)
const u32 KEEPS_ITS_MEMORY = 2;                      // of those flags: a mind is a part of its unit
const u32 ROUTINE_END_THING = ra(0x800769ECu);       // (a thing, flags): with the weapon in its hands
const u32 ROUTINE_THING_LEAVES = ra(0x80075964u);    // (a thing): off the ground's square, and no one points at it any more
const u32 ROUTINE_THING_FORGETS = ra(0x80076954u);   // (a thing, another that is no more)
const u32 ROUTINE_LEAVE_TEAM = ra(0x80078D8Cu);      // (a team, a unit): out of its members
const u32 ROUTINE_LEAVE_VIEWS = ra(0x800A0130u);     // (a unit): no view follows it any more
const u32 ROUTINE_FREE_PLACE = ra(0x800E3770u);      // (a unit): its place in the list of units
const u32 ROUTINE_FREE_FIGURE = ra(0x800AE058u);     // (the bones of an animated figure)
const u32 ROUTINE_FREE_DRAWN = ra(0x800ADAB0u);      // (what is drawn for a thing)
const u32 ROUTINE_STOP_SOUND = ra(0x8003E4B4u);
const u32 ROUTINE_GET_OUT = ra(0x80057D94u);         // (a unit): of its vehicle

const u32 WALKER_ROUTINES = ra(0x80051C94u);         // own_routine of anything that walks and thinks,
const u32 BUDDY_ROUTINES = ra(0x80051E34u);          // of a unit of the teams,
const u32 COMMON_ROUTINES = ra(0x80051F5Cu);         // and of a species that has nothing of its own

constexpr u32 AND_ITS_PLACE = 1;                     // of an END's flags: the record's place can be taken again
constexpr u8 LONG_AGO = 255;                         // of unit::attack_age

void stop_sound(CPU* c, u32 sound) {
    if (sound) call_game(c, ROUTINE_STOP_SOUND, sound);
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
void end_as_walker(CPU* c, u32 buddy, u32 flags) {
    unit::routines.set(buddy, WALKER_ROUTINES);
    if (unit::team(buddy)) call_game(c, ROUTINE_LEAVE_TEAM, unit::team(buddy), buddy);
    stop_sound(c, unit::long_sound(buddy));
    call_game(c, ROUTINE_END_MIND, buddy + unit::MIND, KEEPS_ITS_MEMORY);
    call_game(c, ROUTINE_END_THING, buddy, flags);
}

void end_picture(CPU* c, u32 buddy) {
    if (!unit::skeleton(buddy)) return;
    free_picture(c, unit::skeleton(buddy));
    unit::skeleton.set(buddy, 0);
}

void end_as_buddy(CPU* c, u32 buddy) {
    unit::routines.set(buddy, BUDDY_ROUTINES);
    end_picture(c, buddy);
    call_game(c, ROUTINE_THING_LEAVES, buddy);
    stop_sound(c, unit::shield_sound(buddy));
    call_game(c, ROUTINE_LEAVE_VIEWS, buddy);
    end_as_walker(c, buddy, 0);
}

}  // namespace

void free_picture(CPU* c, u32 picture) {
    figure::model.set(picture, 0);
    if (figure::bones(picture)) {
        call_game(c, ROUTINE_FREE_FIGURE, figure::bones(picture));
        figure::bones.set(picture, 0);
    }
    call_game(c, ROUTINE_FREE_DRAWN, picture);
}

// ---------------------------------------------------------------- the routines
// ENG 8005EF4C (a record) -> the same: a unit with nothing in it yet, a place in one of the lists of units
bool unit_make_bare(CPU* c) {
    const u32 buddy = c->r[4];
    call_game(c, ROUTINE_WATCHER_BEGIN, buddy);
    call_game(c, ROUTINE_BODY_BEGIN, buddy + unit::BODY);
    call_game(c, ROUTINE_MAKE_MIND, buddy + unit::MIND);
    unit::routines.set(buddy, BUDDY_ROUTINES);
    c->r[2] = buddy;
    return true;
}

// ENG 80054834 (unit, flags): the end of what it has as something that walks and thinks
bool unit_end_as_walker(CPU* c) {
    end_as_walker(c, c->r[4], c->r[5]);
    return true;
}

// ENG 8005F368 (unit, AND_ITS_PLACE): the end of a unit of the teams
bool unit_end(CPU* c) {
    const u32 buddy = c->r[4], flags = c->r[5];
    end_as_buddy(c, buddy);
    if (flags & AND_ITS_PLACE) call_game(c, ROUTINE_FREE_PLACE, buddy);
    return true;
}

// ENG 800651B0 (unit, AND_ITS_PLACE): the same for the common species. The thing has left before the second time: that does nothing
bool unit_end_common(CPU* c) {
    const u32 buddy = c->r[4], flags = c->r[5];
    unit::routines.set(buddy, COMMON_ROUTINES);
    end_picture(c, buddy);
    call_game(c, ROUTINE_THING_LEAVES, buddy);
    end_as_buddy(c, buddy);
    if (flags & AND_ITS_PLACE) call_game(c, ROUTINE_FREE_PLACE, buddy);
    return true;
}

// ENG 8005F430 (unit): it leaves the battlefield as any thing does
bool unit_leave(CPU* c) {
    call_game(c, ROUTINE_THING_LEAVES, c->r[4]);
    return true;
}

// ENG 80059818 (unit, a thing that is no more): as something that walks it no longer points at it in any way
bool unit_forget_as_walker(CPU* c) {
    forget_as_walker(c, c->r[4], c->r[5]);
    return true;
}

// ENG 8005F450 (unit, a thing that is no more): the same with all that a unit of the teams can point at
bool unit_forget(CPU* c) {
    const u32 buddy = c->r[4], gone = c->r[5];
    forget_as_buddy(buddy, gone);
    forget_as_walker(c, buddy, gone);
    return true;
}
