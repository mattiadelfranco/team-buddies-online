// shot_types.cpp - the types of shots (shot_types.h). What they do is in shots_*.cpp.
#include "game/battle/weapons/shot_types.h"
#include "game/recompiled/region.h"

namespace shots {

void Shot::end(CPU* c, u32 one, bool free_memory) const { shots::end(c, one, free_memory); }
void Shot::forget(CPU* c, u32 one, u32 gone) const { shots::forget(c, one, gone); }
bool Shot::step(CPU* c, u32 one) const { return shots::step(c, one); }
u32 Shot::harm(u32 one) const { return damage(one); }

namespace {

struct Blow : Shot {
    BlowSort its_sort;
    constexpr Blow(u32 its_mark, BlowSort sort) : Shot(its_mark), its_sort(sort) {}
    void forget(CPU* c, u32 one, u32 gone) const override { forget_striker(one, gone); }
    bool step(CPU* c, u32 one) const override { return step_blow(c, one); }
    u32 harm(u32 one) const override { return blow_damage(one); }
    BlowSort blow_sort() const override { return its_sort; }
    bool hit_what_it_touches(CPU* c, u32 one) const override { return blow_touches(c, one, true); }
};

struct Grab final : Blow {
    constexpr explicit Grab(u32 its_mark) : Blow(its_mark, BlowSort::THIRD) {}
    bool hit_what_it_touches(CPU* c, u32 one) const override { return third_blow_touches(c, one, true); }
};

struct Blast final : Shot {
    using Shot::Shot;
    bool step(CPU* c, u32 one) const override { return step_blast(c, one), false; }
};

struct Puddle final : Shot {
    using Shot::Shot;
    bool step(CPU* c, u32 one) const override { return step_puddle(c, one); }
};

struct Mine final : Shot {
    using Shot::Shot;
    bool step(CPU* c, u32 one) const override { return step_mine(c, one); }
};

const Blow FIRST_BLOW{ra(0x800C81E4u), BlowSort::FIRST};
const Blow SECOND_BLOW{ra(0x800C8134u), BlowSort::SECOND};
const Grab THIRD_BLOW{ra(0x800C8084u)};

} // namespace

const Shot& SHOT = Shot{ra(0x800C7F44u)};
const Shot& BLAST = Blast{ra(0x800C833Cu)};
const Shot& PUDDLE = Puddle{ra(0x800C8294u)};
constexpr u32 MARK_OF_OURS = 1;                    // the disc has no such shot: no address of a table of its is as low
const Shot& MINE = Mine{MARK_OF_OURS};

const Shot& blow_of(BlowSort sort) {
    switch (sort) {
    case BlowSort::SECOND: return SECOND_BLOW;
    case BlowSort::THIRD: return THIRD_BLOW;
    default: return FIRST_BLOW;
    }
}

namespace {
const std::vector<const Shot*>& all_shots() {
    static const std::vector<const Shot*> k_all = {&SHOT, &FIRST_BLOW, &SECOND_BLOW, &THIRD_BLOW, &BLAST, &PUDDLE, &MINE};
    return k_all;
}
}

const std::vector<const Thing*>& types() {
    static const std::vector<const Thing*> k_all(all_shots().begin(), all_shots().end());
    return k_all;
}

const Shot& type_of_shot(u32 one) {
    static const Behaviours<Shot> k_types("shot", all_shots(), SHOT);
    return k_types.marked(shot::routines(one));
}

} // namespace shots
