// physics.h - what the rewrite's physics_*.cpp share (family OURS_PHYSICS, recomp/physics.inc). A body is the address of one
// of the game's records (game_records.h, body); its thing is the one whose body it is.
// CPU* stays only in what asks a thing for its kind, which its own table of routines answers, or needs a routine of another part.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/battle/weapons/shots.h"   // vectors, angles, and calling a routine of the game
#include "physics_routines.h"
#include <functional>
#include <optional>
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
u32 make_new(u32 the_body);                // a ball of no size, no one's -> the same
void set_box(u32 box, u32 width, u32 height, u32 depth);
void make_line(u32 the_body, u32 from, u32 to);   // of a body of shape LINE: from one place to another
void put_middle_at(u32 the_body, u32 place);
void set_offset(u32 the_body, u32 way);    // how far from its thing its middle is, before the thing turns
void set_offset(u32 the_body, const Vector& way);
void turn_to(u32 the_body, const Vector& angles);
void make_single(u32 one);                 // of a thing: its body has no parts
void body_follows(u32 one);                // of a thing: its body and the parts go where it is, turned as it is
void body_follows_turned(u32 one, const Vector& angles);   // or turned by other angles
s32 radius_of(u32 the_body);               // how far it reaches along the ground
s16 top_of(u32 the_body);                  // how high its highest place is, up is negative; 0 for a line and without a shape,
s16 bottom_of(u32 the_body);               // and its lowest: 0 for a line, its middle without a shape
u32 reach_at(u32 the_body, s32 angle);     // how far it reaches from its middle that way along the ground
bool has_shape(u32 whole, u32 shape);      // whether it or one of its parts is of that shape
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
bool line_touches_pillar(const Line& line, u32 pillar);
bool line_touches_box(const Line& line, u32 box, u32 write_place_at);   // where it enters the box, unless that is 0
bool line_touches(const Line& line, u32 the_body, u32 write_place_at = 0);   // whatever the shape of the body is
bool bodies_touch(u32 one, u32 other);                              // physics_meet.cpp; whatever the shapes of the two are

// ---- what meets a body or a place (physics_meet.cpp), of some kinds of things, a bit for each ThingKind. No list gets longer than
// TOUCHES_MOST. Any part of a thing will do, unless it says otherwise
std::vector<u32> things_touching(u32 kinds, u32 the_body);
// Of a thing with parts each part that touches it, or else only the whole. Its own thing does not count, and a ghost touches nothing
std::vector<u32> bodies_touching(CPU* c, u32 kinds, u32 the_body, bool look_at_parts);
struct TouchingParts { u32 own, other; };
std::vector<TouchingParts> parts_touching(u32 kinds, u32 the_body);
std::vector<u32> things_at(u32 kinds, u32 place, u32 left_out);     // that have the place inside; only of the sector it is in

// ---- the bodies of what belongs to the level (physics_level.cpp)
void begin_level_bodies();                 // makes room for them
void keep_used_level_bodies();             // the level is there: of that room only what is taken stays, and one more
u32 take_level_body();
void end_body(u32 the_body, bool is_of_level);   // one of the level is free again, if it was the last one taken
// A thing's body from the parts of a mesh of its model that stand for a shape: false if there are none. One alone is the whole
// body; of more the body is a box around the whole mesh, and they are its parts
bool make_body_of_mesh(u32 one, u32 which);

// ---- the sectors of the map, 8 x 8 squares of ground each (physics_sectors.cpp): what stands where, in a list for each kind
struct Sectors {
    static constexpr u32 MOST = 9;
    u32 at[MOST];                          // -> sector
    u32 count = 0;
};
u32 sector_numbered(u32 number);           // a row of the map after the other, MAP_NS of them
u32 sector_at(const Vector& place);        // 0 off the map
u32 nearest_sector(const Vector& place);   // the same, but off the map the one next to it
void begin_sectors();                      // before a level is loaded: nothing is anywhere, and the map has the game's size
void add_line_to_sector(u32 the_sector, u32 line);   // a line at which the land ends, or a part of it
void add_to_sector(u32 the_sector, u32 kind, u32 one);
void remove_from_sector(CPU* c, u32 the_sector, u32 one);
void change_sector(CPU* c, u32 one);       // a thing is in the sector it is over now; off the map it stays in the one it was in
void change_to_nearest_sector(CPU* c, u32 one);
void leave_sector(CPU* c, u32 one);        // it is in none any more
Sectors sectors_around(u32 the_sector);    // it and those next to it, a row of the map after the other
// The sector that something moving from `place` along `way` comes to next, 0 when that is off the map or it does not move
// along the ground. `place` is then where it comes in.
u32 next_sector_along(Vector& place, const Vector& way);
std::vector<u32> sectors_within(const Vector& place, s32 reach, s32 most);   // those that near a place, no more than `most`
u32 crate_at(u32 place);                   // the crate that lies over or under a place, 0 none
u32 item_at(u32 place);                    // the item that lies there, 0 none
u32 counted_scenery_around(u32 the_sector);   // how much of the scenery in it and next to it the computer counts
// The nearest thing to a place along the ground, 0 none
struct Nearest { u32 thing = 0, distance_squared = ~0u; };
Nearest nearest_thing_in(u32 the_sector, u32 kinds, const Vector& place);
// Of the scenery that can be aimed at and whose type has all these bits; `so_far` is the nearest of other sectors
Nearest nearest_scenery_in(u32 the_sector, u32 type_bits, const Vector& place, Nearest so_far);
constexpr u32 LINES_ONLY = 9;              // the place among the kinds of the lines at which the ground ends: no thing is of this kind
constexpr u32 AS_HIGH_AS_IT_IS = 1u << 31; // among the kinds that ENG 8006E238 looks for: the way keeps the heights of its two ends
// Gives `look` each thing of these kinds (a bit each) that is in a sector
template <class Look> void for_each_in(u32 the_sector, u32 kinds, Look look) {
    for (u32 kind = 0; kind < sector::KINDS; kind++) {
        if (!(kinds >> kind & 1)) continue;
        for (u32 one = sector::first(the_sector, kind); one; one = thing::next_in_sector(one)) look(one);
    }
}

// ---- what is on the straight way from one place to another (physics_line.cpp), of some kinds, one thing left out or 0: the nearest
// of the first sector that has any, 0 none. With LINES_ONLY among the kinds it can be a ground_line, where the high ground ends
// This one looks only in the sector where the way begins and in those next to it. A mistake of the game's, kept: when that is off
// the map it takes what is at the address 0 for a sector
u32 thing_near_start_of_line(u32 kinds, const Vector& from, const Vector& to, u32 ignored);
// This one goes along the way sector by sector, with those next to each. With a height the way is level, so much over where each
// thing stands. What it met of the ends of the ground is noted for the computer
u32 first_thing_on_way(u32 kinds, const Vector& from, const Vector& to, u32 ignored, std::optional<s32> height);
// Follows the way past the end of the ground that was met, to the last end of the same high ground
void follow_past_ground_end(const Vector& from, const Vector& to);

// ---- what a player looks at (physics_sight.cpp), for who only asks: nothing is changed
struct InSight { u32 thing = 0; ThingKind kind = KIND_UNIT; };     // 0: nothing is
struct FromMiddle { s32 x, y; bool is_ahead; };                    // of the picture, in its dots; is_ahead: before the camera
using SeenAt = std::function<FromMiddle(const Vector& place)>;
// The thing of these kinds (a bit each) nearest to the middle of the picture, of those near the place
InSight thing_in_middle(u32 kinds, const Vector& near_place, const SeenAt& seen_at);
// Since the level began a player has looked at the zone of a rule, with nothing else in sight
bool a_zone_was_in_sight();
// The game's own: the thing of these kinds in the middle of a view's picture, of those near a place, 0 none. With no thing there it
// notes the place of a zone that is
u32 thing_looked_at(CPU* c, u32 the_view, u32 kinds, u32 near_place);

// ---- for the routines still called by their addresses
inline u32 argument_on_stack(CPU* c, u32 number) { return mem_read32(c->r[29] + 4 * number); }   // from 4, the fifth, on
inline u32 write_list(u32 at, const std::vector<u32>& list) {                                    // -> how many
    for (u32 i = 0; i < list.size(); i++) mem_write32(at + i * 4, list[i]);
    return (u32)list.size();
}

}
