// ai_route.cpp - the closed lines of places the computer's units follow (route, game_records.h): the outline of each
// thing that is in the way, which a unit goes round by, and the rounds the level's units make (ai.h).
#include "ai.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 LINE_MEETS_BODY = ra(0x80080DE0u);    // body, from, to, where to write the place: 1 if it does
constexpr u32 PLACE_IN_BODY = ra(0x800808ACu);      // body, place, 1: a bit for each axis along which it is within
constexpr u32 RANDOM = ra(0x80020984u);             // one of the game's random numbers
}

constexpr u32 NONE = 0xFFFF;                        // where the game keeps the number of a point: no point

u32 point_at(u32 of_route, u32 number) { return route::points(of_route) + route_point::SIZE * number; }

// The number after the last is 0 again
u32 or_first(u32 of_route, u32 number) { return number < route::count(of_route) ? number : 0; }

u32 shorter_way(CPU* c, u32 of_route, u32 from, u32 to) {
    return method(c, of_route, route::routines.offset, route::SHORTER_WAY, from, to);
}

struct Spot { u16 x, z; };

// Where a point is for one that keeps `away` from the line, in 4096ths of the farthest the line is made for
Spot spot_of(u32 point, u32 away) {
    const u32 WHOLE_SHIFT = 12;
    const u32 across = ((u32)(s32)route_point::out_x(point) * away) >> WHOLE_SHIFT;
    const u32 along = ((u32)(s32)route_point::out_z(point) * away) >> WHOLE_SHIFT;
    return {(u16)(route_point::x(point) + across), (u16)(route_point::z(point) + along)};
}

u32 distance_squared_to(u32 place, Spot spot) {
    const s32 across = (s16)(position::x(place) - spot.x);
    const s32 along = (s16)(position::z(place) - spot.z);
    return (u32)(across * across) + (u32)(along * along);
}

// ------------------------------------------------------------------ from one point to another
// GAME 800CE64C: `by` points on, back to the first past the end. Writes the new number and gives the point.
u32 step_round(u32 of_route, u32 number_at, u32 by_at) {
    const u32 next = or_first(of_route, (mem_read16(number_at) + mem_read16(by_at)) & 0xFFFF);
    mem_write16(number_at, (u16)next);
    return point_at(of_route, next);
}

u32 length_from_to(u32 of_route, u32 from, u32 to) {
    u32 length = 0;
    for (u32 i = from; i != to; i = or_first(of_route, i + 1)) length += route_point::length(point_at(of_route, i));
    return length;
}

// GAME 800CE7A0: from one point to another the shorter way round: the next point that way; the route keeps the direction
u32 next_the_shorter_way(u32 of_route, u32 from, u32 to) {
    const u32 count = route::count(of_route);
    if (from >= count) return 0;
    if (to >= count) return or_first(of_route, from + 1);
    const bool forward = length_from_to(of_route, from, to) < length_from_to(of_route, to, from);
    route::direction.set(of_route, forward ? 1 : -1);
    if (forward) return or_first(of_route, from + 1);
    return from == 0 ? count - 1 : from - 1;
}

// GAME 800CE68C: the next point for one that follows the route along where the ground ends; one that has no direction
// yet gets the shorter way to its goal's point.
u32 follow(CPU* c, u32 of_route, u32 along) {
    const u32 at = ground_end::point(along);
    switch (ground_end::direction(along)) {
    case 0:
        ground_end::point.set(along, (u8)shorter_way(c, of_route, at, ground_end::goal_point(along)));
        ground_end::direction.set(along, (s8)route::direction(of_route));
        break;
    case 1:
        ground_end::point.set(along, (u8)or_first(of_route, (u8)(at + 1)));
        break;
    case -1: {
        const u8 before = (u8)(at - 1);
        const u32 count = route::count(of_route);
        ground_end::point.set(along, before < count ? before : (u8)(count - 1));
        break;
    }
    }
    return point_at(of_route, ground_end::point(along));
}

// ------------------------------------------------------------------ where to join it
} // namespace

// GAME 800CE1AC: the point to go to first to get from one place to another round `what`, whose outline the route is: the
// nearest that can be seen from there, or, when that is nearer than `near` (squared), the next from it on the shorter
// way to the one nearest to the goal. 0 when none can be seen. A route without points answers with what PLACE_IN_BODY
// said, as the game does.
u32 join_round(CPU* c, u32 of_route, u32 from, u32 to, u32 what, u32 near, u32 away) {
    const u32 its_body = what + thing::BODY;
    const u32 inside = call(c, routine::PLACE_IN_BODY, its_body, from, 1);
    const u32 count = route::count(of_route);
    if (count == 0) return inside;

    StackRoom room(c, 2 * position::SIZE);
    const u32 spot_place = room.address();
    const u32 meets_at = room.address() + position::SIZE;
    const auto seen_from = [&](u32 place) {
        return inside || !call(c, routine::LINE_MEETS_BODY, its_body, place, spot_place, meets_at);
    };
    u32 first = NONE, last = NONE;
    u32 to_first = ~0u, to_last = ~0u; // how far those are, squared
    for (u32 i = 0; i < count; i++) {
        const Spot spot = spot_of(point_at(of_route, i), away);
        position::x.set(spot_place, (s16)spot.x);
        position::y.set(spot_place, 0);
        position::z.set(spot_place, (s16)spot.z);
        if (seen_from(from) && distance_squared_to(from, spot) < to_first) {
            to_first = distance_squared_to(from, spot);
            first = i;
        }
        if (seen_from(to) && distance_squared_to(to, spot) < to_last) {
            to_last = distance_squared_to(to, spot);
            last = i;
        }
    }
    if (first == NONE) return 0;
    if (to_first < near) {
        if (last == NONE) last = or_first(of_route, first + 1);
        first = shorter_way(c, of_route, first, last);
    }
    route::at.set(of_route, (u8)first);
    route::goal_at.set(of_route, (u8)last);
    return point_at(of_route, first);
}

namespace {

// Which point of the route a corner of the ground's end is: it has a number for each of the two sides
u32 number_of_corner(u32 corner, u32 side) {
    const u32 SECOND_SIDE_FROM = 256;
    return side < SECOND_SIDE_FROM ? ground_corner::first_number(corner) : ground_corner::second_number(corner);
}

} // namespace

// GAME 800CE450: the same along where the ground ends, whose two corners are points of the route: from the one to the
// other. What was found stays in the ground's end too.
u32 join_along(CPU* c, u32 of_route, u32 from, u32 along, u32 near, u32 away) {
    const u32 here = number_of_corner(ground_end::from(along), ground_end::from_side(along));
    const u32 there = number_of_corner(ground_end::to(along), ground_end::to_side(along));
    const bool is_there = distance_squared_to(from, spot_of(point_at(of_route, here), away)) < near;
    const u32 first = is_there ? shorter_way(c, of_route, here, there) : here;
    ground_end::direction.set(along, is_there ? (s8)route::direction(of_route) : 0);
    ground_end::point.set(along, (u8)first);
    ground_end::goal_point.set(along, (u8)there);
    route::at.set(of_route, (u8)first);
    route::goal_at.set(of_route, (u8)there);
    return point_at(of_route, first);
}

namespace {

// ------------------------------------------------------------------ the rounds of the level's units
// GAME 800CE910: writes where a point is; false when there is no such point. For NONE it is the one before the last, or
// the first of a route with only one.
bool place_of_point(u32 of_route, u32 number, u32 to) {
    const u32 count = route::count(of_route);
    if (number == NONE) number = count < 2 ? 0 : count - 2;
    else if (number >= count) return false;
    const u32 point = point_at(of_route, number);
    if (!point) return false;
    position::x.set(to, (s16)route_point::x(point));
    position::y.set(to, 0);
    position::z.set(to, (s16)route_point::z(point));
    return true;
}

// Any point but the one it is at; `by` on from that one
s16 random_point(CPU* c, u32 of_route, u32 number_at, s16 by) {
    const s32 count = route::count(of_route);
    if (count == 0) return 0; // the game stops here
    const s16 any = (s16)((s32)call(c, routine::RANDOM) % count);
    const s16 number = any == (s32)mem_read16(number_at) ? (s16)(any + by) : any;
    if (number >= count) return 0;
    return number < 0 ? (s16)(count - 1) : number;
}

// GAME 800CE9B0: the point after the one a unit is at, by the kind of round it makes. Writes its number, and which way
// to go on.
u32 next_of_round(CPU* c, u32 of_route, u32 number_at, u32 by_at) {
    s16 by = (s16)mem_read16(by_at);
    s16 number = (s16)(mem_read16(number_at) + by);
    const s32 count = route::count(of_route);
    switch (route::kind(of_route)) {
    case route::LOOP:
        if (number >= count) number = (s16)(number - count);
        else if (number < 0) number = (s16)(number + count);
        break;
    case route::TO_AND_FRO:
        if (number >= 0 && number < count) break;
        by = (s16)-by;
        number = (s16)(number + 2 * by);
        break;
    case route::AT_RANDOM:
        number = random_point(c, of_route, number_at, by);
        break;
    }
    mem_write16(number_at, (u16)number);
    mem_write16(by_at, (u16)by);
    return point_at(of_route, (u32)(s32)number);
}

} // namespace
} // namespace ai

// ------------------------------------------------------------------ in the game's place (recomp/ai.inc)
using namespace ai;

u32 ai_route_step_round(CPU* c) {
    const u32 of_route = c->r[4];
    const u32 number_at = c->r[5];
    const u32 by_at = c->r[6];
    return step_round(of_route, number_at, by_at);
}

u32 ai_route_shorter_way(CPU* c) {
    const u32 of_route = c->r[4];
    const u32 from = c->r[5] & 0xFFFF;
    const u32 to = c->r[6] & 0xFFFF;
    return next_the_shorter_way(of_route, from, to);
}

u32 ai_route_follow(CPU* c) {
    const u32 of_route = c->r[4];
    const u32 along = c->r[5];
    return follow(c, of_route, along);
}

u32 ai_route_join_round(CPU* c) {
    const u32 of_route = c->r[4];
    const u32 from = c->r[5];
    const u32 to = c->r[6];
    const u32 what = c->r[7];
    const u32 near = argument_on_stack(c, 4);
    const u32 away = argument_on_stack(c, 5);
    return join_round(c, of_route, from, to, what, near, away);
}

// (the third argument, where it wants to go, is not looked at)
u32 ai_route_join_along(CPU* c) {
    const u32 of_route = c->r[4];
    const u32 from = c->r[5];
    const u32 along = c->r[7];
    const u32 near = argument_on_stack(c, 4);
    const u32 away = argument_on_stack(c, 5);
    return join_along(c, of_route, from, along, near, away);
}

u32 ai_route_place_of_point(CPU* c) {
    const u32 of_route = c->r[4];
    const u32 number = c->r[5] & 0xFFFF;
    const u32 to = c->r[6];
    return place_of_point(of_route, number, to);
}

u32 ai_route_next_of_round(CPU* c) {
    const u32 of_route = c->r[4];
    const u32 number_at = c->r[5];
    const u32 by_at = c->r[6];
    return next_of_round(c, of_route, number_at, by_at);
}
