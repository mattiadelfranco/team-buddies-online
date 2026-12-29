// physics_body.cpp - the rewrite, family OURS_PHYSICS: the body of a thing, its shape for collisions. A body is a ball, an
// upright pillar, a box, a line (only while something is looked for along it) or nothing at all. Here it is made, moved and
// turned along with its thing, and asked about its size and what it holds.
// All of it leaves the same memory as the game's own routines did, the game's mistakes
// included: online play and the recorded results depend on every number.
#include "physics.h"
#include "game/battle/maths/matrices.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <cstdlib>

namespace physics {
namespace {

using shots::vector_at;

// ---------------------------------------------------------------- the game's numbers
constexpr u32 FULL_TURN_MASK = 4095, HALF_TURN_MASK = 2047, QUARTER_TURN_MASK = 1023;   // an angle less whole, half or quarter turns
constexpr s32 HALF_TURN = 2048, QUARTER_TURN = 1024, THREE_QUARTERS = 3072;

// ---------------------------------------------------------------- small helpers
bool less_than_apart(s32 place, s32 middle, s32 distance) { return abs(place - middle) < distance; }

// Copies a position with the two bytes after it, as the game does
void copy_position(u32 to, u32 from) {
    position::first_half.set(to, position::first_half(from));
    position::second_half.set(to, position::second_half(from));
}

// The angles as a shape looks: whole turns taken off
Vector less_whole_turns(const Vector& angles) {
    return {angles.x & (s32)FULL_TURN_MASK, angles.y & (s32)FULL_TURN_MASK, angles.z & (s32)FULL_TURN_MASK};
}

// ---------------------------------------------------------------- does it hold a place
// ENG 800809B0: a box that is tilted holds nothing
u32 box_holds(u32 box, u32 place) {
    if (is_tilted(box)) return 0;
    const s32 half_width = body::box_width(box) / 2;
    const s32 half_height = body::box_height(box) / 2;
    const s32 half_depth = body::box_depth(box) / 2;
    const Vector middle = middle_of(box);
    const Vector there = vector_at(place);
    const s32 angle = body::angles(box, 1);
    if (!angle) {
        return (less_than_apart(there.x, middle.x, half_width) ? WITHIN_X : 0) |
               (less_than_apart(there.y, middle.y, half_height) ? WITHIN_Y : 0) |
               (less_than_apart(there.z, middle.z, half_depth) ? WITHIN_Z : 0);
    }
    const Vector way = way_between_on_a_small_map(middle, there);
    const Vector as_the_box_sees_it = shots::turned_around(way, -angle);
    return (abs(as_the_box_sees_it.x) < half_width ? WITHIN_X : 0) |
           (abs(as_the_box_sees_it.y) < half_height ? WITHIN_Y : 0) |
           (abs(as_the_box_sees_it.z) < half_depth ? WITHIN_Z : 0);
}

// ENG 80080BC0: a mistake of the game's, kept: of the squared radius it reads only the lower half
u32 ball_holds(u32 ball, u32 place) {
    const Vector middle = middle_of(ball);
    const Vector there = vector_at(place);
    const s32 radius_squared = (u16)body::radius_squared(ball);
    const auto is_within = [&](s32 away) { return product(away, away) < radius_squared; };
    return (is_within(there.x - middle.x) ? WITHIN_X : 0) | (is_within(there.y - middle.y) ? WITHIN_Y : 0) |
           (is_within(there.z - middle.z) ? WITHIN_Z : 0);
}

// ENG 80080C48: along the ground a pillar holds a place within its circle, or not at all
u32 pillar_holds(u32 pillar, u32 place) {
    const Vector middle = middle_of(pillar);
    const Vector there = vector_at(place);
    const s32 away_x = (s16)(there.x - middle.x);
    const s32 away_z = (s16)(there.z - middle.z);
    const u32 distance_squared = (u32)(away_x * away_x) + (u32)(away_z * away_z);
    const s32 half_height = body::pillar_height(pillar) / 2;
    const s32 bottom = (s16)(middle.y + half_height);
    const s32 top = (s16)(middle.y - half_height);
    return (distance_squared < body::radius_squared(pillar) ? ALONG_THE_GROUND : 0) |
           (there.y >= top && there.y <= bottom ? WITHIN_Y : 0);
}

// -> the bits of what one part holds; a line has no answer of its own and leaves the one there was
u32 part_holds(u32 part, u32 place, u32 answer_before) {
    switch (body::shape(part)) {
    case body::BALL:   return ball_holds(part, place);
    case body::PILLAR: return pillar_holds(part, place);
    case body::BOX:    return box_holds(part, place);
    case body::NONE:   return 0;
    default:           return answer_before;
    }
}

// ---------------------------------------------------------------- its sides and its angles
void swap_width_and_depth(u32 box) {
    set_box(box, body::box_depth(box), body::box_height(box), body::box_width(box));
}

// Takes such turns off the angles that leave the shape as it is: the next angle only when nothing is left of the one before
void take_off_turns(u32 the_body, u32 mask, u32 how_many_angles) {
    for (u32 i = 0; i < how_many_angles; i++) {
        const s16 left = (s16)(body::angles(the_body, i) & mask);
        body::angles.set(the_body, i, left);
        if (left) return;
    }
}

// ENG 800806FC and 8008073C: a cube looks the same after a quarter of a turn, another box after half of one. A box that lies
// on its side is made into one that does not, with its width and its depth in each other's place.
void simplify_box(u32 box) {
    const u32 width = body::box_width(box);
    if (width == body::box_height(box) && width == body::box_depth(box)) {
        take_off_turns(box, QUARTER_TURN_MASK, 3);
        return;
    }
    take_off_turns(box, HALF_TURN_MASK, 2);
    if (body::angles(box, 0) || body::angles(box, 1)) return;
    const s32 angle = body::angles(box, 2);
    if (angle >= THREE_QUARTERS) {
        swap_width_and_depth(box);             // a mistake of the game's, kept: the angle stays as it is
    } else if (angle >= HALF_TURN) {
        body::angles.set(box, 2, (s16)(angle - HALF_TURN));
    } else if (angle >= QUARTER_TURN) {
        body::angles.set(box, 2, (s16)(angle - QUARTER_TURN));
        swap_width_and_depth(box);
    }
}

// ENG 80080868: turning an upright pillar round itself changes nothing, nor does putting it upside down
void simplify_pillar(u32 pillar) {
    if (body::angles(pillar, 0)) return;
    body::angles.set(pillar, 1, 0);
    const s32 angle = body::angles(pillar, 2);
    if (angle >= HALF_TURN) body::angles.set(pillar, 2, (s16)(angle - HALF_TURN));
}

// ENG 8008100C: the point of its outline straight ahead of its middle. It is worked out before the body moves.
void find_front(u32 the_body) {
    const u32 shape = body::shape(the_body);
    if (shape != body::PILLAR && shape != body::BOX) return;
    const s32 ahead = shape == body::PILLAR ? body::radius(the_body) : body::box_depth(the_body) / 2;
    const Vector way = turned_like_its_thing(the_body, {0, 0, (s16)ahead});
    const Vector middle = middle_of(the_body);
    shots::write_vector(the_body + body::FRONT, {middle.x + way.x, middle.y + way.y, middle.z + way.z});
}

// Every part of a thing's body goes where the thing is now, turned as it is
void follow(u32 one, const Vector& angles, const maths::Matrix& matrix) {
    const u32 its_body = one + thing::BODY;
    const Vector place = vector_at(one + thing::POSITION);
    find_front(its_body);
    for (u32 part = its_body; part; part = body::next(part)) {
        const Vector middle = maths::turned(matrix, vector_at(part + body::OFFSET), place);
        turn_to(part, angles);
        shots::write_vector(part + body::POSITION, middle);
        mem_write16(part + body::POSITION + position::half_6.offset, 0);   // the game copies two bytes there that it never filled
    }
}

}  // namespace

// ENG 80081164. The game also works out the direction of the corner here, and does nothing with it
void set_box(u32 box, u32 width, u32 height, u32 depth) {
    body::box_width.set(box, (u16)width);
    body::box_height.set(box, (u16)height);
    body::box_depth.set(box, (u16)depth);
    body::box_corner.set(box, (u16)maths::angle_of(width, depth));
}

void turn_to(u32 the_body, const Vector& angles) {
    const u32 shape = body::shape(the_body);
    if (shape == body::BALL) return;
    const Vector wanted = less_whole_turns(angles);
    const Vector now = angles_of(the_body);
    if (wanted.x == now.x && wanted.y == now.y && wanted.z == now.z) return;
    shots::write_vector(body::angles.at(the_body, 0), wanted);
    body::half_34.set(the_body, 0);
    if (shape == body::PILLAR) simplify_pillar(the_body);
    if (shape == body::BOX) simplify_box(the_body);
}

s32 radius_of(u32 the_body) {
    const s32 no_shape = 1;
    switch (body::shape(the_body)) {
    case body::BALL:
    case body::PILLAR: return body::radius(the_body);
    case body::BOX:    return std::max(body::box_width(the_body), body::box_depth(the_body)) / 2;
    default:           return no_shape;
    }
}

namespace {
// How far a body's highest and lowest place are from its middle
s32 half_height(u32 the_body) {
    switch (body::shape(the_body)) {
    case body::BALL: return body::radius(the_body);
    case body::PILLAR: return body::pillar_height(the_body) / 2;
    case body::BOX: return body::box_height(the_body) / 2;
    default: return 0;
    }
}
} // namespace

// The game has these two in line wherever it asks
s16 top_of(u32 the_body) {
    const u32 shape = body::shape(the_body);
    return shape == body::LINE || shape == body::NONE ? 0 : (s16)(body::y(the_body) - half_height(the_body));
}

s16 bottom_of(u32 the_body) { return body::shape(the_body) == body::LINE ? 0 : (s16)(body::y(the_body) + half_height(the_body)); }

// Of a body with parts the first is only asked whether the place can be in any of them, and the answer is that of the first
// other part it is over or under, or else of the last
u32 what_holds(u32 whole, u32 place, bool look_at_parts, u32 answer_of_line) {
    u32 answer = answer_of_line;
    if (!whole) return answer;
    answer = part_holds(whole, place, answer);
    if (!look_at_parts || !answer) return answer;
    for (u32 part = body::next(whole); part; part = body::next(part)) {
        answer = part_holds(part, place, answer);
        if (answer & ALONG_THE_GROUND) return answer;
    }
    return answer;
}

Line line_between(const Vector& from, const Vector& to) {
    const Vector way = way_between_on_a_small_map(from, to);
    const Vector direction = shots::direction_of(way);
    return {from, to, direction, (u16)shots::along(way, direction)};
}

Line line_of(u32 the_body) {
    return {vector_at(the_body + body::LINE_FROM), vector_at(the_body + body::LINE_TO), vector_at(the_body + body::LINE_DIRECTION),
            body::length(the_body)};
}

u32 make_new(u32 the_body) {
    body::shape.set(the_body, body::BALL);
    body::radius.set(the_body, 0);
    body::radius_squared.set(the_body, 0);
    shots::write_vector(body::angles.at(the_body, 0), {0, 0, 0});
    body::thing.set(the_body, 0);
    body::next.set(the_body, 0);
    position::first_half.set(the_body + body::OFFSET, 0);
    position::second_half.set(the_body + body::OFFSET, 0);
    return the_body;
}

void put_middle_at(u32 the_body, u32 place) { copy_position(the_body + body::POSITION, place); }

void set_offset(u32 the_body, u32 way) { copy_position(the_body + body::OFFSET, way); }

void set_offset(u32 the_body, const Vector& way) {
    shots::write_vector(the_body + body::OFFSET, way);
    mem_write16(the_body + body::OFFSET + position::half_6.offset, 0);
}

u32 reach_at(u32 the_body, s32 angle) {
    const u32 shape = body::shape(the_body);
    if (shape == body::BALL || shape == body::PILLAR) return body::radius(the_body);
    if (shape != body::BOX) return 0;

    // a box is the same all four ways: the angle from straight ahead or straight behind, whichever is nearer
    const s32 corner = body::box_corner(the_body);
    s32 from_ahead = (angle - (u16)body::angles(the_body, 1)) & (s32)HALF_TURN_MASK;
    if (from_ahead > HALF_TURN - corner) from_ahead = HALF_TURN - from_ahead;
    const bool on_the_side = from_ahead > corner;
    const s32 twice_the_way = on_the_side ? body::box_width(the_body) : body::box_depth(the_body);
    const s32 share = on_the_side ? shots::sine(from_ahead) : shots::cosine(from_ahead);
    const u32 divided_by_zero = 0xFFFF;           // what the console makes of it
    return share ? (u16)(twice_the_way * (shots::ONE / 2) / share) : divided_by_zero;
}

// A mistake of the game's, kept: the first part counts only when it is the only one
bool has_shape(u32 whole, u32 shape) {
    if (!body::next(whole)) return body::shape(whole) == shape;
    for (u32 part = body::next(whole); part; part = body::next(part))
        if (body::shape(part) == shape) return true;
    return false;
}

void make_line(u32 the_body, u32 from, u32 to) {
    copy_position(the_body + body::LINE_FROM, from);
    copy_position(the_body + body::LINE_TO, to);
    const Line made = line_between(vector_at(from), vector_at(to));
    const auto middle = [](s32 first, s32 last) { return (first + last) >> 1; };
    shots::write_vector(the_body + body::POSITION, {middle(made.from.x, made.to.x), middle(made.from.y, made.to.y),
                                                    middle(made.from.z, made.to.z)});
    shots::write_vector(the_body + body::LINE_DIRECTION, made.direction);
    body::length.set(the_body, (u16)made.length);
}

void make_single(u32 one) { body::next.set(one + thing::BODY, 0); }

void body_follows(u32 one) { follow(one, vector_at(one + thing::ANGLES), maths::matrix_at(thing::turned.at(one, 0))); }

void body_follows_turned(u32 one, const Vector& angles) { follow(one, angles, maths::turning(angles)); }

// ---------------------------------------------------------------- still called by their addresses (recomp/physics.inc)
u32 body_begin(CPU* c) { return make_new(c->r[4]); }                                                        // ENG 8007CBAC
void direction(CPU* c) { shots::write_vector(c->r[6], shots::direction_of(vector_at(c->r[5]))); }           // ENG 8007CDA4
u32 body_holds(CPU* c) { return what_holds(c->r[4], c->r[5], c->r[6] != 0, c->r[7]); }                      // ENG 800808AC
void body_move(CPU* c) { put_middle_at(c->r[4], c->r[5]); }                                                 // ENG 80080EF4
void body_set_offset(CPU* c) { set_offset(c->r[4], c->r[5]); }                                              // ENG 80080F0C
u32 body_edge_at(CPU* c) { return reach_at(c->r[4], (s16)c->r[5]); }                                        // ENG 80080F24
u32 body_has_shape(CPU* c) { return has_shape(c->r[4], c->r[5]); }                                          // ENG 80081124
void body_set_box(CPU* c) { set_box(c->r[4], mem_read16(c->r[5]), mem_read16(c->r[5] + 2), mem_read16(c->r[5] + 4)); }   // ENG 80081164
void body_set_line(CPU* c) { make_line(c->r[4], c->r[5], c->r[6]); }                                        // ENG 800811F4
void body_turn(CPU* c) { turn_to(c->r[4], vector_at(c->r[5])); }                                            // ENG 80081318
u32 body_radius(CPU* c) { return (u32)radius_of(c->r[4]); }                                                 // ENG 80081428
void body_make_single(CPU* c) { make_single(c->r[4]); }                                                     // ENG 80081BE0
void bodies_follow(CPU* c) { body_follows(c->r[4]); }                                                       // ENG 80081BE8
void bodies_follow_turned(CPU* c) { body_follows_turned(c->r[4], vector_at(c->r[5])); }                     // ENG 80081CDC

}  // namespace physics
