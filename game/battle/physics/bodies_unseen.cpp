// bodies_unseen.cpp - the rewrite, family OURS_BODIES (bodies.h): invisible units and vehicles. One of a type that sneaks fades
// away while it does nothing (unit::unseen_steps), and from the 120th step on it is out of sight.
#include "bodies.h"
#include <algorithm>

namespace bodies {

void come_in_sight(CPU* c, u32 one) {
    constexpr u32 APART = 683;                       // a sixth of a turn
    constexpr u32 COLOUR = 0xC0C000, COLOUR_LOSS = 0x303000;
    constexpr u8 PICTURE = 3;
    if (unit::effect_flags(one) & unit::OUT_OF_SIGHT) {
        const StackRoom speed(c, effects::PLACE_BYTES);
        for (u32 angle = 0; angle < A_TURN; angle += APART) {
            const Direction way = direction_at(angle);
            write_vector(speed.address(), {way.x >> 5, 0, way.z >> 5});
            const u32 cloud = effects::take_effect(c);
            const s32 size = (s32)(random_number() & 63) + 64;
            effects::make_cloud_at(cloud, one + thing::POSITION, speed.address(), {effects::SPLASH, size, PICTURE, COLOUR, COLOUR_LOSS});
        }
    }
    unit::unseen_steps.set(one, 0);
    clear_flag(unit::effect_flags, one, unit::OUT_OF_SIGHT);
}

u32 fade_away(u32 one) {
    constexpr u32 MOST = 121, MOST_COLD_OR_BURNING = 115;
    const s32 warmth = thing::warmth(one);
    const bool is_well = warmth >= usual_temperature() * A_DEGREE && warmth < BURNS_FROM;
    const u32 steps = std::min(unit::unseen_steps(one) + 1u, is_well ? MOST : MOST_COLD_OR_BURNING);
    unit::unseen_steps.set(one, (u16)steps);
    return steps;
}

bool is_invisible_to(u32 one, u32 who) {
    constexpr u32 SUPERBUDDY = 5, OTHER_SUPERBUDDY = 39;       // types of unit that see everyone
    constexpr s32 FADES_IN = 120, HIDDEN_FROM = 81;            // steps; hundredths of them
    if (!(unit::effect_flags(one) & unit::OUT_OF_SIGHT)) return false;
    if (who) {
        if ((s16)powerup_slot(who, toy::SUPER_VISION) == (s32)toy::SUPER_VISION) return false;
        const u32 type = unit::type(who), number = unit_type::number(type);
        if (unit_type::never_grabs(type) == unit_type::SEES_ALL || number == SUPERBUDDY || number == OTHER_SUPERBUDDY) return false;
    }
    return unit::unseen_steps(one) * 100 / FADES_IN >= HIDDEN_FROM;
}

// ---------------------------------------------------------------- still called by their addresses (recomp/bodies.inc)
void show_again(CPU* c) { come_in_sight(c, c->r[4]); }                                  // ENG 800779A8
u32 fade_away(CPU* c) { return fade_away(c->r[4]); }                                    // ENG 80077AAC
u32 is_hidden_from(CPU* c) { return is_invisible_to(c->r[4], c->r[5]); }                // ENG 8007848C
}  // namespace bodies
