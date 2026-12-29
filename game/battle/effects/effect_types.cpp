// effect_types.cpp - the types of effect_types.h. What they do is in effects_*.cpp and marks.cpp.
#include "effect_types.h"
#include "effects.h"
#include "marks.h"

namespace effects {
void Effect::end(CPU*, u32 effect, bool frees_place) const { end_effect(effect, frees_place); }
}

namespace {

using effects::Effect, effects::SmallEffect;

struct Over final : Effect {
    using Effect::Effect;
    bool step(CPU*, u32) const override { return false; }
};

struct Puff final : Effect {
    using Effect::Effect;
    bool step(CPU*, u32 effect) const override { return effects::step_puff(effect); }
};
struct Flash final : Effect {
    using Effect::Effect;
    bool step(CPU*, u32 effect) const override { return effects::step_flash(effect); }
};
struct Spark final : Effect {
    using Effect::Effect;
    bool step(CPU* c, u32 effect) const override { return effects::step_spark(c, effect); }
};
struct Feather final : Effect {
    using Effect::Effect;
    bool step(CPU*, u32 effect) const override { return effects::step_feather(effect); }
};
struct Cloud final : Effect {
    using Effect::Effect;
    bool step(CPU*, u32 effect) const override { return effects::step_cloud(effect); }
};

// ---------------------------------------------------------------- the marks
struct PuffOfThing final : Effect {
    using Effect::Effect;
    bool step(CPU*, u32 mark) const override { return marks::step_puff(mark); }
};
struct Star : Effect {
    using Effect::Effect;
    void end(CPU*, u32 mark, bool frees_place) const override { marks::end_star(mark, frees_place); }
    bool step(CPU*, u32 mark) const override { return marks::step_star(mark); }
};
struct StarRoundHead final : Star {
    using Star::Star;
    bool step(CPU*, u32 mark) const override { return marks::step_star_round_head(mark); }
};
struct SeatMark final : Effect {
    using Effect::Effect;
    bool step(CPU*, u32 mark) const override { return marks::step_seat_mark(mark); }
};
struct RisingMark final : Effect {
    using Effect::Effect;
    bool step(CPU*, u32 mark) const override { return marks::step_rising_mark(mark); }
};
struct Glow final : Effect {
    using Effect::Effect;
    bool step(CPU* c, u32 mark) const override { return marks::step_glow(c, mark); }
};
struct OverHead final : Effect {
    using Effect::Effect;
    void end(CPU* c, u32 mark, bool frees_place) const override { marks::end_over_head(c, mark, frees_place); }
    bool step(CPU* c, u32 mark) const override { return marks::step_over_head(c, mark) != 0; }
};

// ---------------------------------------------------------------- the small effects
struct Burst final : SmallEffect {
    using SmallEffect::SmallEffect;
    bool step(CPU* c, u32 effect) const override { return effects::step_burst(c, effect); }
};
struct EdgeGlow final : SmallEffect {
    using SmallEffect::SmallEffect;
    bool step(CPU*, u32 effect) const override { return effects::step_glow(effect); }
};
struct Piece final : SmallEffect {
    using SmallEffect::SmallEffect;
    bool step(CPU* c, u32 effect) const override { return effects::step_piece(c, effect); }
};
struct Bolt final : SmallEffect {
    using SmallEffect::SmallEffect;
    bool step(CPU*, u32 effect) const override { return effects::step_bolt(effect); }
};

} // namespace

namespace effect_types {
const Effect& IS_OVER = Over{ra(0x80053D9Cu)};
const Effect& PUFF = Puff{ra(0x80053A5Cu)};
const Effect& FLASH = Flash{ra(0x80053A84u)};
const Effect& SPARK = Spark{ra(0x80053AE4u)};
const Effect& FEATHER = Feather{ra(0x80053B0Cu)};
const Effect& CLOUD = Cloud{ra(0x80053B34u)};
const Effect& PUFF_OF_THING = PuffOfThing{ra(0x80053C9Cu)};
const Effect& STAR = Star{ra(0x80053CECu)};
const Effect& STAR_ROUND_HEAD = StarRoundHead{ra(0x80053CC4u)};
const Effect& SEAT_MARK = SeatMark{ra(0x80053D14u)};
const Effect& RISING_MARK = RisingMark{ra(0x80053D3Cu)};
const Effect& GLOW = Glow{ra(0x80053D64u)};
const Effect& OVER_HEAD = OverHead{ra(0x80053C74u)};

static std::vector<const Effect*> all() {
    return {&IS_OVER, &PUFF, &FLASH, &SPARK, &FEATHER, &CLOUD, &PUFF_OF_THING, &STAR, &STAR_ROUND_HEAD, &SEAT_MARK, &RISING_MARK, &GLOW, &OVER_HEAD};
}
} // namespace effect_types

namespace small_effect_types {
const SmallEffect& BURST = Burst{ra(0x80053C2Cu)};
const SmallEffect& EDGE_GLOW = EdgeGlow{ra(0x80053C0Cu)};
const SmallEffect& PIECE = Piece{ra(0x80053BECu)};
const SmallEffect& BOLT = Bolt{ra(0x80053BCCu)};

static std::vector<const SmallEffect*> all() { return {&BURST, &EDGE_GLOW, &PIECE, &BOLT}; }
} // namespace small_effect_types

namespace effects {

const Effect& type_of_effect(u32 effect) {
    static const Behaviours<Effect> k_types("effect", effect_types::all(), effect_types::IS_OVER);
    return k_types.marked(seen_effect::routines(effect));
}

const SmallEffect& type_of_small_effect(u32 effect) {
    static const Behaviours<SmallEffect> k_types("small effect", small_effect_types::all(), small_effect_types::BURST);
    return k_types.marked(small_effect::routines(effect));
}

} // namespace effects
