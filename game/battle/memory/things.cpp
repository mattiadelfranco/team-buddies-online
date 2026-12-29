// things.cpp - from a thing to its type (things.h).
#include "game/battle/memory/things.h"
#include "game/battle/crates/crate_types.h"
#include "game/battle/effects/effects.h"
#include "game/battle/items/items.h"
#include "game/battle/memory/lists.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/vehicles/vehicle_types.h"
#include "game/battle/weapons/shot_types.h"
#include "game/battle/weapons/weapons.h"
#include "game/recompiled/game_call.h"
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

namespace {

// Stands for the types of the families that have none of ours yet: asks the game's table, whose address is the record's mark, as
// call_own does. Only what all things are asked is here. A family leaves it whole, with all its types at once; when the last one
// has, this type goes, with call_own and call_method.
struct ByTable final : Thing {
    using Thing::Thing;
    enum Row : u32 { END = 1, FORGET, KIND, SORT, STANDS_ALONE, LEAVE_BATTLE, IS_HIT, POINTED_OUT, LOSES_LIFE, WARMTH_KEPT };

    static u32 ask(CPU* c, u32 one, Row row, u32 first = 0, u32 second = 0) {
        return call_method(c, watcher::routines(one), row, one, first, second);
    }

    void end(CPU* c, u32 one, bool free_memory) const override {
        const u32 FOR_GOOD = 3, KEEP_MEMORY = 0;
        ask(c, one, END, free_memory ? FOR_GOOD : KEEP_MEMORY);
    }
    void forget(CPU* c, u32 one, u32 gone) const override { ask(c, one, FORGET, gone); }
    ThingKind kind(CPU* c, u32 one) const override { return (ThingKind)ask(c, one, KIND); }
    u32 sort(CPU* c, u32 one) const override { return ask(c, one, SORT); }
    bool stands_alone(CPU* c, u32 one) const override { return ask(c, one, STANDS_ALONE) != 0; }
    void leave_battle(CPU* c, u32 one) const override { ask(c, one, LEAVE_BATTLE); }
    void be_hit(CPU* c, u32 one, u32 by) const override { ask(c, one, IS_HIT, by); }
    void point_out(CPU* c, u32 one, u32 order, u32 steps) const override { ask(c, one, POINTED_OUT, order, steps); }
    bool lose_life(CPU* c, u32 one, u32 how_much) const override { return ask(c, one, LOSES_LIFE, how_much) != 0; }
    u32 warmth_kept(CPU* c, u32 one) const override { return ask(c, one, WARMTH_KEPT); }
};
const ByTable BY_TABLE{0};

// The types of the families that have theirs
std::vector<const Thing*> all_types() {
    std::vector<const Thing*> all = crates::types();
    all.insert(all.end(), shots::types().begin(), shots::types().end());
    all.push_back(&items::ITEM);
    all.push_back(&weapons::WEAPON);
    all.insert(all.end(), vehicles_ours::types().begin(), vehicles_ours::types().end());
    return all;
}

const Thing& type_with(u32 mark) {
    static const Behaviours<Thing> k_types("thing", all_types(), BY_TABLE);
    const Thing* its = k_types.find(mark);
    return its ? *its : BY_TABLE;
}

// Those that watch and are no things
const Observer* watcher_with(u32 mark) {
    static const Behaviours<Observer> k_types("observer", {&crates::DROP_ZONE}, BY_TABLE);
    return k_types.find(mark);
}

} // namespace

const Thing& type_of_thing(u32 one) { return type_with(thing::routines(one)); }
const Observer& type_of_observer(u32 one) {
    const u32 mark = watcher::routines(one);
    const Observer* its = watcher_with(mark);
    return its ? *its : type_with(mark);
}
