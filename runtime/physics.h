// physics.h - what the rewrite's physics_*.cpp share (family OURS_PHYSICS, recomp/physics.inc). A body is the address of one
// of the game's records (game_records.h, body); its thing is the one whose body it is.
#pragma once
#include "game_records.h"
#include "shots.h"   // vectors, angles, and calling a routine of the game

namespace physics {

using shots::Vector;

// A line from one place to another, along which something is looked for
struct Line {
    Vector from, to;
    Vector direction;                      // 4096 long; 0 for a line of no length
    s32 length;                            // 0 to 65535
};

// ---- the console's arithmetic: it keeps the low 32 bits
inline s32 product(s32 a, s32 b) { return (s32)((u32)a * (u32)b); }
inline s32 dot(const Vector& a, const Vector& b) {
    return (s32)((u32)product(a.x, b.x) + (u32)product(a.y, b.y) + (u32)product(a.z, b.z));
}
inline u32 squared(const Vector& v) { return (u32)dot(v, v); }

// From one place to another, in the 16 bits the game keeps. On a map larger than the game's own the first form stops at
// their ends (map_sub16, rec.h); the port did not change every routine, so some have the second.
inline Vector way_between(const Vector& from, const Vector& to) {
    return {shots::apart(to.x, from.x), shots::apart(to.y, from.y), shots::apart(to.z, from.z)};
}
inline Vector way_between_on_a_small_map(const Vector& from, const Vector& to) {
    return {(s16)(to.x - from.x), (s16)(to.y - from.y), (s16)(to.z - from.z)};
}

// ---- a body (physics_body.cpp)
inline Vector middle_of(u32 the_body) { return shots::vector_at(the_body + body::POSITION); }
inline Vector angles_of(u32 the_body) { return shots::vector_at(body::angles.at(the_body, 0)); }
inline bool is_tilted(u32 the_body) { return body::angles(the_body, 0) || body::angles(the_body, 2); }
s32 radius_of(u32 the_body);               // how far it reaches along the ground
// v turned as the body's thing is
inline Vector turned_like_its_thing(u32 the_body, const Vector& v) {
    return shots::turned(thing::turned, body::thing(the_body), v, {0, 0, 0});
}
Line line_between(CPU* c, const Vector& from, const Vector& to);
Line line_of(u32 the_body);                // that of a body of shape LINE

// ---- whether two bodies touch, one routine for each two shapes; the order of the two does not matter
bool ball_touches_ball(u32 one, u32 other);                         // physics_touch.cpp
bool ball_touches_pillar(u32 ball, u32 pillar);
bool ball_touches_box(u32 ball, u32 box);
bool pillar_touches_pillar(u32 one, u32 other);
bool pillar_touches_box(u32 pillar, u32 box);
bool box_touches_box(u32 one, u32 other);                           // physics_touch_boxes.cpp
bool line_touches_ball(CPU* c, const Line& line, u32 ball);         // physics_touch_line.cpp
bool line_touches_pillar(CPU* c, const Line& line, u32 pillar);
bool line_touches_box(const Line& line, u32 box, u32 write_place_at);   // where it enters the box, unless that is 0

}
