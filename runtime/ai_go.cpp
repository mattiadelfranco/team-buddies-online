// ai_go.cpp - the goal to go somewhere (sort 19; ai.h). Most orders have such a goal somewhere below them: "to the crate",
// "to the pad", "to where it can hit its enemy". Which place that is depends on the number of the order. The goal walks
// nowhere itself: when it begins it works out the place and has the way found, which makes goals of other sorts below it.
//
// There are two of this sort: one works its place out, the other is given it when it is made and puts it on its mind's
// path. They share all but how they are made and how they end.
#include "ai.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 ANGLE_OF = ra(0x80022E5Cu);           // x, z: the angle of that direction
constexpr u32 SQUARE_ROOT = ra(0x80023180u);
constexpr u32 PACE_OF = ra(0x80054704u);            // unit: how fast it walks with what it carries
constexpr u32 NEAREST_POINT = ra(0x8005DE30u);      // unit, where to write it: the points of the round it makes: the nearest,
constexpr u32 NEXT_POINT = ra(0x8005DF68u);         // the next,
constexpr u32 RANDOM_POINT = ra(0x8005E098u);       // or any
constexpr u32 NUMBER_IN_TEAM = ra(0x800791FCu);     // team, unit
constexpr u32 PLACE_IN_BODY = ra(0x800808ACu);      // body, place, 1: a bit for each axis along which it is within
constexpr u32 HALF_WIDTH = ra(0x80080F24u);         // body, angle: how far it reaches from its middle
constexpr u32 GROUND_HEIGHT = ra(0x800AB6B0u);      // place
constexpr u32 ON_THE_MAP = ra(0x800ABCBCu);         // place
constexpr u32 NEAREST_ZONE = ra(0x800E4DC8u);       // where to write its middle, place: a drop zone with a crate, 0 none
constexpr u32 SQUARE_MIDDLE = ra(0x800E939Cu);      // pad, where to write it, which square
constexpr u32 ZONE_IS_OPEN = ra(0x800EA254u);       // zone
constexpr u32 SPECIAL_CRATE = ra(0x800EA8A8u);      // the black crate of a mission, 0 none
}

constexpr u32 METHODS = ra(0x800C4DF4u);            // the tables of the two sorts' routines
constexpr u32 METHODS_WITH_PLACE = ra(0x800C4D94u);

constexpr u32 POINTER_BYTES = 4;                    // what the memory of these goals begins with, the goal comes behind it
constexpr u32 MIDDLE_SQUARE = 4;                    // of a pad's nine
constexpr u32 ORDER_AS_IT_IS = 98;                  // to a place, without looking for a better one
constexpr u32 NO_THING = 0, NO_SIZE = 0;
constexpr u32 ONE_SHIFT = 12;                       // a direction is 4096 long

constexpr bool POSSIBLE = true;

// The goal at work, with whom and what it is about
struct Trip {
    CPU* c;
    u32 of_goal;
    u32 of_mind = goal::mind(of_goal);
    u32 buddy = mind::unit(of_mind);
    u32 enemy = mind::enemy(of_mind);
    u32 from() const { return place_of(buddy); }
    u32 number() const { return order_row::number(goal::order_row(of_goal)); }
};

u32 kind_of(CPU* c, u32 what) { return method(c, what, thing::routines.offset, thing::KIND); }
u32 sort_of(CPU* c, u32 what) { return method(c, what, thing::routines.offset, thing::SORT); }

u32 pad_of(u32 buddy) { return team::pad(unit::team(buddy)); }
u32 base_of(u32 buddy) { return pad::base_thing(pad_of(buddy)); }

u32 half_width(CPU* c, u32 what) {
    const u32 NO_ANGLE = 0;
    return call(c, routine::HALF_WIDTH, what + thing::BODY, NO_ANGLE) & 0xFFFF;
}

bool find_way_to(const Trip& trip, u32 place) { return find_way(trip.c, trip.of_goal, trip.buddy, trip.from(), place); }

bool go_as_it_is(const Trip& trip, u32 place) {
    make_on_the_way(trip.c, trip.of_goal, ORDER_AS_IT_IS, place);
    return true;
}

// ------------------------------------------------------------------ where to
bool go_beside_friend(const Trip& trip, u32 place) {
    const s32 A_SQUARE = 512;
    const u32 whom = mind::friend_unit(trip.of_mind);
    stand_beside(trip.c, trip.of_goal, place, {trip.buddy, place_of(whom), A_SQUARE, whom, NO_SIZE});
    return find_way_to(trip, place);
}

// So near to its enemy that they touch
bool go_up_to_enemy(const Trip& trip, u32 place) {
    const s32 touching = (s32)(half_width(trip.c, trip.enemy) + half_width(trip.c, trip.buddy));
    stand_beside(trip.c, trip.of_goal, place, {trip.buddy, place_of(trip.enemy), touching, trip.enemy, NO_SIZE});
    return find_way_to(trip, place);
}

// To where its weapon reaches its enemy. That is measured from the enemy's middle, which for some large scenery is still
// inside it: then from its side.
bool go_within_reach(const Trip& trip, u32 place) {
    const u32 A_SQUARE = 512, WITHIN_ON_THE_GROUND = 5, EACH_PART_OF_IT = 1;
    const u32 two_thirds = attack_reach(trip.of_mind) * 8 / 12;
    const u32 more = weapon_word_184(trip.of_mind);
    const u32 at = place_of(trip.enemy);
    stand_beside(trip.c, trip.of_goal, place, {trip.buddy, at, (s32)(two_thirds + more), trip.enemy, NO_SIZE});
    const u32 its_body = trip.enemy + thing::BODY;
    if (sort_of(trip.c, trip.enemy) == thing::STRUCTURE &&
        call(trip.c, routine::PLACE_IN_BODY, its_body, place, EACH_PART_OF_IT) == WITHIN_ON_THE_GROUND) {
        const u32 from_side = half_width(trip.c, trip.enemy) + two_thirds + A_SQUARE + more;
        stand_beside(trip.c, trip.of_goal, place, {trip.buddy, at, (s32)from_side, trip.enemy, NO_SIZE});
    }
    return find_way_to(trip, place);
}

// To a seat of its vehicle. That it has one is_possible has made sure of; without one the game would go to whatever is on
// its stack, here that is the middle of the map.
bool go_to_seat(const Trip& trip, u32 place, bool gunners) {
    const u32 its_vehicle = mind::vehicle(trip.of_mind);
    if (its_vehicle) {
        const s32 seat = gunners ? vehicle_type::gunner_seat(vehicle::type(its_vehicle)) : 0;
        copy_place(place, vehicle::seat_place(its_vehicle, (u32)seat));
    }
    return find_way_to(trip, place);
}

bool go_to_drop_zone(const Trip& trip, u32 place) {
    const u32 nearest = call(trip.c, routine::NEAREST_ZONE, place, trip.from());
    mind::zone.set(trip.of_mind, nearest);
    return nearest && find_way_to(trip, place);
}

// To the drop zone nearest to the base of someone's team, or, when it has lost that, to the unit itself
bool go_to_zone_at_base(const Trip& trip, u32 place, u32 whose) {
    const u32 its_base = base_of(whose);
    call(trip.c, routine::NEAREST_ZONE, place, its_base ? place_of(its_base) : trip.from());
    return go_as_it_is(trip, place);
}

// To someone's pad. The game's fault: it looks for a place beside it, and then goes to its middle all the same.
bool go_to_pad(const Trip& trip, u32 place, u32 whose) {
    const s32 FROM_THE_MIDDLE = 1280;
    const StackRoom beside(trip.c, position::SIZE);
    call(trip.c, routine::SQUARE_MIDDLE, pad_of(whose), place, MIDDLE_SQUARE);
    stand_beside(trip.c, trip.of_goal, beside.address(), {trip.buddy, place, FROM_THE_MIDDLE, NO_THING, NO_SIZE});
    return go_as_it_is(trip, place);
}

bool go_to_point_of_round(const Trip& trip, u32 place, u32 which) {
    call(trip.c, which, trip.buddy, place);
    return go_as_it_is(trip, place);
}

bool turn_round(const Trip& trip) {
    unit::route_way.set(trip.buddy, (u16)-unit::route_way(trip.buddy));
    return true;
}

bool go_beside_thing(const Trip& trip, u32 place, u32 what) {
    const u32 AWAY = 768;
    const u32 distance = half_width(trip.c, what) + half_width(trip.c, trip.buddy) + AWAY;
    stand_beside(trip.c, trip.of_goal, place, {trip.buddy, place_of(what), (s32)distance, what, NO_SIZE});
    return go_as_it_is(trip, place);
}

// Away from the black crate, when it is near. The game's fault: it brings the crate's place down along with the direction
// it adds, so the place it goes to is always the middle of the map.
bool go_away_from_special_crate(const Trip& trip, u32 place) {
    const s32 NEAR = 3840;
    const u32 crate = call(trip.c, routine::SPECIAL_CRATE);
    if (!crate) return false;
    const Flat crate_at = flat_at(place_of(crate)), here = flat_at(trip.from());
    const Flat away = way_between(crate_at, here);
    if (dot(away, away) > NEAR * NEAR) return false;
    const Flat direction = direction_at(call(trip.c, routine::ANGLE_OF, (u32)(here.x - crate_at.x), (u32)(here.z - crate_at.z)));
    position::x.set(place, (s16)((crate_at.x + direction.x * NEAR) >> ONE_SHIFT));
    position::z.set(place, (s16)((crate_at.z + direction.z * NEAR) >> ONE_SHIFT));
    position::y.set(place, (s16)call(trip.c, routine::GROUND_HEIGHT, place));
    return find_way_to(trip, place);
}

// GAME 800D2170: what each order makes of it. False: it can't be done.
bool begin(const Trip& trip) {
    const u32 AFTER_THE_WAY = 612; // an order: the goals made first are carried out last
    const StackRoom room(trip.c, position::SIZE);
    const u32 place = room.address();
    position::first_half.set(place, 0);
    position::second_half.set(place, 0);
    const u32 of_mind = trip.of_mind;
    switch (trip.number()) {
    case 1: case 97: case 98: case 125: case 611: case 629: case 656:
        return find_way_to(trip, path_next(of_mind));
    case 59: return find_way_to(trip, place_of(mind::item(of_mind)));
    case 81:
        goal_started(trip.of_goal);
        path_clear(of_mind);
        return true;
    case 99:
        go_beside_pad(trip.c, trip.of_goal, trip.buddy);
        return true;
    case 100: return go_as_it_is(trip, path_next(of_mind));
    case 101:
        goal_make(trip.c, trip.of_goal, AFTER_THE_WAY);
        return find_way_to(trip, path_next(of_mind));
    case 102: return go_beside_friend(trip, place);
    case 103: case 111: case 112: return go_up_to_enemy(trip, place);
    case 104:
        goal_started(trip.of_goal);
        return true;
    case 106:
        walk_past(trip.c, of_mind, mind::crate(of_mind));
        return find_way_to(trip, path_next(of_mind));
    case 107: return go_to_seat(trip, place, false);
    case 108: return go_to_seat(trip, place, true);
    case 110: return go_within_reach(trip, place);
    case 113: return go_to_drop_zone(trip, place);
    case 114: return go_to_zone_at_base(trip, place, trip.buddy);
    case 115: return go_to_zone_at_base(trip, place, trip.enemy);
    case 116: return go_to_zone_at_base(trip, place, mind::friend_unit(of_mind));
    case 117: return go_to_pad(trip, place, trip.enemy);
    case 118: return go_to_pad(trip, place, mind::friend_unit(of_mind));
    case 130:
        walk_past(trip.c, of_mind, mind::vehicle(of_mind));
        return find_way_to(trip, place_of(mind::vehicle(of_mind)));
    case 134: case 457: case 628: return find_way_to(trip, of_mind + mind::POINT);
    case 404: return go_to_point_of_round(trip, place, routine::NEAREST_POINT);
    case 405: return go_to_point_of_round(trip, place, routine::NEXT_POINT);
    case 406: return turn_round(trip);
    case 407: return go_to_point_of_round(trip, place, routine::RANDOM_POINT);
    case 419: return go_as_it_is(trip, place_of(mind::thing_244(of_mind)));
    case 420: return go_beside_thing(trip, place, mind::thing_248(of_mind));
    case 630: return go_away_from_special_crate(trip, place);
    case 655: return trip.enemy && find_way_to(trip, place_of(trip.enemy));
    default: return true;
    }
}

// GAME 800D2B4C: only order 81 does something by itself: its path becomes one step, away from its enemy, in one of two
// directions. That is a direction, not a place.
void act(const Trip& trip) {
    const u32 TURN_FROM_ENEMY = 81, HALF_TURN = 2048;
    if (trip.number() != TURN_FROM_ENEMY) return;
    path_clear(trip.of_mind);
    const Flat here = flat_at(trip.from()), there = flat_at(place_of(trip.enemy));
    const u32 angle = call(trip.c, routine::ANGLE_OF, (u32)(here.x - there.x), (u32)(here.z - there.z)) & ~(HALF_TURN - 1);
    const Flat direction = direction_at(angle);
    const StackRoom step(trip.c, position::SIZE);
    position::x.set(step.address(), (s16)direction.x);
    position::y.set(step.address(), 0);
    position::z.set(step.address(), (s16)direction.z);
    position::half_6.set(step.address(), (u16)angle);
    path_add(trip.of_mind, step.address());
}

// ------------------------------------------------------------------ whether it is there
bool is_off_its_pad(const Trip& trip) {
    const u32 BESIDE_IT = 768 * 768;
    const StackRoom middle(trip.c, position::SIZE);
    pad_square_middle(trip.c, middle.address(), trip.buddy, MIDDLE_SQUARE);
    return !within(BESIDE_IT, middle.address(), trip.from());
}

bool has_come_to_crate(const Trip& trip) {
    const u32 NEAR = 288 * 288;
    if (mind::path_top(trip.of_mind) < 0 || within(NEAR, trip.from(), path_next(trip.of_mind))) return true;
    const u32 touched = unit::touched(trip.buddy);
    return touched && touched == mind::crate(trip.of_mind);
}

// In the zone, if there is still something to come for
bool has_come_to_drop_zone(const Trip& trip) {
    const u32 there = mind::zone(trip.of_mind);
    if (!there) return false;
    if (!call(trip.c, routine::ZONE_IS_OPEN, there) && zone::waiting(there, 0) + zone::waiting(there, 1) == 0) return false;
    const u32 reach = (u32)product(zone::reach(there), zone::reach(there));
    return within(reach, there + zone::POSITION, trip.from());
}

// GAME 800D2C0C: the orders not here are done when the goals below them are
bool is_done(const Trip& trip) {
    const u32 WHOLE_REACH = 0;
    switch (trip.number()) {
    case 81: return mind::path_top(trip.of_mind) != -1;
    case 99: return is_off_its_pad(trip);
    case 104: return !(unit::body_flags(trip.buddy) & unit::IN_AIR);
    case 106: return has_come_to_crate(trip);
    case 107: case 108: return unit::vehicle(trip.buddy) == mind::vehicle(trip.of_mind);
    case 110: return can_hit(trip.c, trip.of_mind, WHOLE_REACH) == 1;
    case 113: return has_come_to_drop_zone(trip);
    default: return false;
    }
}

// ------------------------------------------------------------------ whether it can go there at all
// Not into scenery it could not hop onto
bool can_stand_on_path(const Trip& trip) {
    const s32 HIGHEST_HOP = 511; // above the middle of the thing
    const u32 place = path_next(trip.of_mind);
    if (!call(trip.c, routine::ON_THE_MAP, place)) return false;
    const u32 what = thing_at(trip.c, trip.buddy, place, kind_bit(KIND_SCENERY), mind::other_crate(trip.of_mind));
    if (!what) return true;
    if (kind_of(trip.c, what) != KIND_SCENERY) return false;
    const u32 its_body = what + thing::BODY;
    return top_of(its_body) - body::y(its_body) >= -HIGHEST_HOP;
}

bool friend_is_near_path(const Trip& trip) {
    const u32 NEAR = 512 * 512;
    const u32 whom = mind::friend_unit(trip.of_mind);
    if (!whom) return false;
    if (mind::path_top(trip.of_mind) == -1) return true;
    return within(NEAR, path_next(trip.of_mind), place_of(whom));
}

// Its enemy is there and in sight; one that is a unit or a vehicle and can't be seen is forgotten
bool has_enemy(const Trip& trip) {
    if (!trip.enemy) return false;
    const u32 kind = kind_of(trip.c, trip.enemy);
    if (kind != KIND_UNIT && kind != KIND_VEHICLE) return POSSIBLE;
    if (!method(trip.c, trip.enemy, thing::routines.offset, thing::HIDDEN_FROM, trip.buddy)) return POSSIBLE;
    enemy_forget(trip.c, trip.of_mind);
    return false;
}

// GAME 800D2E28
bool is_possible(const Trip& trip) {
    const u32 whom = mind::friend_unit(trip.of_mind);
    const u32 its_vehicle = mind::vehicle(trip.of_mind);
    switch (trip.number()) {
    case 59: return mind::item(trip.of_mind) != 0;
    case 81: return trip.enemy != 0;
    case 97: case 98: return can_stand_on_path(trip);
    case 102: return friend_is_near_path(trip);
    case 103: case 110: case 111: case 112: case 655: case 656: return has_enemy(trip);
    case 106: return call(trip.c, routine::ON_THE_MAP, path_next(trip.of_mind)) && mind::crate(trip.of_mind);
    case 107: case 130: return its_vehicle != 0;
    case 108: return its_vehicle && vehicle_type::seats(vehicle::type(its_vehicle)) >= 2;
    case 114: return base_of(trip.buddy) != 0;
    case 115: return trip.enemy && sort_of(trip.c, trip.enemy) == thing::UNIT && base_of(trip.enemy);
    case 116: return whom && base_of(whom);
    case 117: return trip.enemy && kind_of(trip.c, trip.enemy) == KIND_UNIT && pad_of(trip.enemy);
    case 118: return whom && pad_of(whom);
    case 404: case 405: case 407: return unit::route(trip.buddy) != 0;
    case 419: return mind::thing_244(trip.of_mind) != 0;
    case 420: return mind::thing_248(trip.of_mind) != 0;
    default: return POSSIBLE;
    }
}

// ------------------------------------------------------------------ made and ended
u32 construct(u32 memory, u32 methods) {
    const u32 made = memory + POINTER_BYTES;
    mem_write32(memory, made);
    goal_construct(made);
    goal::routines.set(made, methods);
    return made;
}

// How many thoughts it is given: what the way takes at its pace, straight there
s16 time_for_path(CPU* c, u32 of_mind, u32 least) {
    const u32 buddy = mind::unit(of_mind), to = path_next(of_mind), from = place_of(buddy);
    const Flat way = way_between(flat_at(from), flat_at(to));
    const s32 up = (s16)map_sub16((u32)position::y(to), (u32)position::y(from));
    const u32 length = call(c, routine::SQUARE_ROOT, (u32)dot(way, way) + (u32)product(up, up));
    return (s16)(length / (call(c, routine::PACE_OF, buddy) + 1) + least);
}

} // namespace

// GAME 800D2014 with 800D2124
void go_make(CPU* c, u32 memory, u32 order, u32 of_mind) {
    const u32 WAIT_TO_LAND = 104; // an order
    const s16 TIME_TO_LAND = 20;
    (void)c;
    const u32 made = construct(memory, METHODS);
    goal_begin(made, order, of_mind);
    if (order == WAIT_TO_LAND) goal::time.set(made, TIME_TO_LAND);
}

// GAME 800D490C and 800D7968: a goal that puts a place on its mind's path, and has the time to get there
u32 make_with_place(CPU* c, u32 memory, u32 methods, u32 order, u32 of_mind, u32 place, u32 least_time) {
    const u32 made = construct(memory, methods);
    path_add(of_mind, place);
    goal_begin(made, order, of_mind);
    goal::time.set(made, time_for_path(c, of_mind, least_time));
    return made;
}

// GAME 800D4708
void go_make_to_place(CPU* c, u32 memory, u32 order, u32 of_mind, u32 place) {
    const u32 LEAST_TIME = 30;
    make_with_place(c, memory, METHODS_WITH_PLACE, order, of_mind, place, LEAST_TIME);
}

// Each member steps off to another side of it
void go_beside_pad(CPU* c, u32 of_goal, u32 buddy) {
    const s32 FROM_ITS_SQUARE = 768;
    const StackRoom room(c, 2 * position::SIZE);
    const u32 square = room.address(), beside = square + position::SIZE;
    const u32 number = call(c, routine::NUMBER_IN_TEAM, unit::team(buddy), buddy);
    pad_square_middle(c, square, buddy, number);
    stand_beside(c, of_goal, beside, {buddy, square, FROM_ITS_SQUARE, NO_THING, NO_SIZE});
    make_on_the_way(c, of_goal, ORDER_AS_IT_IS, beside);
}

} // namespace ai

// ------------------------------------------------------------------ in the game's place (recomp/ai.inc)
// The game gives them the address where the goal's address is.
using namespace ai;

u32 ai_go_make(CPU* c) {
    const u32 memory = c->r[4];
    const u32 order = c->r[6];
    const u32 of_mind = c->r[7];
    go_make(c, memory, order, of_mind);
    return memory;
}

u32 ai_go_make_to_place(CPU* c) {
    const u32 memory = c->r[4];
    const u32 order = c->r[6];
    const u32 of_mind = c->r[7];
    const u32 place = argument_on_stack(c, 4);
    go_make_to_place(c, memory, order, of_mind, place);
    return memory;
}

// GAME 800D1F14 and 800D45E8
void ai_go_destroy(CPU* c) {
    const u32 of_goal = mem_read32(c->r[4]);
    const u32 how = c->r[5];
    goal_destroy(c, of_goal, how);
}

u32 ai_go_begin_to_act(CPU* c) { return begin({c, mem_read32(c->r[4])}); }

u32 ai_go_act(CPU* c) {
    act({c, mem_read32(c->r[4])});
    return true;
}

u32 ai_go_is_done(CPU* c) { return is_done({c, mem_read32(c->r[4])}); }
u32 ai_go_is_possible(CPU* c) { return is_possible({c, mem_read32(c->r[4])}); }

// GAME 800D48C4: over, and its place is off the path
u32 ai_go_finish(CPU* c) {
    const u32 of_goal = mem_read32(c->r[4]);
    const u32 well = c->r[5];
    const StackRoom place(c, position::SIZE);
    path_take(goal::mind(of_goal), place.address());
    return goal_finish(c, of_goal, well);
}
