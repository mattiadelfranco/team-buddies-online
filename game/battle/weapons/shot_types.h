// shot_types.h - what each type of shot (shots_life.cpp says which there are) does in its own way: things.h, behaviours.h.
#pragma once
#include "game/battle/memory/things.h"
#include "game/battle/weapons/shots.h"
#include <vector>

namespace shots {

// What flies. The others are made from it.
struct Shot : Thing {
    using Thing::Thing;
    void end(CPU* c, u32 one, bool free_memory) const override;
    void forget(CPU* c, u32 one, u32 gone) const override;
    ThingKind kind(CPU*, u32) const override { return KIND_SHOT; }
    u32 sort(CPU*, u32) const override { return thing::SHOT; }
    u32 warmth_kept(CPU*, u32) const override { return 0; }

    virtual bool step(CPU* c, u32 one) const;                           // false: it is over
    virtual u32 harm(u32 one) const;                                    // the life it takes from what it hits
    virtual BlowSort blow_sort() const { return BlowSort::NONE; }
    virtual bool hit_what_it_touches(CPU*, u32) const { return false; } // a blow: -> it touches something
};
const Shot& type_of_shot(u32 one);

extern const Shot& SHOT;
extern const Shot& BLAST;
extern const Shot& PUDDLE;
extern const Shot& MINE;
const Shot& blow_of(BlowSort sort);

const std::vector<const Thing*>& types();

} // namespace shots
