// crate_types.cpp - the types of crate_types.h. What they do is in crates_*.cpp and special_crates.cpp.
#include "game/battle/crates/crate_types.h"
#include "game/battle/crates/crates.h"
#include "game/battle/crates/special_crates.h"

namespace crates {

void Crate::end(CPU* c, u32 one, bool free_its_place) const { crates::end(c, one, free_its_place); }
void Crate::forget(CPU* c, u32 one, u32 gone) const { thing_gone(c, one, gone); }
void Crate::leave_battle(CPU* c, u32 one) const { leave_all(c, one); }
void Crate::be_hit(CPU* c, u32 one, u32 by) const { hit(c, one, by); }
void Crate::set_holder(CPU*, u32 one, u32 holder) const { crates::set_holder(one, holder); }

namespace {

struct SpecialCrate final : Crate {
    using Crate::Crate;
    void end(CPU* c, u32 one, bool free_its_place) const override { special_crates::end(c, one, free_its_place); }
    void set_holder(CPU* c, u32 one, u32 holder) const override { special_crates::set_holder(c, one, holder); }
};

struct Pad final : Thing {
    using Thing::Thing;
    void end(CPU* c, u32 one, bool) const override { pad_end(c, one); }
    ThingKind kind(CPU*, u32) const override { return KIND_PAD; }
    u32 sort(CPU*, u32) const override { return thing::PAD; }
    u32 warmth_kept(CPU*, u32) const override { return 0; }
};

struct DropZone final : Observer {
    using Observer::Observer;
    void end(CPU*, u32 one, bool) const override { zone_end(one); }
    void forget(CPU*, u32 one, u32 gone) const override { zone_lost_one(one, gone); }
};

} // namespace

const Crate& CRATE = Crate{ra(0x800C63D0u)};
const Crate& SPECIAL_CRATE = SpecialCrate{ra(0x800C64C8u)};
const Thing& PAD = Pad{ra(0x800C6440u)};
const Observer& DROP_ZONE = DropZone{ra(0x800C64A0u)};

std::vector<const Thing*> types() { return {&CRATE, &SPECIAL_CRATE, &PAD}; }

const Crate& type_of_crate(u32 one) {
    static const Behaviours<Crate> k_types("crate", {&CRATE, &SPECIAL_CRATE}, CRATE);
    return k_types.marked(thing::routines(one));
}

} // namespace crates
