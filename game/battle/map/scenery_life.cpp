// scenery_life.cpp - the rewrite, family OURS_SCENERY: how a thing of the scenery begins and ends, and what it answers when
// asked what it is, as other things are (things.h).
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/physics/bodies.h"
#include "scenery.h"

namespace scenery_ours {

void make(CPU* c, u32 one, bool in_battle) {
    constexpr u32 RADIUS = 256, HEIGHT = 512;
    lists::begin_thing(c, one, in_battle);
    thing::routines.set(one, SCENERY.mark);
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

namespace {

struct Scenery final : Thing {
    using Thing::Thing;
    void end(CPU* c, u32 one, bool free_memory) const override;
    void forget(CPU* c, u32 one, u32 gone) const override;
    ThingKind kind(CPU*, u32) const override { return KIND_SCENERY; }
    u32 sort(CPU* c, u32 one) const override;
    void leave_battle(CPU* c, u32 one) const override;
    void be_hit(CPU* c, u32 one, u32 by) const override { take_blow(c, one, by); }
    void point_out(CPU* c, u32 one, u32 order, u32 steps) const override;
    u32 warmth_kept(CPU*, u32 one) const override { return (u16)scenery_type::warmth_kept(scenery::type(one)); }
};

// Its record stays: all the scenery of a level is in one row
void Scenery::end(CPU* c, u32 one, bool) const {
    clear_flag(thing::body_flags, one, thing::IN_BATTLE);
    thing::routines.set(one, mark);
    leave_battle(c, one);
    lists::end_thing(c, one);
}

// Something it may point at is no more
void Scenery::forget(CPU* c, u32 one, u32 gone) const {
    if (scenery::falling_pile(one) == gone) scenery::falling_pile.set(one, 0);
    if (scenery::inhabitant(one) == gone) scenery::inhabitant.set(one, 0);
    Thing::forget(c, one, gone);
}

u32 Scenery::sort(CPU*, u32 one) const {
    constexpr u32 SORT_OF_FLAGGED = 13;
    const u32 flags = scenery::flags(one);
    return flags & scenery::BASE ? thing::BUILT : flags & scenery::SORT_13 ? SORT_OF_FLAGGED : thing::STRUCTURE;
}

// Nothing meets it any more and it takes no more steps
void Scenery::leave_battle(CPU* c, u32 one) const {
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
    Thing::leave_battle(c, one);
}

// It takes steps for as long as it flashes
void Scenery::point_out(CPU* c, u32 one, u32 order, u32 steps) const {
    Thing::point_out(c, one, order, steps);
    start_moving(one);
}

} // namespace

const Thing& SCENERY = Scenery{ra(0x80053E54u)};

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
void end(CPU* c) { SCENERY.end(c, c->r[4], false); }                                                        // ENG 8008F954
void leave(CPU* c) { SCENERY.leave_battle(c, c->r[4]); }                                                    // ENG 8008F9DC
u32 tell_kind(CPU*) { return KIND_SCENERY; }                                                                // ENG 8008F9A0
u32 tell_sort(CPU* c) { return SCENERY.sort(c, c->r[4]); }                                                  // ENG 8008F9A8
u32 tell_warmth_kept(CPU* c) { return SCENERY.warmth_kept(c, c->r[4]); }                                         // ENG 80091DDC
void forget(CPU* c) { SCENERY.forget(c, c->r[4], c->r[5]); }                                                // ENG 80091DF0
void is_ordered_about(CPU* c) { SCENERY.point_out(c, c->r[4], c->r[5], c->r[6]); }                          // ENG 80092030
void comes_in(CPU* c) { let_in(c->r[4], c->r[5]); }                                                         // ENG 80091FC4
void goes_out(CPU* c) { let_out(c->r[4], c->r[5]); }                                                        // ENG 80091FEC

} // namespace scenery_ours
