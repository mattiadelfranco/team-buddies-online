// physics_body.cpp - the rewrite, family OURS_PHYSICS: the body of a thing, its shape for collisions. A body is a ball, an
// upright pillar, a box, a line (only while something is looked for along it) or nothing at all. Here it is made, moved and
// turned along with its thing, and asked about its size and what it holds.
// Each routine here stands for one of the game's (recomp/physics.inc) and leaves the same memory, the game's mistakes
// included: online play and the recorded results depend on every number.
#include "game_records.h"
#include "region.h"
#include "shots.h"   // the vectors, and calling a routine of the game
#include <algorithm>
#include <cstdlib>

namespace physics {
namespace {

using shots::StackRoom;
using shots::Vector;
using shots::call_game;
using shots::vector_at;

// ---------------------------------------------------------------- the game's numbers
constexpr u32 FULL_TURN_MASK = 4095, HALF_TURN_MASK = 2047, QUARTER_TURN_MASK = 1023;   // an angle less whole, half or quarter turns
constexpr s32 HALF_TURN = 2048, QUARTER_TURN = 1024, THREE_QUARTERS = 3072;
constexpr u32 WITHIN_X = 1, WITHIN_Y = 2, WITHIN_Z = 4;          // what body_holds answers, a bit for each side of the world
constexpr u32 ALONG_THE_GROUND = WITHIN_X | WITHIN_Z;
constexpr u32 LONGEST_NAME = 32;
constexpr u32 LAST_OF_LEVEL = 1;                                 // body_end's bit: the body goes back to those of the level

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);                    // (x, z) -> the angle of that direction, 0 straight ahead along z
const u32 ROUTINE_MATRIX_OF_ANGLES = ra(0x800B1000u);            // (-> three angles, -> the 3 x 3 matrix to make of them)
const u32 LEVEL_BODIES_USED = ra(0x800BFEC4u);                   // the bodies the level's things have beyond their own:
const u32 LEVEL_BODIES = ra(0x800BFEC8u);                        // how many are taken, and -> the first

// ---------------------------------------------------------------- small helpers
s32 product(s32 a, s32 b) { return (s32)((u32)a * (u32)b); }     // the console keeps the low 32 bits
bool less_than_apart(s32 place, s32 middle, s32 distance) { return abs(place - middle) < distance; }

// Copies a position with the two bytes after it, as the game does
void copy_position(u32 to, u32 from) {
    position::first_half.set(to, position::first_half(from));
    position::second_half.set(to, position::second_half(from));
}

Vector turned_and_moved(u32 matrix, const Vector& v, const Vector& moved) {
    return shots::turned(Fields<s16>(0, 9), matrix, v, moved);
}

// The angles as a shape looks: whole turns taken off
Vector less_whole_turns(const Vector& angles) {
    return {angles.x & (s32)FULL_TURN_MASK, angles.y & (s32)FULL_TURN_MASK, angles.z & (s32)FULL_TURN_MASK};
}

// ---------------------------------------------------------------- does it hold a place
// ENG 800809B0: a box that is tilted holds nothing
u32 box_holds(u32 box, u32 place) {
    if (body::angles(box, 0) || body::angles(box, 2)) return 0;
    const s32 half_width = body::box_width(box) / 2;
    const s32 half_height = body::box_height(box) / 2;
    const s32 half_depth = body::box_depth(box) / 2;
    const Vector middle = vector_at(box + body::POSITION);
    const Vector there = vector_at(place);
    const s32 angle = body::angles(box, 1);
    if (!angle) {
        return (less_than_apart(there.x, middle.x, half_width) ? WITHIN_X : 0) |
               (less_than_apart(there.y, middle.y, half_height) ? WITHIN_Y : 0) |
               (less_than_apart(there.z, middle.z, half_depth) ? WITHIN_Z : 0);
    }
    const Vector way = {(s16)(there.x - middle.x), (s16)(there.y - middle.y), (s16)(there.z - middle.z)};
    const Vector as_the_box_sees_it = shots::turned_around(way, -angle);
    return (abs(as_the_box_sees_it.x) < half_width ? WITHIN_X : 0) |
           (abs(as_the_box_sees_it.y) < half_height ? WITHIN_Y : 0) |
           (abs(as_the_box_sees_it.z) < half_depth ? WITHIN_Z : 0);
}

// ENG 80080BC0: a mistake of the game's, kept: of the squared radius it reads only the lower half
u32 ball_holds(u32 ball, u32 place) {
    const Vector middle = vector_at(ball + body::POSITION);
    const Vector there = vector_at(place);
    const s32 radius_squared = (u16)body::radius_squared(ball);
    const auto is_within = [&](s32 away) { return product(away, away) < radius_squared; };
    return (is_within(there.x - middle.x) ? WITHIN_X : 0) | (is_within(there.y - middle.y) ? WITHIN_Y : 0) |
           (is_within(there.z - middle.z) ? WITHIN_Z : 0);
}

// ENG 80080C48: along the ground a pillar holds a place within its circle, or not at all
u32 pillar_holds(u32 pillar, u32 place) {
    const Vector middle = vector_at(pillar + body::POSITION);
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
// ENG 80081164. The game also works out the direction of the corner here, and does nothing with it
void set_box(CPU* c, u32 box, u32 width, u32 height, u32 depth) {
    body::box_width.set(box, (u16)width);
    body::box_height.set(box, (u16)height);
    body::box_depth.set(box, (u16)depth);
    body::box_corner.set(box, (u16)call_game(c, ROUTINE_ANGLE_OF, width, depth));
}

void swap_width_and_depth(CPU* c, u32 box) {
    set_box(c, box, body::box_depth(box), body::box_height(box), body::box_width(box));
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
void simplify_box(CPU* c, u32 box) {
    const u32 width = body::box_width(box);
    if (width == body::box_height(box) && width == body::box_depth(box)) {
        take_off_turns(box, QUARTER_TURN_MASK, 3);
        return;
    }
    take_off_turns(box, HALF_TURN_MASK, 2);
    if (body::angles(box, 0) || body::angles(box, 1)) return;
    const s32 angle = body::angles(box, 2);
    if (angle >= THREE_QUARTERS) {
        swap_width_and_depth(c, box);             // a mistake of the game's, kept: the angle stays as it is
    } else if (angle >= HALF_TURN) {
        body::angles.set(box, 2, (s16)(angle - HALF_TURN));
    } else if (angle >= QUARTER_TURN) {
        body::angles.set(box, 2, (s16)(angle - QUARTER_TURN));
        swap_width_and_depth(c, box);
    }
}

// ENG 80080868: turning an upright pillar round itself changes nothing, nor does putting it upside down
void simplify_pillar(u32 pillar) {
    if (body::angles(pillar, 0)) return;
    body::angles.set(pillar, 1, 0);
    const s32 angle = body::angles(pillar, 2);
    if (angle >= HALF_TURN) body::angles.set(pillar, 2, (s16)(angle - HALF_TURN));
}

void turn_part(CPU* c, u32 part, u32 angles) {
    const u32 shape = body::shape(part);
    if (shape == body::BALL) return;
    const Vector wanted = less_whole_turns(vector_at(angles));
    const u32 own_angles = body::angles.at(part, 0);
    const Vector now = vector_at(own_angles);
    if (wanted.x == now.x && wanted.y == now.y && wanted.z == now.z) return;
    shots::write_vector(own_angles, wanted);
    body::half_34.set(part, 0);
    if (shape == body::PILLAR) simplify_pillar(part);
    if (shape == body::BOX) simplify_box(c, part);
}

// ENG 8008100C: the point of its outline straight ahead of its middle. It is worked out before the body moves.
void find_front(u32 the_body) {
    const u32 shape = body::shape(the_body);
    if (shape != body::PILLAR && shape != body::BOX) return;
    const s32 ahead = shape == body::PILLAR ? body::radius(the_body) : body::box_depth(the_body) / 2;
    const u32 matrix = thing::turned.at(body::thing(the_body), 0);
    const Vector way = turned_and_moved(matrix, {0, 0, (s16)ahead}, {0, 0, 0});
    const Vector middle = vector_at(the_body + body::POSITION);
    shots::write_vector(the_body + body::FRONT, {middle.x + way.x, middle.y + way.y, middle.z + way.z});
}

// Every part of a thing's body goes where the thing is now, turned as it is
void follow(CPU* c, u32 one, u32 angles, u32 matrix) {
    const u32 its_body = one + thing::BODY;
    const Vector place = vector_at(one + thing::POSITION);
    find_front(its_body);
    for (u32 part = its_body; part; part = body::next(part)) {
        const Vector middle = turned_and_moved(matrix, vector_at(part + body::OFFSET), place);
        turn_part(c, part, angles);
        shots::write_vector(part + body::POSITION, middle);
        mem_write16(part + body::POSITION + position::half_6.offset, 0);   // the game copies two bytes there that it never filled
    }
}

}  // namespace

// ENG 8007CBAC (body): it begins as a ball of no size, no one's. -> the body
u32 body_begin(CPU* c) {
    const u32 the_body = c->r[4];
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

// ENG 8007CBDC (body, bits): the end of a body. With LAST_OF_LEVEL its place is free again, if it was the last one taken
void body_end(CPU* c) {
    const u32 the_body = c->r[4];
    const u32 bits = c->r[5];
    if (!(bits & LAST_OF_LEVEL)) return;
    const u32 used = mem_read32(LEVEL_BODIES_USED);
    const u32 last = mem_read32(LEVEL_BODIES) + (used - 1) * body::SIZE;
    if (the_body == last) mem_write32(LEVEL_BODIES_USED, used - 1);
}

// ENG 8007CDA4 (a body it does not look at, -> a vector, where to): writes the vector's direction, 4096 long; of none, 0
void direction(CPU* c) {
    const Vector way = vector_at(c->r[5]);
    const u32 to = c->r[6];
    if (way.x || way.y || way.z) shots::write_direction(c, way, to);
    else shots::write_vector(to, {0, 0, 0});
}

// ENG 800808AC (body, -> a place, whether to look at its parts): -> WITHIN_X, WITHIN_Y and WITHIN_Z, for each side of the
// world along which the place is within the body. Of a body with parts the first is only asked whether the place can be in
// any of them, and the answer is that of the first other part it is over or under, or else of the last.
u32 body_holds(CPU* c) {
    const u32 whole = c->r[4];
    const u32 place = c->r[5];
    const bool look_at_parts = c->r[6];
    u32 answer = c->r[7];                         // a line answers whatever happened to be in this register
    if (!whole) return answer;
    answer = part_holds(whole, place, answer);
    if (!look_at_parts || !answer) return answer;
    for (u32 part = body::next(whole); part; part = body::next(part)) {
        answer = part_holds(part, place, answer);
        if (answer & ALONG_THE_GROUND) return answer;
    }
    return answer;
}

// ENG 80080EF4 (body, -> a place): its middle is there now
void body_move(CPU* c) { copy_position(c->r[4] + body::POSITION, c->r[5]); }

// ENG 80080F0C (body, -> a vector): how far its middle is from its thing's place
void body_set_offset(CPU* c) { copy_position(c->r[4] + body::OFFSET, c->r[5]); }

// ENG 80080F24 (body, angle): -> how far its outline is from its middle at this angle, seen from above; 0 without a shape
u32 body_edge_at(CPU* c) {
    const u32 the_body = c->r[4];
    const s32 angle = (s16)c->r[5];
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

// ENG 80081124 (body, shape): -> 1 if a part of it has this shape. A mistake of the game's, kept: the first part counts only
// when it is the only one
u32 body_has_shape(CPU* c) {
    const u32 whole = c->r[4];
    const u32 shape = c->r[5];
    if (!body::next(whole)) return body::shape(whole) == shape;
    for (u32 part = body::next(whole); part; part = body::next(part))
        if (body::shape(part) == shape) return 1;
    return 0;
}

// ENG 80081164 (box, -> its width, height and depth)
void body_set_box(CPU* c) {
    const u32 box = c->r[4];
    const u32 sides = c->r[5];
    set_box(c, box, mem_read16(sides), mem_read16(sides + 2), mem_read16(sides + 4));
}

// ENG 800811F4 (body, -> where it begins, -> where it ends): makes the body a line
void body_set_line(CPU* c) {
    const u32 line = c->r[4];
    const u32 from = c->r[5];
    const u32 to = c->r[6];
    copy_position(line + body::LINE_FROM, from);
    copy_position(line + body::LINE_TO, to);
    const Vector first = vector_at(line + body::LINE_FROM);
    const Vector last = vector_at(line + body::LINE_TO);
    shots::write_vector(line + body::POSITION, {(first.x + last.x) >> 1, (first.y + last.y) >> 1, (first.z + last.z) >> 1});

    const Vector way = {(s16)(last.x - first.x), (s16)(last.y - first.y), (s16)(last.z - first.z)};
    const u32 direction_at = line + body::LINE_DIRECTION;
    shots::write_vector(direction_at, {0, 0, 0});
    shots::write_direction(c, way, direction_at);
    body::length.set(line, (s16)shots::along(way, vector_at(direction_at)));
}

// ENG 80081318 (body, -> three angles): turns it that way
void body_turn(CPU* c) { turn_part(c, c->r[4], c->r[5]); }

// ENG 80081428 (body): -> how far it reaches from its middle along the ground, 1 without a shape
u32 body_radius(CPU* c) {
    const u32 the_body = c->r[4];
    const u32 no_shape = 1;
    switch (body::shape(the_body)) {
    case body::BALL:
    case body::PILLAR: return body::radius(the_body);
    case body::BOX:    return (u32)std::max(body::box_width(the_body), body::box_depth(the_body)) / 2;
    default:           return no_shape;
    }
}

// ENG 80081508 (): -> a body from those kept for the level's things
u32 body_of_level(CPU*) {
    const u32 used = mem_read32(LEVEL_BODIES_USED);
    mem_write32(LEVEL_BODIES_USED, used + 1);
    return mem_read32(LEVEL_BODIES) + used * body::SIZE;
}

// ENG 80081598 (-> a name, -> a longer one of at most 32 letters): -> 1 if the longer one has the name in it. A mistake of
// the game's, kept: a letter that does not fit is not tried again as the first, so AAB is not found in AAAB
u32 name_within(CPU* c) {
    const u32 name = c->r[4];
    const u32 longer = c->r[5];
    u32 fitting = 0;                              // letters of the name found so far, one after the other
    for (u32 i = 0; i < LONGEST_NAME; i++) {
        const bool fits = mem_read8(name + fitting) == mem_read8(longer + i);
        fitting = fits ? fitting + 1 : 0;
        if (fits && !mem_read8(name + fitting)) return 1;
    }
    return 0;
}

// ENG 80081BE0 (thing): its body has no parts beyond the first
void body_make_single(CPU* c) { body::next.set(c->r[4] + thing::BODY, 0); }

// ENG 80081BE8 (thing): its body goes along with it
void bodies_follow(CPU* c) {
    const u32 one = c->r[4];
    follow(c, one, one + thing::ANGLES, thing::turned.at(one, 0));
}

// ENG 80081CDC (thing, -> three angles): the same for a thing that is turned by other angles than its own
void bodies_follow_turned(CPU* c) {
    const u32 one = c->r[4];
    const u32 angles = c->r[5];
    constexpr u32 MATRIX_BYTES = 24;
    const StackRoom matrix(c, MATRIX_BYTES);
    call_game(c, ROUTINE_MATRIX_OF_ANGLES, angles, matrix.address());
    follow(c, one, angles, matrix.address());
}

}  // namespace physics
