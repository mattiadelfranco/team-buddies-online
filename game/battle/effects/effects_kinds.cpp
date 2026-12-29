// effects_kinds.cpp - the rewrite, family OURS_EFFECTS: how each kind of effect but the clouds is made, moves and ends
// (effects.h). A puff and a flash stay where they are and follow a row of EffectNumbers; a feather flutters down; a spark
// flies, falls and shrinks on the ground.
#include "effects.h"
#include "game/battle/camera/view_routines.h"
#include "game/battle/map/ground.h"
#include "game/data/effect_numbers.h"

namespace effects {
namespace {

const u32 CHANCE = ra(0x800BC8C8u);                // the last number drawn

// The record of a puff or of a flash says which row it follows by the row's place in the disc's program, like the mark of its type
// (behaviours.h): so the memory stays the one of the game's own routines, as long as there are any beside ours
struct Rows {
    u32 first, bytes, count;

    u32 mark_of(u32 kind) const { return first + kind * bytes; }
    u32 kind_of(u32 mark) const {
        const u32 kind = (mark - first) / bytes;
        if (kind >= count || mark_of(kind) != mark) fatal("effects: no row has the mark %08X", mark);
        return kind;
    }
};
const Rows PUFF_ROWS{ra(0x800BC90Cu), 24, EffectNumbers::PUFFS}, FLASH_ROWS{ra(0x800BC8CCu), 16, EffectNumbers::FLASHES};

constexpr u32 COLOUR = 0xFFFFFF, GREY = 0x808080;

void change_colour(u32 effect, u32 by) { seen_effect::colour.set(effect, (seen_effect::colour(effect) + by) & COLOUR); }
s32 ground_under_effect(u32 effect) { return terrain::height_at(seen_effect::place(effect, 0), seen_effect::place(effect, 2)); }
void one_step_older(u32 effect) { puff_effect::age.set(effect, (u16)(puff_effect::age(effect) + 1)); }

}  // namespace

u32 seen_chance() {
    constexpr u32 FACTOR = 6251, ADDED = 162767;
    const u32 next = mem_read32(CHANCE) * FACTOR + ADDED;
    mem_write32(CHANCE, next);
    return next;
}

void begin_any(u32 effect, u32 at, s32 blend, const Effect& type) {
    const bool mixes = blend != HIDES_WHAT_IS_BEHIND;
    copy_place(effect, at);
    seen_effect::drawn_aside.set(effect, 0, 0);
    seen_effect::drawn_aside.set(effect, 1, 0);
    seen_effect::primitive.set(effect, mixes ? seen_effect::PICTURE | seen_effect::SEE_THROUGH : seen_effect::PICTURE);
    seen_effect::blend.set(effect, mixes ? (u8)blend : 0);
    seen_effect::flags.set(effect, seen_effect::UNKNOWN_01);
    seen_effect::routines.set(effect, type.mark);
}

void end_effect(u32 effect, bool frees_place) {
    seen_effect::routines.set(effect, effect_types::IS_OVER.mark);
    if (frees_place) give_back_effect(effect);
}

// ---------------------------------------------------------------- a puff

u32 make_puff_at(u32 effect, u32 at, s32 blend, PuffKind kind) {
    if (!effect) return 0;
    const PuffCourse& course = effect_numbers().puffs[kind];
    begin_any(effect, at, blend, effect_types::PUFF);
    puff_effect::age.set(effect, 0);
    puff_effect::course.set(effect, PUFF_ROWS.mark_of(kind));
    seen_effect::size.set(effect, (u16)course.size);
    seen_effect::colour.set(effect, course.colour);
    seen_effect::turn.set(effect, 0);
    const bool other_picture = (seen_chance() & 31) < 17;
    seen_effect::look.set(effect, other_picture ? 1 : 0);
    return effect;
}

bool step_puff(u32 puff) {
    const PuffCourse& course = effect_numbers().puffs[PUFF_ROWS.kind_of(puff_effect::course(puff))];
    one_step_older(puff);
    seen_effect::y.set(puff, (u16)(seen_effect::y(puff) - course.rise));

    const s32 size = (s16)seen_effect::size(puff), growth = course.size_step;
    if (growth > 0 ? size < course.last_size : size > course.last_size) seen_effect::size.set(puff, (u16)(size + growth));

    if (seen_effect::colour(puff) <= course.colour_loss) return false;
    change_colour(puff, 0 - course.colour_loss);
    return true;
}

// ---------------------------------------------------------------- a flash

u32 make_flash_at(u32 effect, u32 at, s32 size, u8 look, FlashKind kind) {
    if (!effect) return 0;
    begin_any(effect, at, seen_effect::ADDED, effect_types::FLASH);
    seen_effect::size.set(effect, (u16)size);
    seen_effect::colour.set(effect, 0);
    seen_effect::turn.set(effect, 0);
    seen_effect::look.set(effect, look);
    puff_effect::age.set(effect, 0);
    puff_effect::course.set(effect, FLASH_ROWS.mark_of(kind));
    return effect;
}

bool step_flash(u32 flash) {
    const u32 kind = FLASH_ROWS.kind_of(puff_effect::course(flash)), age = puff_effect::age(flash);
    const FlashCourse& course = effect_numbers().flashes[kind];
    if (kind == GROWING_FLASH && age) {
        const s32 size = (s16)seen_effect::size(flash);
        seen_effect::size.set(flash, (u16)(size + (size >> 2)));
    }
    if (age < course.brightens) change_colour(flash, course.gain);
    else if (age < course.lasts) change_colour(flash, 0 - course.loss);
    else return false;
    one_step_older(flash);
    return true;
}

// ---------------------------------------------------------------- a feather

u32 make_feather_at(u32 effect, u32 at, const Vector& direction, u32 size) {
    constexpr u8 PICTURE_OF_IT = 32;
    if (!effect) return 0;
    begin_any(effect, at, HIDES_WHAT_IS_BEHIND, effect_types::FEATHER);
    feather_effect::swing.set(effect, random_number() & (shots::ONE - 1));
    seen_effect::size.set(effect, (u16)size);
    seen_effect::colour.set(effect, GREY);
    seen_effect::turn.set(effect, 0);
    seen_effect::look.set(effect, PICTURE_OF_IT);
    feather_effect::ground.set(effect, ground_under_effect(effect));
    const auto by_chance = [](s32 way) { return (s16)((way >> 8) + (s32)(random_number() & 15) - 8); };
    seen_effect::speed.set(effect, 0, by_chance(direction.x));
    seen_effect::speed.set(effect, 1, by_chance(direction.y));
    seen_effect::speed.set(effect, 2, by_chance(direction.z));
    return effect;
}

// It swings to and fro like a pendulum hung above it, and falls ever faster, until it is under the ground
bool step_feather(u32 feather) {
    constexpr s32 SWING_STEP = 128, WIDEST = 512;  // angles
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

// -> whether it goes on
bool shrink(u32 spark, u32 by) {
    if ((s16)seen_effect::size(spark) <= SMALLEST) return false;
    seen_effect::size.set(spark, (u16)(seen_effect::size(spark) - by - ((u32)seen_effect::turn_speed(spark) & 7)));
    return true;
}

// It falls and is as low as the ground was where it began: is it now? -> whether it goes on
bool land(u32 spark) {
    if (!view_blocks::holds(spark)) return false;     // nobody would see it lie there
    const s32 ground = ground_under_effect(spark), y = seen_effect::place(spark, 1);
    spark_effect::ground.set(spark, ground);
    if (y < ground) return true;
    const bool came_from_below = y - seen_effect::speed(spark, 1) >= ground;
    if (came_from_below) return false;
    seen_effect::y.set(spark, (u16)ground);
    spark_effect::landed.set(spark, 1);
    return true;
}
}  // namespace

u32 make_spark_at(u32 effect, u32 at, const Vector& speed, u32 size) {
    constexpr u32 COLOUR_OF_IT = 0xC08860;
    constexpr s32 HIGHEST_GROUND = 4096;           // so far above the ground it does not look yet whether it lands
    if (!effect) return 0;
    begin_any(effect, at, seen_effect::ADDED, effect_types::SPARK);
    spark_effect::landed.set(effect, 0);
    seen_effect::size.set(effect, (u16)size);
    seen_effect::colour.set(effect, COLOUR_OF_IT);
    seen_effect::turn.set(effect, (s16)(random_number() & (shots::ONE - 1)));
    seen_effect::look.set(effect, PLAIN_SPARK);
    spark_effect::ground.set(effect, ground_under_effect(effect) - HIGHEST_GROUND);
    write_vector(seen_effect::speed.at(effect, 0), speed);
    seen_effect::turn_speed.set(effect, (s16)(32 - (s32)(random_number() & 63)));
    return effect;
}

bool step_spark(u32 spark) {
    constexpr s32 GRAVITY = 4;
    if (spark_effect::landed(spark)) return shrink(spark, 8);
    const bool falls = seen_effect::speed(spark, 1) > 0;
    if (falls && seen_effect::place(spark, 1) >= spark_effect::ground(spark)) {
        const bool goes_on = seen_effect::look(spark) == PLAIN_SPARK ? land(spark) : shrink(spark, 16);
        if (!goes_on) return false;
    }
    seen_effect::speed.set(spark, 1, (s16)(seen_effect::speed(spark, 1) + GRAVITY));
    write_vector(spark, sum(vector_at(spark), vector_at(seen_effect::speed.at(spark, 0))));
    seen_effect::turn.set(spark, (s16)((seen_effect::turn(spark) + seen_effect::turn_speed(spark) * 8) & (shots::ONE - 1)));
    return true;
}

namespace {
// As the game gives them: an address, which is only read when there is an effect to make
Vector vector_for(u32 effect, u32 at) { return effect ? vector_at(at) : Vector{}; }
}

// ---- still called by their addresses (recomp/effects.inc)
u32  make_puff(CPU* c) { return make_puff_at(c->r[4], c->r[5], blend_of_byte(c->r[6]), (PuffKind)PUFF_ROWS.kind_of(c->r[7])); } // ENG 80085EA8
u32  step_puff(CPU* c) { return step_puff(c->r[4]); }                                                      // ENG 80085FE4
u32  make_flash(CPU* c) { return make_flash_at(c->r[4], c->r[5], (s16)c->r[6], (u8)c->r[7], (FlashKind)FLASH_ROWS.kind_of(stacked_argument(c, 0))); } // ENG 80086090
u32  step_flash(CPU* c) { return step_flash(c->r[4]); }                                                    // ENG 80086164
u32  make_feather(CPU* c) { return make_feather_at(c->r[4], c->r[5], vector_for(c->r[4], c->r[6]), c->r[7]); }    // ENG 80086CE0
u32  step_feather(CPU* c) { return step_feather(c->r[4]); }                                                // ENG 80086E04
u32  make_spark(CPU* c) { return make_spark_at(c->r[4], c->r[5], vector_for(c->r[4], c->r[6]), c->r[7]); }    // ENG 80086F1C
u32  step_spark(CPU* c) { return step_spark(c->r[4]); }                                                    // ENG 80087008
void end_puff(CPU* c) { end_effect(c->r[4], frees_its_place(c->r[5])); }                                   // ENG 80085F90
void end_flash(CPU* c) { end_effect(c->r[4], frees_its_place(c->r[5])); }                                  // ENG 80086110
void end_cloud(CPU* c) { end_effect(c->r[4], frees_its_place(c->r[5])); }                                  // ENG 80086B30
void end_feather(CPU* c) { end_effect(c->r[4], frees_its_place(c->r[5])); }                                // ENG 80086C8C
void end_spark(CPU* c) { end_effect(c->r[4], frees_its_place(c->r[5])); }                                  // ENG 80086EC8

}
