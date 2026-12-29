// physics_touch_boxes.cpp - the rewrite, family OURS_PHYSICS: whether two boxes touch (ENG 8007E664, recomp/physics.inc). It
// gives the same answer as the game's routine, the game's mistakes included.
#include "physics.h"
#include <algorithm>
#include <cstdlib>

namespace physics {
namespace {

constexpr u32 AXES = 3;                                          // width, height and depth, as x, y and z

s32 side(u32 box, u32 axis) { return body::box_sides(box, axis); }
s32 half_of_both(u32 one, u32 other, u32 axis) { return (side(one, axis) + side(other, axis)) >> 1; }

// Both stand square to the world
bool unturned_boxes_touch(u32 one, u32 other) {
    const Vector way = way_between(middle_of(one), middle_of(other));
    return abs(way.y) <= half_of_both(one, other, 1) && abs(way.x) < half_of_both(one, other, 0) &&
           abs(way.z) < half_of_both(one, other, 2);
}

// Both are turned the same way, so one sees the other as if neither were turned
bool boxes_turned_the_same_touch(u32 one, u32 other) {
    const Vector way = turned_like_its_thing(other, way_between_on_a_small_map(middle_of(other), middle_of(one)));
    return abs(way.x) <= half_of_both(one, other, 0) && abs(way.y) <= half_of_both(one, other, 1) &&
           abs(way.z) <= half_of_both(one, other, 2);
}

// Of two upright boxes: whether a corner of the one is within the other, seen from above
bool has_corner_within(u32 box, u32 other) {
    const s32 angle = body::angles(box, 1);
    const s32 other_angle = body::angles(other, 1);
    const Vector to_side = shots::turned_around({side(box, 0) / 2, 0, 0}, angle - other_angle);
    const Vector to_front = shots::turned_around({0, 0, side(box, 2) / 2}, angle - other_angle);
    const Vector to_middle = shots::turned_around(way_between(middle_of(other), middle_of(box)), -other_angle);
    for (const s32 sideways : {-1, 1})
        for (const s32 forward : {-1, 1}) {
            const s32 corner_x = (s16)(to_middle.x + sideways * to_side.x + forward * to_front.x);
            const s32 corner_z = (s16)(to_middle.z + sideways * to_side.z + forward * to_front.z);
            if (abs(corner_x) < side(other, 0) / 2 && abs(corner_z) < side(other, 2) / 2) return true;
        }
    return false;
}

// A mistake of the game's, kept: two boxes that cross without a corner in each other do not touch
bool upright_boxes_touch(u32 one, u32 other) {
    if (abs(body::y(other) - body::y(one)) > half_of_both(one, other, 1)) return false;
    return has_corner_within(other, one) || has_corner_within(one, other);
}

s32 along_axis(const Vector& v, const Vector& axis) { return dot(v, axis) >> 12; }

// At least one is tilted. On each of the six faces of the one it takes the point nearest to the middle of the other, and
// asks whether that is within the other.
bool tilted_boxes_touch(u32 one, u32 other) {
    // the middle and the three axes of the one, as the other sees them
    const Vector middle = turned_like_its_thing(other, way_between_on_a_small_map(middle_of(other), middle_of(one)));
    const u32 its_thing = body::thing(one);
    Vector axes[AXES];
    for (u32 i = 0; i < AXES; i++)
        axes[i] = turned_like_its_thing(other, {thing::turned(its_thing, i * 3), thing::turned(its_thing, i * 3 + 1),
                                                thing::turned(its_thing, i * 3 + 2)});

    const auto is_within_other = [&](const s32 (&steps)[AXES]) {
        const auto place = [&](s32 from, s32 on_x, s32 on_y, s32 on_z) {
            return (s16)(from + (dot({steps[0], steps[1], steps[2]}, {on_x, on_y, on_z}) >> 12));
        };
        return abs(place(middle.x, axes[0].x, axes[1].x, axes[2].x)) <= side(other, 0) / 2 &&
               abs(place(middle.y, axes[0].y, axes[1].y, axes[2].y)) <= side(other, 1) / 2 &&
               abs(place(middle.z, axes[0].z, axes[1].z, axes[2].z)) <= side(other, 2) / 2;
    };
    for (u32 face = 0; face < AXES; face++) {
        s32 steps[AXES];                                         // from the middle of the one, along its axes
        for (u32 i = 0; i < AXES; i++) {
            const s32 half = side(one, i) / 2;
            // a mistake of the game's, kept: it goes along each axis as far as it should along the one before
            const Vector& mistaken_axis = axes[(i + AXES - 1) % AXES];
            steps[i] = i == face ? half : std::clamp(-along_axis(middle, mistaken_axis), -half, half);
        }
        if (is_within_other(steps)) return true;
        steps[face] = -steps[face];                              // the face across
        if (is_within_other(steps)) return true;
    }
    return false;
}

}  // namespace

bool box_touches_box(u32 one, u32 other) {
    const Vector angles = angles_of(one);
    const Vector other_angles = angles_of(other);
    const bool turned_the_same = angles.x == other_angles.x && angles.y == other_angles.y && angles.z == other_angles.z;
    if (turned_the_same) {
        const bool unturned = !is_tilted(one) && !angles.y;
        return unturned ? unturned_boxes_touch(one, other) : boxes_turned_the_same_touch(one, other);
    }
    return is_tilted(one) || is_tilted(other) ? tilted_boxes_touch(one, other) : upright_boxes_touch(one, other);
}

// ---------------------------------------------------------------- still called by its address (recomp/physics.inc)
u32 box_and_box(CPU* c) { return box_touches_box(c->r[4], c->r[5]); }   // ENG 8007E664

}  // namespace physics
