// ai_ways_test.cpp - test harness: the cases on which the routines of ai_aim.cpp and ai_route.cpp are compared with the
// game's own (routine_test.h).
#include "game/battle/ai/ai_routines.h"
#include "ai_test.h"
#include <algorithm>

namespace {
using namespace ai_test;

constexpr u32 SENSES = ra(0x8010E65Cu), ENEMY_CAN_BE_HIT = ra(0x800CB378u);   // -> the senses; the question of one

void place_near(RoutineCase& test, u32 to_write, u32 near, s32 around) {
    set(test, position::x, to_write, position::x(near) + (u32)test.random_between(-around, around));
    set(test, position::y, to_write, position::y(near) + (u32)test.random_between(-around, around) / 4);
    set(test, position::z, to_write, position::z(near) + (u32)test.random_between(-around, around));
}

// ------------------------------------------------------------------ aiming
// A thing here and an enemy there, with this place halfway
void on_both_sides(RoutineCase& test, u32 here, u32 enemy, u32 middle) {
    const s32 FARTHEST = 1500;
    const s32 across = test.random_between(-FARTHEST, FARTHEST), along = test.random_between(-FARTHEST, FARTHEST);
    set(test, position::x, here, (u32)(position::x(middle) - across));
    set(test, position::y, here, (u32)position::y(middle));
    set(test, position::z, here, (u32)(position::z(middle) - along));
    for (const u32 there : {enemy + thing::POSITION, enemy + thing::BODY + body::POSITION}) {
        set(test, position::x, there, (u32)(position::x(middle) + across));
        set(test, position::y, there, (u32)position::y(middle));
        set(test, position::z, there, (u32)(position::z(middle) + along));
    }
}

// A mind and its enemy, not far from one another, both with anything or nothing in their hands
u32 mind_with_an_enemy(RoutineCase& test) {
    const std::vector<u32> units = units_in_battle(), vehicles = vehicles_in_battle();
    if (units.empty()) {
        test.skip();
        return 0;
    }
    const u32 buddy = test.pick(units), of_mind = buddy + unit::MIND;
    u32 enemy = one_or_none(test, test.chance(75) || vehicles.empty() ? units : vehicles);
    if (test.chance(20)) enemy = something_there(test);
    const u32 its_vehicle = test.chance(30) ? one_or_none(test, vehicles) : 0;
    const u32 weapon_of_vehicle = test.chance(70) ? unit::in_hand(test.pick(units)) : 0;
    test.argument(0, of_mind);
    set(test, mind::enemy, of_mind, enemy);
    set(test, unit::vehicle, buddy, its_vehicle);
    const u32 held = test.chance(70) ? unit::in_hand(test.pick(units)) : 0;
    set(test, unit::in_hand, buddy, held);
    if (held) any_distances_of_weapon(test, held);
    set(test, unit::carries, buddy, test.chance(30) ? test.pick(units) : 0);
    set(test, unit::touched, buddy, test.chance(30) ? enemy : 0);
    set(test, unit::body_flags, buddy, unit::body_flags(buddy) ^ (test.chance(50) ? unit::IN_AIR : 0));
    set(test, unit::speed_y, buddy, (u32)test.random_between(-2, 2));
    set(test, unit::buttons_held, buddy, test.random(65536));
    if (its_vehicle) {
        const u32 STEERED_VEHICLE = 80;
        set(test, vehicle::number, its_vehicle, test.chance(50) ? STEERED_VEHICLE : 0);
        set(test, vehicle::weapon_manned, its_vehicle, weapon_of_vehicle);
        set(test, vehicle::weapon, its_vehicle, weapon_of_vehicle);
    }
    if (enemy) {
        const s32 AROUND = test.pick({300, 3000, 20000});
        place_near(test, enemy + thing::BODY + body::POSITION, buddy + unit::POSITION, AROUND);
        place_near(test, enemy + thing::POSITION, buddy + unit::POSITION, AROUND);
        if (std::find(vehicles.begin(), vehicles.end(), enemy) != vehicles.end()) set(test, vehicle::weapon_manned, enemy, test.chance(50) ? unit::in_hand(test.pick(units)) : 0);
    }
    if (test.chance(20)) make_ghost(test, std::find(units.begin(), units.end(), enemy) != units.end() ? enemy : buddy);
    const u32 own_pad = team::pad(unit::team(buddy)), own_base = own_pad ? pad::base_thing(own_pad) : 0;
    if (own_base && enemy && test.chance(20)) on_both_sides(test, buddy + unit::POSITION, enemy, own_base + thing::POSITION);
    return of_mind;
}

void mind_and_part_of_reach(RoutineCase& test) {
    if (!mind_with_an_enemy(test)) return;
    test.argument(1, test.chance(50) ? 0 : test.random(20));
}

void mind_unit_and_thing(RoutineCase& test) {
    const u32 of_mind = mind_with_an_enemy(test);
    if (!of_mind) return;
    test.argument(1, mind::unit(of_mind));
    test.argument(2, test.chance(30) ? 0 : unit::touched(mind::unit(of_mind)));
}

void mind_to_choose(RoutineCase& test) { mind_with_an_enemy(test); }

void mind_that_fires(RoutineCase& test) {
    const u32 of_mind = mind_with_an_enemy(test);
    if (!of_mind) return;
    const u32 way = test.pick({mind::STANDS, mind::STRAFES, mind::JUMPS, mind::STEERS, mind::CARRIES, 3u, 17u});
    const u32 flags = test.pick({0u, mind::TO_LOW_X, mind::TO_HIGH_X, mind::FIRED_IN_THIS_JUMP});
    set(test, mind::firing, of_mind, way | flags);
    set(test, mind::strafe_left, of_mind, test.random(3));
    set(test, mind::strafe_full, of_mind, test.random(30));
    const u32 some_weapon = unit::in_hand(test.pick(units_in_battle()));
    if (const u32 its_vehicle = unit::vehicle(mind::unit(of_mind))) set(test, vehicle::third_weapon, its_vehicle, test.chance(80) ? some_weapon : 0);
    if (some_weapon) set(test, weapon::held_unit, some_weapon, test.random(2));
}

// A vote in which every way out asks whether it can hit its enemy: what the vote leaves in s3 decides some of them
void mind_that_votes_on_aim(RoutineCase& test) {
    const u32 of_mind = mind_with_an_enemy(test);
    if (!of_mind) return;
    const u32 state = mind::state_row(of_mind), SECOND = 4, HIGHEST = 100;
    set(test, mind::vote, of_mind, test.random(HIGHEST));
    for (u32 way = 0; way < mind_state::ways(state); way++) {
        const u32 row = mem_read32(SENSES) + sense::SIZE * ai::half_at(mind_state::senses(state), way);
        if (sense::point_count(row) < 2) continue;
        set(test, sense::routine, row, ENEMY_CAN_BE_HIT);
        set(test, sense::most, row, HIGHEST);
        test.set32(sense::answers(row), 0);
        test.set32(sense::answers(row) + SECOND, 1);
        test.set32(sense::points(row), test.random(HIGHEST));
        test.set32(sense::points(row) + SECOND, test.random(HIGHEST));
    }
}

// ------------------------------------------------------------------ routes
// One with points, in a0
u32 any_route(RoutineCase& test) {
    const std::vector<u32> routes = routes_in_battle();
    if (routes.empty() || units_in_battle().empty()) {
        test.skip();
        return 0;
    }
    const u32 of_route = test.pick(routes);
    test.argument(0, of_route);
    set(test, route::kind, of_route, test.random(4));
    return of_route;
}

// the path of one of the minds is where these cases build what is not in every battle
u32 place_to_build(RoutineCase& test) { return test.pick(units_in_battle()) + unit::MIND + mind::PATH; }

void route_number_and_by(RoutineCase& test) {
    const u32 of_route = any_route(test);
    if (!of_route) return;
    const u32 number_at = place_to_build(test), by_at = number_at + 2;
    test.argument(1, number_at);
    test.argument(2, by_at);
    test.set16(number_at, test.random(route::count(of_route)));
    test.set16(by_at, (u32)test.random_between(-2, 2));
}

void route_and_two_numbers(RoutineCase& test) {
    const u32 of_route = any_route(test);
    if (!of_route) return;
    test.argument(1, test.random(route::count(of_route) + 1));
    test.argument(2, test.random(route::count(of_route) + 1));
}

void route_number_and_place_to_write(RoutineCase& test) {
    const u32 LAST = 0xFFFF;
    const u32 of_route = any_route(test);
    if (!of_route) return;
    test.argument(1, test.chance(20) ? LAST : test.random(route::count(of_route) + 2));
    test.argument(2, place_to_build(test));
}

// An end of the ground, with its two corners behind it
u32 any_ground_end(RoutineCase& test, u32 of_route) {
    const u32 along = place_to_build(test);
    const u32 corners = along + 32;
    set(test, ground_end::from, along, corners);
    set(test, ground_end::to, along, corners + 4);
    set(test, ground_end::from_side, along, test.random(512));
    set(test, ground_end::to_side, along, test.random(512));
    for (u32 i = 0; i < 2; i++)
        test.set16(corners + 4 * i + 2, test.random(route::count(of_route)) | test.random(route::count(of_route)) << 8);
    test.set16(along + 20, test.random(route::count(of_route)) | test.random(route::count(of_route)) << 8);
    test.set16(along + 22, (u32)test.random_between(-2, 2) & 0xFF);
    return along;
}

void route_and_ground_end(RoutineCase& test) {
    const u32 of_route = any_route(test);
    if (of_route) test.argument(1, any_ground_end(test, of_route));
}

void near_and_away(RoutineCase& test) {
    const u32 NEAR = 0x10000, VERY_NEAR = 100;
    test.argument(4, test.pick({NEAR, VERY_NEAR, 0x7FFFFFFFu}));
    test.argument(5, test.pick({0u, 512u, 4096u}));
}

void route_places_and_thing(RoutineCase& test) {
    if (!any_route(test)) return;
    const std::vector<u32> units = units_in_battle(), vehicles = vehicles_in_battle();
    test.argument(1, test.pick(units) + unit::POSITION);
    test.argument(2, test.pick(units) + unit::POSITION);
    test.argument(3, test.pick(test.chance(50) || vehicles.empty() ? units : vehicles));
    near_and_away(test);
}

void route_places_and_ground_end(RoutineCase& test) {
    const u32 of_route = any_route(test);
    if (!of_route) return;
    test.argument(1, test.pick(units_in_battle()) + unit::POSITION);
    test.argument(2, test.pick(units_in_battle()) + unit::POSITION);
    test.argument(3, any_ground_end(test, of_route));
    near_and_away(test);
}

const RoutineTests tests("ai", {
    {"choose_firing", ra(0x800CDBE8u), ai_choose_firing, NO_ANSWER, mind_to_choose},
    {"press_to_fire", ra(0x800CDD3Cu), ai_press_to_fire, NO_ANSWER, mind_that_fires},
    {"hits_from", ra(0x800CDF00u), ai_hits_from, ANSWERS, mind_unit_and_thing},
    {"can_hit", ra(0x800CDF60u), ai_can_hit, ANSWERS, mind_and_part_of_reach},
    {"choose_by_aim", ra(0x800CCBE4u), ai_mind_choose, ANSWERS, mind_that_votes_on_aim},
    {"route_join_round", ra(0x800CE1ACu), ai_route_join_round, ANSWERS, route_places_and_thing},
    {"route_join_along", ra(0x800CE450u), ai_route_join_along, ANSWERS, route_places_and_ground_end},
    {"route_step_round", ra(0x800CE64Cu), ai_route_step_round, ANSWERS, route_number_and_by},
    {"route_follow", ra(0x800CE68Cu), ai_route_follow, ANSWERS, route_and_ground_end},
    {"route_shorter_way", ra(0x800CE7A0u), ai_route_shorter_way, ANSWERS, route_and_two_numbers},
    {"route_place_of_point", ra(0x800CE910u), ai_route_place_of_point, ANSWERS, route_number_and_place_to_write},
    {"route_next_of_round", ra(0x800CE9B0u), ai_route_next_of_round, ANSWERS, route_number_and_by},
});

}  // namespace
