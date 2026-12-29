// unit_route.cpp - the rewrite's units family: the way a level has laid out for a unit, a round of places it walks to one
// after the other, and what lies ahead of it.
#include "game/battle/map/map_size_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/map/level_parts.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/map/level.h"
#include "units.h"

namespace {


constexpr s32 ONE_SQUARE = 512;                      // map units
constexpr s32 HALF_SQUARE = ONE_SQUARE / 2;
constexpr u32 LEFT_BEHIND = 768 * 768;               // the square of how far a first place must be: nearer than this it is passed over
constexpr s32 ARRIVED = 1024 * 1024;                 // and of how near it must come to one to go on to the next,
constexpr s32 ARRIVED_IN_VEHICLE = 1536 * 1536;      // which a vehicle cannot do as closely
constexpr u32 NOTHING_NEARER = ~0u;
constexpr u32 ROUTINE_ROW = 8;                       // of a table of routines: what is added to the record, then the routine

u32 place_of_route(u32 its_route, u32 number) { return route::points(its_route) + number * route_point::SIZE; }

// On the ground: a route does not say how high
void put_on_point(CPU* c, u32 point, u32 where_to_write) {
    position::x.set(where_to_write, (s16)route_point::x(point));
    position::z.set(where_to_write, (s16)route_point::z(point));
    position::y.set(where_to_write, (s16)ground_height(c, where_to_write));
}

bool is_near(u32 buddy, u32 point) {
    // the port made only x ready for a larger map
    const s32 off_x = (s16)map_sub16(route_point::x(point), (u32)unit::x(buddy));
    const s32 off_z = (s16)(route_point::z(point) - unit::z(buddy));
    return product(off_x, off_x) + product(off_z, off_z) <= (unit::vehicle(buddy) ? ARRIVED_IN_VEHICLE : ARRIVED);
}

// -> the point that comes after the one it goes to; the route notes in the unit which that is, and which way round it goes
u32 go_on_to_next(CPU* c, u32 buddy) {
    const u32 its_route = unit::route(buddy), row = route::routines(its_route) + route::STEP_ROUND * ROUTINE_ROW;
    return call_game(c, mem_read32(row + 4), its_route + (u32)(s16)mem_read16(row), unit::route_place.at(buddy), unit::route_way.at(buddy));
}

// The half square a place is in, counted from the map's corner; towards 0 as the console divides
u32 half_square(s32 place, s32 half_of_map) { return (u16)((place + half_of_map) / HALF_SQUARE); }

}  // namespace

// where_to_write: -> a place. The point of its route it begins with, the nearest that it is not at
// already. When it is near to all of them there is none: the place is 0, and its round begins with the first point. There
// the game forgot to set a number, and noted whatever its caller was counting with.
void unit_nearest_stop(CPU* c, u32 buddy, u32 where_to_write) {
    const u32 its_route = unit::route(buddy);
    u32 chosen = 0, least = NOTHING_NEARER;
    clear_vector(where_to_write);
    for (u32 number = 0; number < route::count(its_route); number++) {
        const u32 point = place_of_route(its_route, number);
        const s32 off_x = (s16)(unit::x(buddy) - route_point::x(point)), off_z = (s16)(unit::z(buddy) - route_point::z(point));
        const u32 distance = (u32)(off_x * off_x) + (u32)(off_z * off_z);
        if (distance >= least || distance <= LEFT_BEHIND) continue;
        least = distance;
        chosen = number;
    }
    if (least != NOTHING_NEARER) put_on_point(c, place_of_route(its_route, chosen), where_to_write);
    unit::route_place.set(buddy, (u16)chosen);
}

// The same: where its route takes it now: on to the next point once it is near
void unit_next_stop(CPU* c, u32 buddy, u32 where_to_write) {
    u32 point = place_of_route(unit::route(buddy), unit::route_place(buddy));
    if (is_near(buddy, point)) point = go_on_to_next(c, buddy);
    put_on_point(c, point, where_to_write);
}

// The same: the first point of its route. It goes on being on its way to the one it had
void unit_first_stop(CPU* c, u32 buddy, u32 where_to_write) {
    put_on_point(c, place_of_route(unit::route(buddy), 0), where_to_write);
}

// The same: any point of its route. A mistake of the game's, kept: it writes the
// point's x as its z too, and no height
void unit_any_stop(u32 buddy, u32 where_to_write) {
    const u32 its_route = unit::route(buddy);
    const u32 chosen = maths::random_number() % route::count(its_route);
    const u16 x = route_point::x(place_of_route(its_route, chosen));
    position::x.set(where_to_write, (s16)x);
    position::z.set(where_to_write, (s16)x);
    unit::route_place.set(buddy, (u16)chosen);
}

// -> the open tunnel on the way it walks, no further than how_far, 0 none
u32 unit_tunnel_ahead(u32 buddy, s32 how_far) {
    const s32 x = unit::x(buddy), z = unit::z(buddy);
    const Flat way = direction_at(unit::walk_angle(buddy));
    const s32 to_x = x + (product(way.x, how_far) >> 12), to_z = z + (product(way.z, how_far) >> 12);
    return level::tunnel_between(half_square(x, (s32)MAP_HX), half_square(z, (s32)MAP_HZ),
                                 half_square(to_x, (s32)MAP_HX), half_square(to_z, (s32)MAP_HZ));
}

// ---------------------------------------------------------------- still called by their addresses
void unit_nearest_stop(CPU* c) { unit_nearest_stop(c, c->r[4], c->r[5]); }   // ENG 8005DE30
void unit_next_stop(CPU* c) { unit_next_stop(c, c->r[4], c->r[5]); }   // ENG 8005DF68
void unit_first_stop(CPU* c) { unit_first_stop(c, c->r[4], c->r[5]); }   // ENG 8005E128
void unit_any_stop(CPU* c) { unit_any_stop(c->r[4], c->r[5]); }   // ENG 8005E098
u32 unit_tunnel_ahead(CPU* c) { return unit_tunnel_ahead(c->r[4], (s32)c->r[5]); }   // ENG 8005D96C
