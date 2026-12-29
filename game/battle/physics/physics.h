// physics.h - what the rewrite's physics_*.cpp share (family OURS_PHYSICS, recomp/physics.inc). A body is the address of one
// of the game's records (game_records.h, body); its thing is the one whose body it is.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/battle/weapons/shots.h"   // vectors, angles, and calling a routine of the game
#include "physics_routines.h"
#include <functional>
#include <vector>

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
// their ends (map_sub16, map_size_routines.h); the port has that in most routines, not in all.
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
s16 top_of(u32 the_body);                  // how high its highest place is, up is negative; 0 for a line and without a shape,
s16 bottom_of(u32 the_body);               // and its lowest: 0 for a line, its middle without a shape
void make_new(u32 the_body);               // a ball of no size, no one's
void set_box(u32 box, u32 width, u32 height, u32 depth);
// v turned as the body's thing is
inline Vector turned_like_its_thing(u32 the_body, const Vector& v) {
    return shots::turned(thing::turned, body::thing(the_body), v, {0, 0, 0});
}
// Whether a body holds a place: a bit for each side of the world along which the place is within it
constexpr u32 WITHIN_X = 1, WITHIN_Y = 2, WITHIN_Z = 4;
constexpr u32 ALONG_THE_GROUND = WITHIN_X | WITHIN_Z;
u32 what_holds(u32 whole, u32 place, bool look_at_parts, u32 answer_of_line);
constexpr u32 INSIDE = ALONG_THE_GROUND | WITHIN_Y;
Line line_between(const Vector& from, const Vector& to);
Line line_of(u32 the_body);                // that of a body of shape LINE

// ---- whether two bodies touch, one routine for each two shapes; the order of the two does not matter
bool ball_touches_ball(u32 one, u32 other);                         // physics_touch.cpp
bool ball_touches_pillar(u32 ball, u32 pillar);
bool ball_touches_box(u32 ball, u32 box);
bool pillar_touches_pillar(u32 one, u32 other);
bool pillar_touches_box(u32 pillar, u32 box);
bool box_touches_box(u32 one, u32 other);                           // physics_touch_boxes.cpp
bool line_touches_ball(const Line& line, u32 ball);         // physics_touch_line.cpp
Vector mistaken_way_aside(const Vector& way, const Vector& direction);   // `way` without its part along the direction, almost
bool line_touches_pillar(CPU* c, const Line& line, u32 pillar);
bool line_touches_box(const Line& line, u32 box, u32 write_place_at);   // where it enters the box, unless that is 0
bool line_touches(CPU* c, const Line& line, u32 the_body, u32 write_place_at = 0);   // whatever the shape of the body is
bool bodies_touch(CPU* c, u32 one, u32 other);                      // physics_meet.cpp; whatever the shapes of the two are

// ---- the sectors of the map, 8 x 8 squares of ground each (physics_sectors.cpp): what stands where, in a list for each kind
struct Sectors {
    static constexpr u32 MOST = 9;
    u32 at[MOST];                          // -> sector
    u32 count = 0;
};
u32 sector_numbered(u32 number);           // a row of the map after the other, MAP_NS of them
u32 sector_at(const Vector& place);        // 0 off the map
Sectors sectors_around(u32 the_sector);    // it and those next to it, a row of the map after the other
// The sector that something moving from `place` along `way` comes to next, 0 when that is off the map or it does not move
// along the ground. `place` is then where it comes in.
u32 next_sector_along(Vector& place, const Vector& way);
std::vector<u32> sectors_within(const Vector& place, s32 reach, s32 most);   // those that near a place, no more than `most`
constexpr u32 LINES_ONLY = 9;              // the place among the kinds of the lines at which the ground ends: no thing is of this kind
constexpr u32 AS_HIGH_AS_IT_IS = 1u << 31; // among the kinds that ENG 8006E238 looks for: the way keeps the heights of its two ends
// Gives `look` each thing of these kinds (a bit each) that is in a sector
template <class Look> void for_each_in(u32 the_sector, u32 kinds, Look look) {
    for (u32 kind = 0; kind < sector::KINDS; kind++) {
        if (!(kinds >> kind & 1)) continue;
        for (u32 one = sector::first(the_sector, kind); one; one = thing::next_in_sector(one)) look(one);
    }
}

// ---- what a player looks at (physics_sight.cpp), for who only asks: nothing is changed
struct InSight { u32 thing = 0; ThingKind kind = KIND_UNIT; };     // 0: nothing is
struct FromMiddle { s32 x, y; bool is_ahead; };                    // of the picture, in its dots; is_ahead: before the camera
using SeenAt = std::function<FromMiddle(const Vector& place)>;
// The thing of these kinds (a bit each) nearest to the middle of the picture, of those near the place
InSight thing_in_middle(u32 kinds, const Vector& near_place, const SeenAt& seen_at);
// Since the level began a player has looked at the zone of a rule, with nothing else in sight
bool a_zone_was_in_sight();

}
