// effects_kinds.cpp - the rewrite, family OURS_EFFECTS: how each kind of effect but the clouds is made, moves and ends
// (effects.h). A puff and a flash stay where they are and follow a row of the game's; a feather flutters down; a spark
// flies, falls and shrinks on the ground.
#include "effects.h"

namespace effects {
namespace {

// ---- the kinds' tables
const u32 ANY_ROUTINES = ra(0x80053D9Cu);          // what all kinds have in common; a record that is over has this one
const u32 PUFF_ROUTINES = ra(0x80053A5Cu), FLASH_ROUTINES = ra(0x80053A84u), SPARK_ROUTINES = ra(0x80053AE4u),
          FEATHER_ROUTINES = ra(0x80053B0Cu);

const u32 CHANCE = ra(0x800BC8C8u);                // the last number drawn
const u32 GROWING_FLASH = ra(0x800BC8ECu);         // the only row whose flash grows, flash_course

constexpr u32 COLOUR = 0xFFFFFF, GREY = 0x808080;

void change_colour(u32 effect, u32 by) { seen_effect::colour.set(effect, (seen_effect::colour(effect) + by) & COLOUR); }
u32 one_step_older(const Field<u16>& age, u32 effect) {
    age.set(effect, (u16)(age(effect) + 1));
    return 1;
}

// ENG 8008E7AC, the end that all kinds have in common
void end_any(CPU* c) {
    seen_effect::routines.set(c->r[4], ANY_ROUTINES);
    if (c->r[5] & FREE_ITS_PLACE) give_back_effect(c, c->r[4]);
}

}  // namespace

u32 seen_chance() {
    constexpr u32 FACTOR = 6251, ADDED = 162767;
    const u32 next = mem_read32(CHANCE) * FACTOR + ADDED;
    mem_write32(CHANCE, next);
    return next;
}

void begin_any(u32 effect, u32 at, s32 blend, u32 routines) {
    const bool mixes = blend != HIDES_WHAT_IS_BEHIND;
    copy_place(effect, at);
    seen_effect::drawn_aside.set(effect, 0, 0);
    seen_effect::drawn_aside.set(effect, 1, 0);
    seen_effect::primitive.set(effect, mixes ? seen_effect::PICTURE | seen_effect::SEE_THROUGH : seen_effect::PICTURE);
    seen_effect::blend.set(effect, mixes ? (u8)blend : 0);
    seen_effect::flags.set(effect, seen_effect::UNKNOWN_01);
    seen_effect::routines.set(effect, routines);
}

// ---------------------------------------------------------------- a puff

u32 make_puff_at(u32 effect, u32 at, s32 blend, u32 course) {
    if (!effect) return 0;
    begin_any(effect, at, blend, PUFF_ROUTINES);
    puff_effect::age.set(effect, 0);
    puff_effect::course.set(effect, course);
    seen_effect::size.set(effect, puff_course::size(course));
    seen_effect::colour.set(effect, puff_course::colour(course));
    seen_effect::turn.set(effect, 0);
    const bool other_picture = (seen_chance() & 31) < 17;
    seen_effect::look.set(effect, other_picture ? 1 : 0);
    return effect;
}

// ENG 80085EA8: makes a puff.
// in: the effect, -> its place, how it mixes with what is behind it (below 0: not at all), -> its course. out: the effect
u32 make_puff(CPU* c) {
    const s32 blend = (s8)c->r[6];
    return make_puff_at(c->r[4], c->r[5], blend < 0 ? HIDES_WHAT_IS_BEHIND : blend, c->r[7]);
}

// ENG 80085FE4: a step of a puff.
// in: the puff. out: 0 when it is over
u32 step_puff(CPU* c) {
    const u32 puff = c->r[4], course = puff_effect::course(puff);
    one_step_older(puff_effect::age, puff);
    seen_effect::y.set(puff, (u16)(seen_effect::y(puff) - puff_course::rise(course)));

    const s32 size = (s16)seen_effect::size(puff), growth = puff_course::size_step(course), last = puff_course::last_size(course);
    if (growth > 0 ? size < last : size > last) seen_effect::size.set(puff, (u16)(size + growth));

    const u32 loss = puff_course::colour_loss(course);
    if (seen_effect::colour(puff) <= loss) return 0;
    change_colour(puff, 0 - loss);
    return 1;
}

// ---------------------------------------------------------------- a flash

u32 make_flash_at(u32 effect, u32 at, s32 size, u8 look, u32 course) {
    if (!effect) return 0;
    begin_any(effect, at, seen_effect::ADDED, FLASH_ROUTINES);
    seen_effect::size.set(effect, (u16)size);
    seen_effect::colour.set(effect, 0);
    seen_effect::turn.set(effect, 0);
    seen_effect::look.set(effect, look);
    puff_effect::age.set(effect, 0);
    puff_effect::course.set(effect, course);
    return effect;
}

// ENG 80086090: makes a flash of light, black at first.
// in: the effect, -> its place, its size, its picture, -> its course. out: the effect
u32 make_flash(CPU* c) {
    return make_flash_at(c->r[4], c->r[5], (s16)c->r[6], (u8)c->r[7], stacked_argument(c, 0));
}

// ENG 80086164: a step of a flash.
// in: the flash. out: 0 when it is over
u32 step_flash(CPU* c) {
    const u32 flash = c->r[4], course = puff_effect::course(flash), age = puff_effect::age(flash);
    if (course == GROWING_FLASH && age) {
        const s32 size = (s16)seen_effect::size(flash);
        seen_effect::size.set(flash, (u16)(size + (size >> 2)));
    }
    if (age < flash_course::brightens(course)) change_colour(flash, flash_course::gain(course));
    else if (age < flash_course::lasts(course)) change_colour(flash, 0 - flash_course::loss(course));
    else return 0;
    return one_step_older(puff_effect::age, flash);
}

// ---------------------------------------------------------------- a feather

u32 make_feather_at(CPU* c, u32 effect, u32 at, const Vector& direction, u32 size) {
    constexpr u8 PICTURE_OF_IT = 32;
    if (!effect) return 0;
    begin_any(effect, at, HIDES_WHAT_IS_BEHIND, FEATHER_ROUTINES);
    feather_effect::swing.set(effect, random_number(c) & (shots::ONE - 1));
    seen_effect::size.set(effect, (u16)size);
    seen_effect::colour.set(effect, GREY);
    seen_effect::turn.set(effect, 0);
    seen_effect::look.set(effect, PICTURE_OF_IT);
    feather_effect::ground.set(effect, (s32)call_game(c, ROUTINE_GROUND_HEIGHT, effect));
    const auto by_chance = [c](s32 way) { return (s16)((way >> 8) + (s32)(random_number(c) & 15) - 8); };
    seen_effect::speed.set(effect, 0, by_chance(direction.x));
    seen_effect::speed.set(effect, 1, by_chance(direction.y));
    seen_effect::speed.set(effect, 2, by_chance(direction.z));
    return effect;
}

// ENG 80086CE0: makes a feather.
// in: the effect, -> its place, -> which way it is thrown, 4096 long, its size. out: the effect
u32 make_feather(CPU* c) {
    const Vector direction = c->r[4] ? vector_at(c->r[6]) : Vector{};
    return make_feather_at(c, c->r[4], c->r[5], direction, c->r[7]);
}

// ENG 80086E04: a step of a feather: it swings to and fro like a pendulum hung above it, and falls ever faster.
// in: the feather. out: 0 once it is under the ground
u32 step_feather(CPU* c) {
    constexpr s32 SWING_STEP = 128, WIDEST = 512;  // angles
    const u32 feather = c->r[4];
    feather_effect::swing.set(feather, feather_effect::swing(feather) + 1);
    const s32 lean = sine((s32)feather_effect::swing(feather) * SWING_STEP) / 8;
    seen_effect::turn.set(feather, (s16)(lean - WIDEST));
    seen_effect::drawn_aside.set(feather, 0, (s16)(sine(lean) >> 4));
    const s32 lifted = (cosine(lean) - shots::ONE) >> 4;
    seen_effect::drawn_aside.set(feather, 1, (s16)lifted);

    seen_effect::speed.set(feather, 1, (s16)(seen_effect::speed(feather, 1) + 1));
    write_vector(feather, sum(vector_at(feather), vector_at(seen_effect::speed.at(feather, 0))));
    return seen_effect::place(feather, 1) + lifted <= feather_effect::ground(feather);
}

// ---------------------------------------------------------------- a spark

namespace {
constexpr u8 PLAIN_SPARK = 9;                      // the picture of one that lands; those with another shrink as they fall
constexpr s32 SMALLEST = 40;

// -> 0: it is over
u32 shrink(u32 spark, u32 by) {
    if ((s16)seen_effect::size(spark) <= SMALLEST) return 0;
    seen_effect::size.set(spark, (u16)(seen_effect::size(spark) - by - ((u32)seen_effect::turn_speed(spark) & 7)));
    return 1;
}

// It falls and is as low as the ground was where it began: is it now? -> 0: it is over
u32 land(CPU* c, u32 spark) {
    if (!view_blocks::holds(spark)) return 0;      // nobody would see it lie there
    const s32 ground = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, spark), y = seen_effect::place(spark, 1);
    spark_effect::ground.set(spark, ground);
    if (y < ground) return 1;
    const bool came_from_below = y - seen_effect::speed(spark, 1) >= ground;
    if (came_from_below) return 0;
    seen_effect::y.set(spark, (u16)ground);
    spark_effect::landed.set(spark, 1);
    return 1;
}
}  // namespace

u32 make_spark_at(CPU* c, u32 effect, u32 at, const Vector& speed, u32 size) {
    constexpr u32 COLOUR_OF_IT = 0xC08860;
    constexpr s32 HIGHEST_GROUND = 4096;           // so far above the ground it does not look yet whether it lands
    if (!effect) return 0;
    begin_any(effect, at, seen_effect::ADDED, SPARK_ROUTINES);
    spark_effect::landed.set(effect, 0);
    seen_effect::size.set(effect, (u16)size);
    seen_effect::colour.set(effect, COLOUR_OF_IT);
    seen_effect::turn.set(effect, (s16)(random_number(c) & (shots::ONE - 1)));
    seen_effect::look.set(effect, PLAIN_SPARK);
    spark_effect::ground.set(effect, (s32)call_game(c, ROUTINE_GROUND_HEIGHT, effect) - HIGHEST_GROUND);
    write_vector(seen_effect::speed.at(effect, 0), speed);
    seen_effect::turn_speed.set(effect, (s16)(32 - (s32)(random_number(c) & 63)));
    return effect;
}

// ENG 80086F1C: makes a spark.
// in: the effect, -> its place, -> its speed, its size. out: the effect
u32 make_spark(CPU* c) {
    const Vector speed = c->r[4] ? vector_at(c->r[6]) : Vector{};
    return make_spark_at(c, c->r[4], c->r[5], speed, c->r[7]);
}

// ENG 80087008: a step of a spark.
// in: the spark. out: 0 when it is over
u32 step_spark(CPU* c) {
    constexpr s32 GRAVITY = 4;
    const u32 spark = c->r[4];
    if (spark_effect::landed(spark)) return shrink(spark, 8);
    const bool falls = seen_effect::speed(spark, 1) > 0;
    if (falls && seen_effect::place(spark, 1) >= spark_effect::ground(spark)) {
        const u32 goes_on = seen_effect::look(spark) == PLAIN_SPARK ? land(c, spark) : shrink(spark, 16);
        if (!goes_on) return 0;
    }
    seen_effect::speed.set(spark, 1, (s16)(seen_effect::speed(spark, 1) + GRAVITY));
    write_vector(spark, sum(vector_at(spark), vector_at(seen_effect::speed.at(spark, 0))));
    seen_effect::turn.set(spark, (s16)((seen_effect::turn(spark) + seen_effect::turn_speed(spark) * 8) & (shots::ONE - 1)));
    return 1;
}

// ---------------------------------------------------------------- the ends: ENG 80085F90, 80086110, 80086B30, 80086C8C, 80086EC8
// in: the effect, FREE_ITS_PLACE or 0
void end_puff(CPU* c) { end_any(c); }
void end_flash(CPU* c) { end_any(c); }
void end_cloud(CPU* c) { end_any(c); }
void end_feather(CPU* c) { end_any(c); }
void end_spark(CPU* c) { end_any(c); }

}
