// scenery_life.cpp - the rewrite, family OURS_SCENERY: how a thing of the scenery begins and ends, and what it answers when
// asked what it is. Most of these are in its table of routines (thing::routines).
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/physics/bodies.h"
#include "scenery.h"

namespace scenery_ours {
namespace {

const u32 ROUTINES_OF_SCENERY = ra(0x80053E54u); // the table of routines of a thing of the scenery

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
    physics::make_single(one);
    stop_moving(one);
    lists::take_out_of_battle(c, one);
}

void make(CPU* c, u32 one, bool in_battle) {
    constexpr u32 RADIUS = 256, HEIGHT = 512;
    lists::begin_thing(c, one, in_battle);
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
}

void end(CPU* c, u32 one) {
    clear_flag(thing::body_flags, one, thing::IN_BATTLE);
    thing::routines.set(one, ROUTINES_OF_SCENERY);
    leave_battle(c, one);
    lists::end_thing(c, one, false);
}

u32 sort_of(u32 one) {
    constexpr u32 SORT_OF_FLAGGED = 13;
    const u32 flags = scenery::flags(one);
    return flags & scenery::BASE ? thing::BUILT : flags & scenery::SORT_13 ? SORT_OF_FLAGGED : thing::STRUCTURE;
}

u32 points_of(u32 one) { return (u16)scenery_type::points(scenery::type(one)); }

void forget(u32 one, u32 gone) {
    if (scenery::falling_pile(one) == gone) scenery::falling_pile.set(one, 0);
    if (scenery::inhabitant(one) == gone) scenery::inhabitant.set(one, 0);
    bodies::forget_touched(one, gone);
}

void point_out(u32 one, u32 order, u32 steps) {
    bodies::point_out(one, order, steps);
    start_moving(one);
}

void let_in(u32 one, u32 who) {
    scenery::inhabitant.set(one, who);
    if (who) lists::start_to_watch(one, who);
}

void let_out(u32 one, u32 who) {
    if (!who || scenery::inhabitant(one) != who) return;
    lists::watch_once_less(one, who);
    scenery::inhabitant.set(one, 0);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/scenery.inc)
u32 make(CPU* c) { return make(c, c->r[4], c->r[5] != 0), c->r[4]; }                                        // ENG 8008F8A8
void end(CPU* c) { end(c, c->r[4]); }                                                                       // ENG 8008F954
void leave(CPU* c) { leave_battle(c, c->r[4]); }                                                            // ENG 8008F9DC
u32 tell_kind(CPU*) { return KIND_SCENERY; }                                                                // ENG 8008F9A0
u32 tell_sort(CPU* c) { return sort_of(c->r[4]); }                                                          // ENG 8008F9A8
u32 tell_points(CPU* c) { return points_of(c->r[4]); }                                                      // ENG 80091DDC
void forget(CPU* c) { forget(c->r[4], c->r[5]); }                                                           // ENG 80091DF0
void is_ordered_about(CPU* c) { point_out(c->r[4], c->r[5], c->r[6]); }                                     // ENG 80092030
void comes_in(CPU* c) { let_in(c->r[4], c->r[5]); }                                                         // ENG 80091FC4
void goes_out(CPU* c) { let_out(c->r[4], c->r[5]); }                                                        // ENG 80091FEC

} // namespace scenery_ours
