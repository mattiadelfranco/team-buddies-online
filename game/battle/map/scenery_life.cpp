// scenery_life.cpp - the rewrite, family OURS_SCENERY: how a thing of the scenery begins and ends, and what it answers when
// asked what it is. Most of these are in its table of routines (thing::routines).
#include "game/battle/sounds/battle_sounds.h"
#include "scenery.h"

namespace scenery_ours {
namespace {

const u32 ROUTINES_OF_SCENERY = ra(0x80053E54u); // the table of routines of a thing of the scenery
const u32 ROUTINE_MAKE_THING = ra(0x800757DCu);  // (a record, whether the battle is to know of it): what all things have, at rest
const u32 ROUTINE_END_THING = ra(0x800758DCu);   // (a thing, free its memory too)
const u32 ROUTINE_LEAVE = ra(0x80075964u);       // (a thing): no list and no one's pointer has it any more
const u32 ROUTINE_OUT_OF_TOUCH = ra(0x80081BE0u); // (a thing): nothing can touch it any more
const u32 ROUTINE_FORGET = ra(0x80076954u);      // (a thing, one that ends): it no longer notes that it touched that
const u32 ROUTINE_FLASH_FOR_ORDER = ra(0x800767FCu);   // (a thing, which order, how many steps): it flashes, the way that order has

} // namespace

void leave_battle(CPU* c, u32 one) {
    if (has(one, scenery::BASE)) {
        if (const u32 its_team = team_of_base(one); can_have_siren(its_team)) {
            const u32 siren = siren_sound_at(team::number(its_team));
            if (const u32 sound = mem_read32(siren)) {
                sounds::stop(sound);
                mem_write32(siren, 0);
            }
        }
    }
    shots::call_game(c, ROUTINE_OUT_OF_TOUCH, one);
    stop_moving(one);
    shots::call_game(c, ROUTINE_LEAVE, one);
}

// ENG 8008F8A8 (a record, whether the battle is to know of it) -> the same: a thing of the scenery without a model yet
u32 make(CPU* c) {
    const u32 one = c->r[4];
    constexpr u32 RADIUS = 256, HEIGHT = 512;
    shots::call_game(c, ROUTINE_MAKE_THING, one, c->r[5]);
    thing::routines.set(one, ROUTINES_OF_SCENERY);
    set_flag(thing::body_flags, one, thing::IN_BATTLE);

    const u32 its_body = one + thing::BODY;
    body::shape.set(its_body, body::PILLAR);
    body::radius.set(its_body, RADIUS);
    body::radius_squared.set(its_body, RADIUS * RADIUS);
    body::pillar_height.set(its_body, HEIGHT);

    scenery::flags.set(one, 0);
    scenery::base.set(one, 0);
    scenery::inhabitant.set(one, 0);
    scenery::attacker.set(one, 0);
    scenery::previous_moving.set(one, 0);
    scenery::next_moving.set(one, 0);
    for (u32 axis = 0; axis < scenery::AXES; axis++) {
        scenery::bend.set(one, axis, 0);
        scenery::lean.set(one, axis, 0);
    }
    scenery::blink_steps.set(one, 0);
    scenery::hidden_crates.set(one, 0);
    scenery::falling_pile.set(one, 0);
    scenery::last_pile.set(one, 0);
    scenery::door_open.set(one, 0);
    scenery::shutter_open.set(one, 0);
    return one;
}

// ENG 8008F954 (it)
void end(CPU* c) {
    const u32 one = c->r[4];
    clear_flag(thing::body_flags, one, thing::IN_BATTLE);
    thing::routines.set(one, ROUTINES_OF_SCENERY);
    leave_battle(c, one);
    shots::call_game(c, ROUTINE_END_THING, one, 0);
}

// ENG 8008F9DC (it)
void leave(CPU* c) { leave_battle(c, c->r[4]); }

// ENG 8008F9A0 () -> what sort of record it is
u32 tell_kind(CPU*) { return KIND_SCENERY; }

// ENG 8008F9A8 (it) -> what the computer takes it for (thing::Sort)
u32 tell_sort(CPU* c) {
    constexpr u32 SORT_OF_FLAGGED = 13;
    const u32 flags = scenery::flags(c->r[4]);
    return flags & scenery::BASE ? thing::BUILT : flags & scenery::SORT_13 ? SORT_OF_FLAGGED : thing::STRUCTURE;
}

// ENG 80091DDC (it) -> what it is worth
u32 tell_points(CPU* c) { return (u16)scenery_type::points(scenery::type(c->r[4])); }

// ENG 80091DF0 (it, something it pointed at): that is no more
void forget(CPU* c) {
    const u32 one = c->r[4], gone = c->r[5];
    if (scenery::falling_pile(one) == gone) scenery::falling_pile.set(one, 0);
    if (scenery::inhabitant(one) == gone) scenery::inhabitant.set(one, 0);
    shots::call_game(c, ROUTINE_FORGET, one, gone);
}

// ENG 80092030 (it, which order, how many steps): a player's order is about it, and it flashes to show that
void is_ordered_about(CPU* c) {
    const u32 one = c->r[4];
    shots::call_game(c, ROUTINE_FLASH_FOR_ORDER, one, c->r[5], c->r[6]);
    start_moving(one);
}

// ENG 80091FC4 (it, a unit or 0): the unit is inside from now on
void comes_in(CPU* c) {
    const u32 one = c->r[4], who = c->r[5];
    scenery::inhabitant.set(one, who);
    if (who) lists::start_to_watch(one, who);
}

// ENG 80091FEC (it, a unit): the unit is no longer inside, if it was
void goes_out(CPU* c) {
    const u32 one = c->r[4], who = c->r[5];
    if (!who || scenery::inhabitant(one) != who) return;
    lists::watch_once_less(one, who);
    scenery::inhabitant.set(one, 0);
}

} // namespace scenery_ours
