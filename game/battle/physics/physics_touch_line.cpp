// physics_touch_line.cpp - the rewrite, family OURS_PHYSICS: whether a line touches a body, which is how the game looks along
// a shot's or a unit's way. Each routine here stands for one of the game's (recomp/physics.inc) and gives the same answer,
// the game's mistakes included: online play and the recorded results depend on it.
#include "physics.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <cstdlib>
#include <utility>

namespace physics {
// ---------------------------------------------------------------- a line and a ball
// ENG 800B13D4: what is left of a way without the part that goes along a direction. A mistake of the game's, kept: it writes
// the x in the place of the z too
Vector mistaken_way_aside(const Vector& way, const Vector& direction) {
    const auto within_16_bits = [](s32 number) { return std::clamp(number, -32768, 32767); };
    const s64 along = (s64)way.x * direction.x + (s64)way.y * direction.y + (s64)way.z * direction.z;
    const s32 ahead = within_16_bits((s32)(along >> 12));
    const auto left = [&](s32 whole, s32 share) { return (s16)(whole - within_16_bits(product(share, ahead) >> 12)); };
    const s32 x = left(way.x, direction.x);
    return {x, left(way.y, direction.y), x};
}

namespace {

constexpr s32 ONE = 4096;
constexpr u32 AXES = 3;
const u32 ROUTINE_MATRIX_OF_ANGLES = ra(0x800B1000u);            // (-> three angles, -> the 3 x 3 matrix to make of them)

s32 along_axis(const Vector& v, const Vector& axis) { return dot(v, axis) >> 12; }
bool is_zero(const Vector& v) { return !v.x && !v.y && !v.z; }

// ---------------------------------------------------------------- a line and a pillar
// The way from the bottom of a pillar to its top: up is negative.
// The one place where ours is not the game's: for a tilted pillar the game works out its matrix, forgets to load it, and
// turns by whichever one the console's coprocessor was last given, for something else. Nothing of ours loads any, so this
// turns by the pillar's own. No battle that was tried had a tilted pillar near a line.
Vector axis_of(CPU* c, u32 pillar) {
    const Vector upright = {0, -ONE, 0};
    if (!is_tilted(pillar)) return upright;
    constexpr u32 MATRIX_BYTES = 24;
    const shots::StackRoom matrix(c, MATRIX_BYTES);
    shots::call_game(c, ROUTINE_MATRIX_OF_ANGLES, body::angles.at(pillar, 0), matrix.address());
    return shots::turned(Fields<s16>(0, 9), matrix.address(), upright, {0, 0, 0});
}

// The line runs square to the pillar's axis: it is as far as the nearest of its places. `start` is from the pillar's middle
bool level_line_touches_pillar(const Line& line, u32 pillar, const Vector& start, const Vector& axis) {
    // a mistake of the game's, kept: it measures the height straight up even if the pillar is tilted
    if (abs(start.y) > body::pillar_height(pillar) / 2) return false;
    const u32 radius_squared = (u32)product(radius_of(pillar), radius_of(pillar));
    const s32 going_away = along_axis(start, line.direction);
    if (going_away >= 0) return squared(start) < radius_squared;
    if (going_away > -line.length) {
        const s32 aside = along_axis(start, shots::square(line.direction, axis));
        return (u32)product(aside, aside) < radius_squared;
    }
    return squared(way_between_on_a_small_map(middle_of(pillar), line.to)) < radius_squared;
}

// The part of the line that is at the pillar's height, as distances along the axis from where the line begins
struct Part { s32 first, last; };
Part part_at_its_height(s32 start_height, s32 slope, s32 half_height, s32 whole) {
    // Seen so that the line always goes from the low end of the axis to the high one. Two mistakes of the game's, kept: going
    // up the axis it takes the slope for the height, and a line that begins past the end has a `leaves` below 0, which it
    // takes for a big number.
    const bool goes_up = slope > 0;
    const s32 enters = goes_up ? -half_height - start_height : start_height - half_height;
    const s32 leaves = goes_up ? half_height - slope : half_height + start_height;
    return {std::max(0, enters), (s32)std::min((u32)leaves, (u32)whole)};
}

// ---------------------------------------------------------------- a line and a box
struct Hits {
    static constexpr u32 MOST = 4;
    Vector places[MOST];
    u32 count = 0;
    void add(const Vector& place) {                              // the game has no more room either, and does not look
        if (count < MOST) places[count++] = place;
    }
};

// A line as a box sees it: from its middle, along its axes
struct SeenLine {
    s32 from[AXES], to[AXES], direction[AXES];
    s32 length;
};
SeenLine seen_from_box(const Line& line, u32 box) {
    const Vector middle = middle_of(box);
    Vector from = way_between_on_a_small_map(middle, line.from);
    Vector to = way_between_on_a_small_map(middle, line.to);
    Vector direction = line.direction;
    if (!is_zero(shots::vector_at(body::thing(box) + thing::ANGLES))) {
        from = turned_like_its_thing(box, from);
        to = turned_like_its_thing(box, to);
        direction = turned_like_its_thing(box, direction);
    }
    return {{from.x, from.y, from.z}, {to.x, to.y, to.z}, {direction.x, direction.y, direction.z}, line.length};
}

// Whether the line goes through the plane of a face that is `gap` ahead of its start along `axis`, within the face's edges
bool goes_through(const SeenLine& line, const s32 (&half)[AXES], u32 axis, s32 gap) {
    const s32 direction = line.direction[axis];
    const s32 whole = product(line.length, direction) >> 12;
    const bool reaches = direction < 0 ? gap < 0 && whole < gap : direction > 0 && gap > 0 && gap < whole;
    if (!reaches) return false;
    for (u32 i = 0; i < AXES; i++) {
        if (i == axis) continue;
        const s32 there = (product(line.from[i], direction) >> 12) + (product(line.direction[i], gap) >> 12);
        if (abs(there) >= product(half[i], abs(direction)) >> 12) return false;
    }
    return true;
}

Vector place_at_gap(const SeenLine& line, u32 axis, s32 gap) {
    const s32 distance = gap * ONE / line.direction[axis];
    const auto place = [&](u32 i) { return (s16)(line.from[i] + (product(distance, line.direction[i]) >> 12)); };
    return {place(0), place(1), place(2)};
}

// A mistake of the game's, kept: for a low face that the line meets from above the start is shrunk too, to nothing
Vector mistaken_place_at_gap(const SeenLine& line, u32 axis, s32 gap) {
    const s32 distance = gap * ONE / line.direction[axis];
    const auto place = [&](u32 i) { return (s16)((line.from[i] + product(distance, line.direction[i])) >> 12); };
    return {place(0), place(1), place(2)};
}

Hits faces_met(const SeenLine& line, const s32 (&half)[AXES]) {
    Hits hits;
    for (u32 axis = 0; axis < AXES; axis++) {
        const s32 gap = half[axis] - line.from[axis];
        if (goes_through(line, half, axis, gap)) hits.add(place_at_gap(line, axis, gap));
    }
    for (u32 axis = 0; axis < AXES; axis++) {
        const s32 gap = -half[axis] - line.from[axis];
        if (!goes_through(line, half, axis, gap)) continue;
        hits.add(line.direction[axis] < 0 ? mistaken_place_at_gap(line, axis, gap) : place_at_gap(line, axis, gap));
    }
    return hits;
}

// -> the hit nearest to the middle of the box, or null
const Vector* nearest_hit(const Hits& hits, const s32 (&half)[AXES]) {
    const s32 margin = 5;                                        // for what the rounding has lost
    const Vector* nearest = nullptr;
    u32 nearest_squared = ~0u;
    for (u32 i = 0; i < hits.count; i++) {
        const Vector& hit = hits.places[i];
        if (abs(hit.x) >= half[0] + margin || abs(hit.y) >= half[1] + margin || abs(hit.z) >= half[2] + margin) continue;
        if (squared(hit) >= nearest_squared) continue;
        nearest = &hit;
        nearest_squared = squared(hit);
    }
    return nearest;
}

// From what the box sees back to the world. A mistake of the game's, kept: of the matrix the other way round two numbers,
// 1 and 5, are in each other's place, which shows only when the thing is tilted
Vector place_in_world(u32 box, const Vector& seen) {
    const u32 its_thing = body::thing(box);
    const auto row = [&](u32 first, u32 second, u32 third) {
        const s64 sum = (s64)thing::turned(its_thing, first) * seen.x + (s64)thing::turned(its_thing, second) * seen.y +
                        (s64)thing::turned(its_thing, third) * seen.z;
        return (s32)std::clamp<s64>(sum >> 12, -32768, 32767);
    };
    const Vector middle = middle_of(box);
    return {middle.x + row(0, 3, 6), middle.y + row(5, 4, 7), middle.z + row(2, 1, 8)};
}

// the two arguments of a routine as the line and the other body, whichever comes first
struct LineAndBody { u32 line, other; };
LineAndBody line_first(CPU* c) {
    LineAndBody both = {c->r[4], c->r[5]};
    if (body::shape(both.line) != body::LINE) std::swap(both.line, both.other);
    return both;
}

}  // namespace

// ENG 8007D0C8. A mistake of the game's, kept: what it means to ask is whether the nearest place is on the line at all, and it
// compares how far aside the ball is with the length of the line. Near the line's end it never looks.
bool line_touches_ball(CPU* c, const Line& line, u32 ball) {
    const s32 radius = radius_of(ball);
    const Vector way = way_between_on_a_small_map(line.from, middle_of(ball));
    if (squared(way) <= (u32)product(radius, radius)) return true;
    const s32 aside = along_axis(way, shots::direction_of(c, mistaken_way_aside(way, line.direction)));
    return abs(aside) <= radius && aside <= line.length;
}

// ENG 8007FCB8
bool line_touches_pillar(CPU* c, const Line& line, u32 pillar) {
    if (!line.length) return false;
    const Vector axis = axis_of(c, pillar);
    const Vector start = way_between_on_a_small_map(middle_of(pillar), line.from);
    if (is_zero(start)) return true;

    const s32 radius = radius_of(pillar);
    const s32 slope = along_axis(line.direction, axis);
    const Vector down_the_axis = shots::scaled(axis, slope);
    const Vector across = way_between_on_a_small_map(down_the_axis, line.direction);
    const s32 start_height = along_axis(start, axis);
    if (is_zero(across)) {
        // it runs along the axis. A mistake of the game's, kept: it touches only if it begins just as high as the middle
        return !start_height && squared(start) <= (u32)product(radius, radius);
    }
    const Vector across_direction = shots::direction_of(c, across);
    if (!slope) return level_line_touches_pillar(line, pillar, start, axis);

    const s32 whole = (s32)((u32)product(abs(slope), line.length) >> 12);
    const Part part = part_at_its_height(start_height, slope, body::pillar_height(pillar) / 2, whole);
    if (whole < part.first || part.first >= part.last) return false;

    // where it passes the axis, seen along the axis. The game compares with the length of the line, not with that part of it
    const s32 ahead = -along_axis(start, across_direction);
    if (ahead < 0 || ahead > line.length) return false;
    // for an upright pillar the game measures to the other side: one that is just as far as the radius is then rounded otherwise
    const Vector to_side = is_tilted(pillar) ? shots::square(across_direction, axis) : Vector{-across_direction.z, 0, across_direction.x};
    return abs(along_axis(start, to_side)) <= radius;
}

// ENG 8007D318
bool line_touches_box(const Line& line, u32 box, u32 write_place_at) {
    const SeenLine seen = seen_from_box(line, box);
    const s32 half[AXES] = {body::box_width(box) / 2, body::box_height(box) / 2, body::box_depth(box) / 2};
    bool begins_within = true;
    for (u32 i = 0; i < AXES; i++) {
        if (seen.from[i] > half[i] && seen.to[i] > half[i]) return false;
        if (seen.from[i] < -half[i] && seen.to[i] < -half[i]) return false;
        begins_within = begins_within && abs(seen.from[i]) < half[i];
    }
    if (begins_within) return true;                              // and no place is written

    const Hits hits = faces_met(seen, half);
    const Vector* hit = nearest_hit(hits, half);
    if (!hit) return false;
    if (write_place_at) shots::write_vector(write_place_at, place_in_world(box, *hit));
    return true;
}

bool line_touches(CPU* c, const Line& line, u32 the_body, u32 write_place_at) {
    switch (body::shape(the_body)) {
    case body::BALL:   return line_touches_ball(c, line, the_body);
    case body::PILLAR: return line_touches_pillar(c, line, the_body);
    case body::BOX:    return line_touches_box(line, the_body, write_place_at);
    default:           return false;
    }
}

// ---------------------------------------------------------------- the game's routines
u32 ball_and_line(CPU* c) {
    const LineAndBody both = line_first(c);
    return line_touches_ball(c, line_of(both.line), both.other);
}

u32 pillar_and_line(CPU* c) {
    const LineAndBody both = line_first(c);
    return line_touches_pillar(c, line_of(both.line), both.other);
}

// (body, body, where to write the place at which the line enters the box, or 0)
u32 line_and_box(CPU* c) {
    const LineAndBody both = line_first(c);
    return line_touches_box(line_of(both.line), both.other, c->r[6]);
}

// ENG 80080DE0 (body, -> where a line begins, -> where it ends, where to write the place at which it enters a box, or 0):
// -> 1 if the line touches the body. Only a box writes the place
u32 line_meets_body(CPU* c) {
    const Line line = line_between(c, shots::vector_at(c->r[5]), shots::vector_at(c->r[6]));
    return line_touches(c, line, c->r[4], c->r[7]);
}

}  // namespace physics
