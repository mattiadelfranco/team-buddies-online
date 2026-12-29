// things.cpp - from a thing to its type (things.h).
#include "game/battle/memory/things.h"
#include "game/recompiled/game_call.h"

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

} // namespace

// No family has types of its own yet. The first one that does puts them here: its marks are looked for before BY_TABLE answers.
const Thing& type_of_thing(u32) { return BY_TABLE; }
const Observer& type_of_observer(u32) { return BY_TABLE; }
