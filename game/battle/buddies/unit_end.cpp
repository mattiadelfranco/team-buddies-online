// unit_end.cpp - how a unit's record is made and unmade, one part of it after the other, and
// what it forgets when something else is gone.
//
// A unit is what all things are, then what all that walks is. A record that is unmade is of the type of the part it still has
// just then, so that nobody asks it for what is not there.
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/lists.h"
#include "game/battle/models/figures.h"
#include "game/battle/ai/minds.h"
#include "game/battle/memory/unit_places.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/physics/physics.h"
#include "game/battle/teams/teams.h"
#include "units.h"

namespace {

constexpr u8 LONG_AGO = 255;                         // of unit::attack_age

void stop_sound(u32 sound) {
    if (sound) sounds::stop(sound);
}

// ---------------------------------------------------------------- forgetting
}  // namespace

// Something is no more: it does not point at that any more
void unit_forget_as_walker(CPU* c, u32 buddy, u32 gone) {
    if (unit::target(buddy) == gone) {
        unit::target.set(buddy, 0);
        unit::aim_returns.set(buddy, 1);
    }
    if (unit::carries(buddy) == gone) unit::carries.set(buddy, 0);
    if (unit::stands_on(buddy) == gone) unit::stands_on.set(buddy, 0);
    if (unit::vehicle(buddy) == gone) unit_get_out(c, buddy);
    if (unit::grabbed(buddy) == gone) {
        unit::grabbed.set(buddy, 0);
        unit::gait_number.set(buddy, 0);
    }
    if (unit::held_by(buddy) == gone) {
        unit::held_by.set(buddy, 0);
        unit::state_flags.set(buddy, unit::state_flags(buddy) & ~unit::CAUGHT);
    }
    bodies::forget_touched(buddy, gone);
}

namespace {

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
void end_as_buddy(CPU* c, u32 buddy) {
    unit::routines.set(buddy, species::BUDDY.mark);
    unit_end_picture(buddy);
    lists::take_out_of_battle(c, buddy);
    stop_sound(unit::shield_sound(buddy));
    teams::views_leave(c, buddy);
    unit_end_as_walker(c, buddy);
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

void unit_end_picture(u32 buddy) {
    if (!unit::skeleton(buddy)) return;
    free_picture(unit::skeleton(buddy));
    unit::skeleton.set(buddy, 0);
}

// A unit with nothing in it yet, a place in one of the lists of units -> the same
u32 unit_make_bare(u32 buddy) {
    lists::make_bare(buddy);
    physics::make_new(buddy + unit::BODY);
    ai::mind_make(buddy + unit::MIND);
    unit::routines.set(buddy, species::BUDDY.mark);
    return buddy;
}

// The end of what it has as something that walks and thinks
void unit_end_as_walker(CPU* c, u32 buddy) {
    unit::routines.set(buddy, species::ANY_UNIT.mark);
    if (unit::team(buddy)) teams::remove_member(unit::team(buddy), buddy);
    stop_sound(unit::long_sound(buddy));
    ai::mind_end(c, buddy + unit::MIND);
    bodies::end_armed_thing(c, buddy);
}

// The end of a unit of the teams. free_place: its place in the list can be taken again
void unit_end(CPU* c, u32 buddy, bool free_place) {
    end_as_buddy(c, buddy);
    if (free_place) unit_places::buddy_is_gone(buddy);
}

// Something is no more: with nothing that a unit of the teams can point with does it still point at it
void unit_forget(CPU* c, u32 buddy, u32 gone) {
    forget_as_buddy(buddy, gone);
    unit_forget_as_walker(c, buddy, gone);
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
// 1 of the flags the old form of an end is given: the record's place can be taken again
static bool frees_place(u32 flags) { return (flags & 1) != 0; }
u32 unit_make_bare(CPU* c) { return unit_make_bare(c->r[4]); }   // ENG 8005EF4C
void unit_end(CPU* c) { unit_end(c, c->r[4], frees_place(c->r[5])); }   // ENG 8005F368
void unit_end_common(CPU* c) { species::COMMANDO.end(c, c->r[4], frees_place(c->r[5])); }   // ENG 800651B0
void unit_forget(CPU* c) { unit_forget(c, c->r[4], c->r[5]); }   // ENG 8005F450
void unit_end_as_walker(CPU* c) { unit_end_as_walker(c, c->r[4]); }   // ENG 80054834
void unit_leave(CPU* c) { lists::take_out_of_battle(c, c->r[4]); }   // ENG 8005F430: it leaves the battlefield as any thing does
void unit_forget_as_walker(CPU* c) { unit_forget_as_walker(c, c->r[4], c->r[5]); }   // ENG 80059818
