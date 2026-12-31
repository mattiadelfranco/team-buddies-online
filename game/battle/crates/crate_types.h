// crate_types.h - the types of what the crates are about (things.h, behaviours.h): a crate, a special crate, a team's pad and a
// drop zone.
#pragma once
#include "game/battle/memory/things.h"
#include <vector>

namespace crates {

// A crate, or a pile of them
struct Crate : Thing {
    using Thing::Thing;
    void end(CPU* c, u32 one, bool free_its_place) const override;
    void forget(CPU* c, u32 one, u32 gone) const override;
    ThingKind kind(CPU*, u32) const override { return KIND_CRATE; }
    u32 sort(CPU*, u32) const override { return thing::CRATE; }
    void leave_battle(CPU* c, u32 one) const override;
    void be_hit(CPU* c, u32 one, u32 by) const override;
    u32 warmth_kept(CPU*, u32) const override { return 0; }

    virtual void set_holder(CPU* c, u32 one, u32 holder) const;         // who carries it, 0 no one
};
const Crate& type_of_crate(u32 one);

extern const Crate& CRATE;
extern const Crate& SPECIAL_CRATE;              // with a fuse: the ball of a Bomb Ball battle, and a script's (special_crates.h)
extern const Thing& PAD;
extern const Observer& DROP_ZONE;               // no thing: it only counts the crates that lie in it

std::vector<const Thing*> types();              // all but the drop zone's

} // namespace crates
