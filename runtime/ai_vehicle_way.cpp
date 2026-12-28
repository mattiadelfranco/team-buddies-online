// ai_vehicle_way.cpp - how a unit finds its way in a vehicle (ai.h): as on foot (ai_way.cpp) it looks at the straight line, and
// makes goals to go by way of a place beside what it meets there. It does not look at the areas of the ground, it
// keeps farther away from what it goes round, and a saucer flies over where the ground ends.
#include "ai.h"

namespace ai {
namespace {

// The orders for the legs, rows of the disc's ACTION table
constexpr u32 DRIVE_THERE = 218;                    // from place to place, without stopping
constexpr u32 DRIVE_THERE_AND_STOP = 219;
constexpr u32 PAST_ITS_SIDE = 215;                  // ... looks for the way again from there
constexpr u32 NEAR_ENOUGH_TO_FIRE = 221;            // and stops as soon as it could hit its enemy
constexpr u32 FLY_THERE = 225, FLY_TO_ENEMY = 226, FLY_TO_FRIEND = 413;

constexpr u32 GROUND = 9;                           // as a kind: the lines where the ground ends, or ground that is a wall
constexpr u32 EYES = (u32)-512;                     // so high above the ground, up is negative
constexpr u32 NONE_IGNORED = 0;
constexpr u32 NEAR_A_POINT = 256 * 256;             // so near a route's point (squared) it goes on to the next
constexpr u32 OFF_THE_LINE = 512;                   // how far it keeps from a route, in 4096ths of the farthest

// GAME 800DBC14: whether it can go by there and has not planned to already
bool side_is_free(const Job& job, u32 side) {
    const u32 SOLID = kind_bit(KIND_CRATE) | kind_bit(KIND_VEHICLE) | kind_bit(KIND_SCENERY) | kind_bit(GROUND);
    if (thing_at(job.c, job.buddy, side, SOLID, NONE_IGNORED)) return false;
    if (path_goes_through(job.of_mind, side)) return false;
    return on_the_map(job.c, side) && !mem_read32(GROUND_IN_THE_WAY);
}

// The goal that is carried out first is made last
void go_by(const Job& job, u32 order, u32 first, u32 to, bool marked = false) {
    make_on_the_way(job.c, job.of_goal, goal::order(job.of_goal), to);
    make_on_the_way(job.c, job.of_goal, order, first, marked);
}

// To a point of a route, but some way off it
void go_by_point(const Job& job, u32 point, u32 to, bool marked = false) {
    const u32 AN_EIGHTH = 3;                        // to shift by
    const StackRoom room(job.c, position::SIZE);
    const u32 place = room.address();
    clear_place(place);
    write_place(place, route_point::x(point) + (route_point::out_x(point) >> AN_EIGHTH), 0,
                route_point::z(point) + (route_point::out_z(point) >> AN_EIGHTH));
    go_by(job, DRIVE_THERE, place, to, marked);
}

// Where a route is joined from. A ghost's body is in front of it.
u32 joins_from(const Job& job) {
    return sort_of(job.c, job.buddy) == thing::GHOST ? measured_from(job.buddy) : place_of(job.buddy);
}

bool go_past_a_side(const Job& job, u32 what, Flat direction, u32 to) {
    const u32 from = place_of(job.buddy);
    const StackRoom room(job.c, 3 * position::SIZE);
    const u32 place = room.address();
    const Sides sides = {place + position::SIZE, place + 2 * position::SIZE};
    clear_place(sides.left);
    clear_place(sides.right);
    if (!two_sides(job.c, what, sides, from, direction)) return false;
    const bool left = side_is_free(job, sides.left);
    const bool right = side_is_free(job, sides.right);
    if (!take_side(from, sides, left, right, place)) return false;
    go_by(job, PAST_ITS_SIDE, place, to);
    return true;
}

// Past a thing: from point to point of the line round it, or, when it has none, to one of its two sides
bool drive_round(const Job& job, u32 what, Flat direction, u32 to) {
    if (stands_inside(job.c, job.buddy, what)) {
        make_on_the_way(job.c, job.of_goal, DRIVE_THERE, to);
        return true;
    }
    const u32 outline = thing::outline(what);
    if (!outline) return go_past_a_side(job, what, direction, to);
    const u32 point = join_round(job.c, outline, joins_from(job), to, what, NEAR_A_POINT, OFF_THE_LINE);
    if (!point) return false;
    go_by_point(job, point, to);
    return true;
}

bool drive_along_ledge(const Job& job, u32 to) {
    const bool MARKED = true;
    const u32 point = join_ledge(job.c, job.buddy, joins_from(job), NEAR_A_POINT, OFF_THE_LINE);
    if (!point) return false;
    go_by_point(job, point, to, MARKED);
    return true;
}

// Nothing in the way: how it goes there depends on what for, and on whether it flies. The numbers are the goal's sort, as in
// ai_vehicle.cpp.
void go_straight_there(const Job& job, u32 to) {
    const u32 TO_ENEMY = 114, TO_THING_248 = 157, TO_FRIEND = 223, TO_POINT = 52, ON_ITS_WAY = 208;
    const u32 its_species = vehicle::species(unit::vehicle(job.buddy));
    const bool in_a_plane = its_species == vehicle::PLANE;
    const auto go = [&](u32 order) { make_on_the_way(job.c, job.of_goal, order, to); };
    switch (job.sort()) {
    case TO_ENEMY: case TO_THING_248:
        if (in_a_plane) goal_make(job.c, job.of_goal, FLY_TO_ENEMY);
        else go(NEAR_ENOUGH_TO_FIRE);
        return;
    case TO_FRIEND:
        if (in_a_plane) goal_make(job.c, job.of_goal, FLY_TO_FRIEND);
        else go(DRIVE_THERE_AND_STOP);
        return;
    case TO_POINT: return go(in_a_plane ? FLY_THERE : DRIVE_THERE_AND_STOP);
    case ON_ITS_WAY: return go(in_a_plane ? FLY_THERE : DRIVE_THERE);
    default:
        if (in_a_plane) return go(FLY_THERE);
        return go(its_species == vehicle::SAUCER ? DRIVE_THERE_AND_STOP : DRIVE_THERE);
    }
}

} // namespace

// GAME 800DB580 and 800DB5B8
bool find_way_to_drive(const Job& job, u32 to) {
    const u32 from = place_of(job.buddy);
    const Flat direction = direction_of(job.c, way_between(flat_at(from), flat_at(to)));
    const bool in_a_saucer = vehicle::species(unit::vehicle(job.buddy)) == vehicle::SAUCER;
    const u32 in_the_way = in_a_saucer ? kind_bit(KIND_SCENERY) : kind_bit(KIND_SCENERY) | kind_bit(GROUND);
    const u32 what = first_in_line(job.c, job.of_goal, from, to, in_the_way, EYES, NONE_IGNORED);
    if (what) return drive_round(job, what, direction, to);
    if (mem_read32(LEDGE_CROSSED)) return drive_along_ledge(job, to);
    go_straight_there(job, to);
    return true;
}

} // namespace ai
