// physics_touch.cpp - the rewrite, family OURS_PHYSICS: whether two bodies touch, when they are balls and pillars or one of
// these and a box. Two boxes are in physics_touch_boxes.cpp, a line and a body in physics_touch_line.cpp.
// All of it gives the same answers as the game's own routines did, the game's mistakes
// included: online play and the recorded results depend on it.
#include "physics.h"
#include <cstdlib>
#include <utility>

namespace physics {
namespace {

constexpr s32 WHOLE_TURN_MASK = 4095;

// The game adds two whole sides and then takes half
s32 half_of_both(s32 one_side, s32 other_side) { return (one_side + other_side) >> 1; }

s32 square(s32 number) { return product(number, number); }

// Whether a pillar this wide touches a box, seen from above; `way` is from the middle of the box, as the box sees it
bool is_beside(const Vector& way, u32 box, s32 radius) {
    return abs(way.x) <= radius + body::box_width(box) / 2 && abs(way.z) <= radius + body::box_depth(box) / 2;
}

// Both are turned the same, and tilted. The game's sums make no sense here, and are kept: the height is measured against
// where the pillar is, and then the way along x is compared with a yes or a no.
bool tilted_pillar_touches_box(u32 pillar, u32 box, const Vector& way, s32 height_apart) {
    const s32 pillar_top = (s16)(body::y(pillar) - body::pillar_height(pillar) / 2);
    if ((pillar_top + body::box_depth(box)) >> 1 < height_apart) return false;
    const s32 radius = radius_of(pillar);
    const s32 reach_x = radius + body::box_width(box) / 2;
    const s32 reach_z = radius + body::box_depth(box) / 2;
    const bool near_along_z = reach_x && abs(way.z) <= reach_z;
    return abs(way.x) <= (near_along_z ? 1 : 0);
}

}  // namespace

bool ball_touches_ball(u32 one, u32 other) {
    const Vector way = way_between(middle_of(one), middle_of(other));
    return dot(way, way) < square(body::radius(one) + body::radius(other));
}

// Both are taken as upright
bool pillar_touches_pillar(u32 one, u32 other) {
    Vector way = way_between(middle_of(one), middle_of(other));
    way.y = 0;
    if (dot(way, way) >= square(body::radius(one) + body::radius(other))) return false;
    const auto bottom = [](u32 pillar) { return (s16)(body::y(pillar) + body::pillar_height(pillar) / 2); };
    const auto top = [](u32 pillar) { return (s16)(body::y(pillar) - body::pillar_height(pillar) / 2); };
    return bottom(one) >= top(other) && bottom(other) >= top(one);
}

// A mistake of the game's, kept here and wherever something is seen from a body that is turned: the way is
// turned like the thing and not back, as if the thing were turned the other way round.
bool ball_touches_pillar(u32 ball, u32 pillar) {
    if (body::shape(ball) != body::BALL) std::swap(ball, pillar);
    const s32 reach_up = body::pillar_height(pillar) / 2 + radius_of(ball);
    Vector way = way_between_on_a_small_map(middle_of(pillar), middle_of(ball));
    s32 height_apart = body::y(pillar) - body::y(ball);
    if (is_tilted(pillar)) {
        way = turned_like_its_thing(pillar, way);
        height_apart = way.y;
    }
    if (abs(height_apart) > reach_up) return false;
    way.y = 0;
    return squared(way) <= (u32)square(radius_of(pillar) + radius_of(ball));
}

bool ball_touches_box(u32 ball, u32 box) {
    if (body::shape(ball) != body::BALL) std::swap(ball, box);
    const s32 radius = radius_of(ball);
    const s32 reach_x = (u16)(radius + body::box_width(box) / 2);
    const s32 reach_y = (u16)(radius + body::box_height(box) / 2);
    const s32 reach_z = (u16)(radius + body::box_depth(box) / 2);
    Vector way = way_between_on_a_small_map(middle_of(box), middle_of(ball));
    if (squared(way) > squared({reach_x, reach_y, reach_z})) return false;
    if (is_tilted(box) || body::angles(box, 1)) way = turned_like_its_thing(box, way);
    return abs(way.x) <= reach_x && abs(way.y) <= reach_y && abs(way.z) <= reach_z;
}

bool pillar_touches_box(u32 pillar, u32 box) {
    if (body::shape(pillar) != body::PILLAR) std::swap(pillar, box);
    const Vector pillar_angles = angles_of(pillar);
    const Vector box_angles = angles_of(box);
    const auto are_same = [](s32 one, s32 other) { return !((one - other) & WHOLE_TURN_MASK); };
    const bool turned_the_same = are_same(box_angles.x, pillar_angles.x) && are_same(box_angles.y, pillar_angles.y) &&
                                 are_same(box_angles.z, pillar_angles.z);
    const s32 height_apart = abs(body::y(box) - body::y(pillar));
    const Vector way = way_between_on_a_small_map(middle_of(box), middle_of(pillar));

    if (turned_the_same && is_tilted(box)) return tilted_pillar_touches_box(pillar, box, way, height_apart);
    if (!turned_the_same && (is_tilted(box) || is_tilted(pillar))) return false;
    if (height_apart > half_of_both(body::pillar_height(pillar), body::box_height(box))) return false;

    const s32 radius = radius_of(pillar);
    if (!turned_the_same) return is_beside(shots::turned_around(way, pillar_angles.y - box_angles.y), box, radius);
    if (!box_angles.y) return is_beside(way_between(middle_of(box), middle_of(pillar)), box, radius);
    // a mistake of the game's, kept: along the box's depth it looks at how much higher one is than the other
    const Vector seen = shots::turned_around(way, box_angles.y);
    return is_beside({seen.x, 0, seen.y}, box, radius);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/physics.inc)
u32 ball_and_ball(CPU* c) { return ball_touches_ball(c->r[4], c->r[5]); }             // ENG 8007CC2C
u32 ball_and_pillar(CPU* c) { return ball_touches_pillar(c->r[4], c->r[5]); }         // ENG 8007F7BC
u32 ball_and_box(CPU* c) { return ball_touches_box(c->r[4], c->r[5]); }               // ENG 8007FA10
u32 pillar_and_pillar(CPU* c) { return pillar_touches_pillar(c->r[4], c->r[5]); }     // ENG 8007CCD0
u32 pillar_and_box(CPU* c) { return pillar_touches_box(c->r[4], c->r[5]); }           // ENG 8007DFC0

}  // namespace physics
