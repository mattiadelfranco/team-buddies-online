// things.cpp - from a thing to its type (things.h).
#include "game/battle/memory/things.h"
#include "game/battle/ai/minds.h"
#include "game/battle/buddies/species_types.h"
#include "game/battle/crates/crate_types.h"
#include "game/battle/effects/effects.h"
#include "game/battle/items/items.h"
#include "game/battle/map/scenery.h"
#include "game/battle/memory/lists.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/rules/rules.h"
#include "game/battle/vehicles/vehicle_types.h"
#include "game/battle/weapons/shot_types.h"
#include "game/battle/weapons/weapons.h"
#include "game/recompiled/region.h"

void Thing::end(CPU* c, u32 one, bool) const { lists::end_thing(c, one); }
void Thing::forget(CPU*, u32 one, u32 gone) const { bodies::forget_touched(one, gone); }
bool Thing::stands_alone(CPU*, u32) const { return true; }
void Thing::leave_battle(CPU* c, u32 one) const { lists::take_out_of_battle(c, one); }
void Thing::point_out(CPU*, u32 one, u32 order, u32 steps) const { bodies::point_out(one, order, steps); }
bool Thing::lose_life(CPU*, u32 one, u32 how_much) const { return bodies::lose_life(one, (s32)how_much); }

// ENG 80075F1C: it hops, and sparks fly
void Thing::be_hit(CPU* c, u32 one, u32 by) const {
    const s16 HOP = 5, UPWARDS = -3200;
    thing::speed.set(one, 1, UPWARDS);
    thing::y.set(one, (s16)(thing::y(one) - HOP));
    thing::body_flags.set(one, (thing::body_flags(one) & ~unit::ON_THING) | unit::JUMPED);
    effects::show_hit(c, by);
}

void ArmedThing::use_ammunition(u32 one, u32 used) const { bodies::use_ammunition(one, used); }
bool ArmedThing::hidden_from(u32 one, u32 who, bool) const { return bodies::is_invisible_to(one, who); }

namespace {

template <class Base> struct Unmade final : Base {
    using Base::Base;
    ThingKind kind(CPU*, u32) const override { return KIND_UNIT; }
    u32 sort(CPU*, u32) const override { return 0; }
    u32 warmth_kept(CPU*, u32) const override { return 0; }
};

// Nothing but a number by which others watch it
struct Bare final : Observer {
    using Observer::Observer;
    void end(CPU*, u32 one, bool) const override { lists::end_bare(one); }
    void forget(CPU*, u32, u32) const override {}
};

std::vector<const ArmedThing*> armed_types() {
    std::vector<const ArmedThing*> all(species::types().begin(), species::types().end());
    all.insert(all.end(), vehicles_ours::types().begin(), vehicles_ours::types().end());
    all.push_back(&ANY_ARMED);
    return all;
}

// The types of the families that have theirs
std::vector<const Thing*> all_types() {
    std::vector<const Thing*> all = crates::types();
    all.insert(all.end(), shots::types().begin(), shots::types().end());
    all.push_back(&items::ITEM);
    all.push_back(&weapons::WEAPON);
    all.push_back(&scenery_ours::SCENERY);
    all.push_back(&ANY_THING);
    for (const ArmedThing* type : armed_types()) all.push_back(type);
    return all;
}

// What watches others: the things, and what is none
std::vector<const Observer*> observer_types() {
    std::vector<const Observer*> all = {&BARE, &ai::MIND, &rules::RULE, &crates::DROP_ZONE};
    for (const Thing* type : all_types()) all.push_back(type);
    return all;
}

} // namespace

const Observer& BARE = Bare{ra(0x800535B8u)};
const Thing& ANY_THING = Unmade<Thing>{ra(0x800535F0u)};
const ArmedThing& ANY_ARMED = Unmade<ArmedThing>{ra(0x80053668u)};

const Thing& type_of_thing(u32 one) {
    static const Behaviours<Thing> k_types("thing", all_types(), ANY_THING);
    return k_types.marked(thing::routines(one));
}

const Observer& type_of_observer(u32 one) {
    static const Behaviours<Observer> k_types("observer", observer_types(), BARE);
    return k_types.marked(watcher::routines(one));
}

const ArmedThing& type_of_armed(u32 one) {
    static const Behaviours<ArmedThing> k_types("armed thing", armed_types(), ANY_ARMED);
    return k_types.marked(thing::routines(one));
}
