// effect_types.h - the types of the effects and of the small effects (behaviours.h): what one does in each step, and what more
// there is to do as it ends. What an effect is: effects.h; the marks, which go with a thing: marks.h.
#pragma once
#include "game/battle/memory/behaviours.h"

namespace effects {

struct Effect : Behaviour {
    using Behaviour::Behaviour;
    virtual void end(CPU* c, u32 effect, bool frees_place) const;       // frees_place: its place in the list is free again
    virtual bool step(CPU* c, u32 effect) const = 0;                    // -> whether it goes on
};
const Effect& type_of_effect(u32 effect);

// They all end alike (end_small_effect)
struct SmallEffect : Behaviour {
    using Behaviour::Behaviour;
    virtual bool step(CPU* c, u32 effect) const = 0;                    // -> whether it goes on
};
const SmallEffect& type_of_small_effect(u32 effect);

} // namespace effects

namespace effect_types {
using effects::Effect;

extern const Effect& IS_OVER;                   // of a record that no effect has now
extern const Effect& PUFF;
extern const Effect& FLASH;
extern const Effect& SPARK;
extern const Effect& FEATHER;
extern const Effect& CLOUD;

extern const Effect& PUFF_OF_THING;             // the marks
extern const Effect& STAR;                      // over who is in ice
extern const Effect& STAR_ROUND_HEAD;
extern const Effect& SEAT_MARK;
extern const Effect& RISING_MARK;
extern const Effect& GLOW;
extern const Effect& OVER_HEAD;                 // what a buddy says, or what an order is about
} // namespace effect_types

namespace small_effect_types {
using effects::SmallEffect;

extern const SmallEffect& BURST;                // a mark on the ground too; every small effect becomes one as it ends
extern const SmallEffect& EDGE_GLOW;
extern const SmallEffect& PIECE;
extern const SmallEffect& BOLT;
} // namespace small_effect_types
