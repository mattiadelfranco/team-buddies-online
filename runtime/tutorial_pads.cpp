// tutorial_pads.cpp - the rewrite's tutorial family: a lesson has two teams, and says on which two of the level's pads they
// build. Each pad looks for the base beside it.
#include "tutorial.h"

namespace tutorial {
namespace {

const u32 ROUTINE_LEVEL_PART = ra(0x800ABD04u);      // (part) -> what the level says there
constexpr u32 LEVEL_PADS = 0;                        // the number of the part with its pads (level_pads)
constexpr u32 TEAMS_OF_LESSON = 2;
constexpr s16 PAD_SIDE = 512;
constexpr s32 PAD_THICKNESS = 256;

void set_corner(u32 number, u32 level_pad) {
    const u32 pad = pad_at(number);
    pad::x.set(pad, level_pads::x(level_pad));
    pad::z.set(pad, level_pads::z(level_pad));
    pad::width.set(pad, PAD_SIDE);
    pad::depth.set(pad, PAD_SIDE);
}

void set_middle(CPU* c, u32 pad) {
    const u32 middle = pad + pad::POSITION;
    position::x.set(middle, (s16)(pad::x(pad) + (u16)pad::width(pad) / 2));
    position::z.set(middle, (s16)(pad::z(pad) + (u16)pad::depth(pad) / 2));
    position::y.set(middle, (s16)(call_game(c, ROUTINE_GROUND_HEIGHT, middle) - PAD_THICKNESS));
}

// The nearest thing of the scenery that is a BASE or a BASE_SIGN and belongs to no base yet, 0 none
u32 nearest_free(u32 sort, s32 x, s32 z) {
    u32 nearest = 0, least = ~0u;
    for (const u32 one : AllScenery()) {
        if (!(scenery::flags(one) & sort) || scenery::base(one) || !is_open(one)) continue;
        const s32 away_x = (s16)(thing::x(one) - x), away_z = (s16)(thing::z(one) - z);
        const u32 distance = (u32)(away_x * away_x) + (u32)(away_z * away_z);
        if (distance >= least) continue;
        least = distance;
        nearest = one;
    }
    return nearest;
}

void give_to_pad(u32 one, u32 pad, u32 colour) {
    if (!one) return;
    scenery::base.set(one, pad);
    scenery::shown_colour.set(one, (s16)colour);
    scenery::own_colour.set(one, (s16)colour);
}

void find_base(u32 number) {
    const u32 pad = pad_at(number), middle = pad + pad::POSITION;
    u32 base = nearest_free(scenery::BASE, pad::x(pad), pad::z(pad));
    u32 sign = base ? nearest_free(scenery::BASE_SIGN, thing::x(base), thing::z(base)) : 0;
    if (!is_open(position::x(middle), position::z(middle))) base = sign = 0;
    pad::base_thing.set(pad, base);
    pad::base_sign.set(pad, sign);
    give_to_pad(base, pad, team::colour(team_at(number)));
    give_to_pad(sign, pad, team::colour(team_at(number)));
}

}  // namespace

// TUTO 8011DF54 (the number of the level's pad that the first team gets, the second team's; none for a number it does not have)
void use_pads(CPU* c) {
    const u32 of_first = c->r[4], of_second = c->r[5];
    const u32 pads = call_game(c, ROUTINE_LEVEL_PART, LEVEL_PADS);
    const u32 count = level_pads::count(pads);
    if (of_first < count) set_corner(0, level_pads::pad(pads, of_first));
    if (of_second < count && of_second != of_first) set_corner(1, level_pads::pad(pads, of_second));
    for (u32 number = 0; number < TEAMS_OF_LESSON; number++) {
        set_middle(c, pad_at(number));
        find_base(number);
    }
}

}  // namespace tutorial
