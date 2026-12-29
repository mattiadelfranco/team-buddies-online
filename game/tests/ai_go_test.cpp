// ai_go_test.cpp - test harness: the cases on which the routines of ai_go.cpp and ai_way.cpp are compared with the game's
// own (routine_test.h).
#include "game/battle/ai/ai_routines.h"
#include "ai_test.h"
#include <algorithm>

namespace {
using namespace ai_test;

constexpr s32 A_FEW_SQUARES = 3000, ACROSS_THE_MAP = 12000;
constexpr u32 ORDER_COUNT = 700;

// The numbers of the orders these goals do something of their own for, and two for which they don't
const std::vector<u32> k_numbers = {1,   59,  81,  97,  98,  99,  100, 101, 102, 103, 104, 106, 107, 108, 110, 111,
                                    112, 113, 114, 115, 116, 117, 118, 125, 130, 134, 404, 405, 406, 407, 419, 420,
                                    457, 611, 628, 629, 630, 655, 656, 105, 700};

// A goal of this sort, with an order of this number, if there is a goal at all
u32 goal_to_go_somewhere(RoutineCase& test, u32 number) {
    const u32 one = goal_behind_a_word(test);
    if (test.skipped()) return 0;
    set(test, goal::order, one, test.pick(k_numbers));
    if (goal::order_row(one)) set(test, order_row::number, goal::order_row(one), number);
    return one;
}
u32 goal_to_go_somewhere(RoutineCase& test) { return goal_to_go_somewhere(test, test.pick(k_numbers)); }

// Everything the orders may be about, each now and then not there, unless what is_possible makes sure of has to be
void any_aims(RoutineCase& test, u32 of_mind, bool all_there) {
    const std::vector<u32> units = units_in_battle(), vehicles = vehicles_in_battle(), crates = crates_in_battle();
    const std::vector<u32> routes = routes_in_battle();
    const u32 buddy = mind::unit(of_mind);
    const u32 its_vehicle = all_there && !vehicles.empty() ? test.pick(vehicles) : one_or_none(test, vehicles);
    const bool a_unit = all_there || test.chance(70) || vehicles.empty();
    u32 enemy = all_there ? test.pick(units) : one_or_none(test, a_unit ? units : vehicles);
    if (test.chance(20)) enemy = something_there(test);
    const std::vector<u32> buildings = base_things_in_battle();
    const bool at_a_building = !buildings.empty() && test.chance(20);   // near it with a short weapon is still inside it
    if (at_a_building) enemy = test.pick(buildings);
    set(test, mind::enemy, of_mind, enemy);
    const u32 LONG_UNSEEN = 200;
    if (std::find(units.begin(), units.end(), enemy) != units.end() && test.chance(30)) set(test, unit::unseen_steps, enemy, LONG_UNSEEN);
    const u32 SHORT = at_a_building ? 100 : 600;
    const u32 in_hand = unit::in_hand(buddy);
    if (in_hand && (at_a_building || test.chance(30))) set(test, weapon_type::reach, weapon::type(in_hand), test.random(SHORT));
    const u32 black_crate = test.chance(70) ? any_special_crate(test) : 0;
    if (black_crate) {
        const s32 AROUND = 5000;
        set(test, position::x, black_crate + thing::POSITION, (u32)(unit::x(buddy) + test.random_between(-AROUND, AROUND)));
        set(test, position::z, black_crate + thing::POSITION, (u32)(unit::z(buddy) + test.random_between(-AROUND, AROUND)));
    }
    set(test, mind::friend_unit, of_mind, all_there ? test.pick(units) : one_or_none(test, units));
    set(test, mind::vehicle, of_mind, its_vehicle);
    set(test, mind::crate, of_mind, one_or_none(test, crates));
    set(test, mind::other_crate, of_mind, one_or_none(test, crates));
    set(test, mind::item, of_mind, one_or_none(test, crates)); // any thing with a place will do
    set(test, mind::thing_244, of_mind, one_or_none(test, units));
    set(test, mind::thing_248, of_mind, one_or_none(test, units));
    set(test, unit::vehicle, buddy, test.chance(30) ? its_vehicle : 0);
    if (!routes.empty()) {
        const u32 its_round = test.pick(routes);
        set(test, unit::route, buddy, its_round);
        set(test, unit::route_place, buddy, test.random(route::count(its_round)));
        set(test, unit::route_way, buddy, test.chance(50) ? 1 : (u32)-1);
    }
}

// A unit that got stuck looks for its way on a grid (ai_detour.cpp)
void now_and_then_stuck(RoutineCase& test, u32 buddy) {
    const u32 PLACES = 96, PLACE_SIZE = 32, LEFT_TO_LOOK_FOR = 4, SOME = 5;
    if (!test.chance(25)) return;
    for (u32 i = 0; i < PLACES; i++) {
        const u32 place = AI_STUCK + i * PLACE_SIZE;
        if (mem_read32(place) && mem_read32(place) != buddy) continue;
        test.set32(place, buddy);
        test.set32(place + LEFT_TO_LOOK_FOR, SOME);
        return;
    }
}

// The mind's path leads to a place near something
void any_path(RoutineCase& test, u32 of_goal) {
    const u32 of_mind = goal::mind(of_goal);
    const s32 around = test.pick({100, 300, A_FEW_SQUARES});
    any_place(test, of_goal, around);
    const u32 on_path = of_mind + mind::PATH + position::SIZE * (u32)(mind::path_top(of_mind) > 0 ? mind::path_top(of_mind) : 0);
    const u32 near = something_there(test) + thing::POSITION;
    set(test, position::x, on_path, (u32)(position::x(near) + test.random_between(-around, around)));
    set(test, position::y, on_path, (u32)position::y(near));
    set(test, position::z, on_path, (u32)(position::z(near) + test.random_between(-around, around)));
}

void prepare_to_go(RoutineCase& test, u32 number, bool all_there) {
    const u32 one = goal_to_go_somewhere(test, number);
    if (test.skipped()) return;
    const u32 of_mind = goal::mind(one);
    any_aims(test, of_mind, all_there);
    any_path(test, one);
    now_and_then_stuck(test, mind::unit(of_mind));
}

void goal_to_go(RoutineCase& test) { prepare_to_go(test, test.pick(k_numbers), false); }

// ... that begins: what is_possible makes sure of is there
void goal_that_begins(RoutineCase& test) {
    const u32 number = test.pick(k_numbers);
    const bool wants_round = number == 404 || number == 405 || number == 407;
    const bool wants_vehicle = number == 107 || number == 108 || number == 130;
    if (wants_round && routes_in_battle().empty()) return test.skip();
    if (wants_vehicle && vehicles_in_battle().empty()) return test.skip();
    prepare_to_go(test, number, true);
}

void goal_and_well(RoutineCase& test) {
    goal_to_go(test);
    test.argument(1, test.random(2));
}

void goal_to_let_go(RoutineCase& test) {
    const u32 ALL_OF_IT = 2;
    goal_to_go_somewhere(test);
    test.argument(1, ALL_OF_IT | test.random(2));
}

// memory, that it is all of it, an order, a mind, and for one of the two a place
void memory_order_and_mind(RoutineCase& test) {
    const u32 IN_ONE_GO = 1;
    const u32 one = goal_to_go_somewhere(test);
    if (test.skipped()) return;
    const u32 of_mind = goal::mind(one);
    test.argument(0, one - 4);
    test.argument(1, IN_ONE_GO);
    test.argument(2, test.pick(k_numbers) % ORDER_COUNT);
    test.argument(3, of_mind);
    test.argument(4, any_place(test, one, A_FEW_SQUARES));
}

// ------------------------------------------------------------------ the way
// The unit on one side of some scenery, or in it, and the place on the other
void with_scenery_between(RoutineCase& test, u32 buddy, u32 place) {
    const std::vector<u32> scenery = some_scenery(test);
    if (scenery.empty()) return;
    const u32 between = test.pick(scenery);
    const std::vector<u32> routes = routes_in_battle();
    if (test.chance(50)) set(test, thing::outline, between, routes.empty() ? 0 : test.pick(routes));
    const u32 middle = between + thing::POSITION, here = buddy + unit::POSITION;
    const s32 FARTHEST = 2500;
    const s32 across = test.random_between(-FARTHEST, FARTHEST), along = test.random_between(-FARTHEST, FARTHEST);
    const s32 part = test.pick({1, 2, 20});
    set(test, position::x, here, (u32)(position::x(middle) - across / part));
    set(test, position::y, here, (u32)position::y(middle));
    set(test, position::z, here, (u32)(position::z(middle) - along / part));
    set(test, position::x, place, (u32)(position::x(middle) + across));
    set(test, position::z, place, (u32)(position::z(middle) + along));
}

// a goal, its unit, from where, to where
u32 goal_unit_and_two_places(RoutineCase& test) {
    const u32 one = goal_to_go_somewhere(test);
    if (test.skipped()) return 0;
    const u32 buddy = mind::unit(goal::mind(one));
    now_and_then_stuck(test, buddy);
    test.argument(1, buddy);
    test.argument(2, (test.chance(70) ? buddy : something_there(test)) + thing::POSITION);
    test.argument(3, any_place(test, one, test.pick({300, A_FEW_SQUARES, ACROSS_THE_MAP})));
    if (test.chance(40)) with_scenery_between(test, buddy, goal::mind(one) + mind::POINT);
    return one;
}

void goal_and_two_places(RoutineCase& test) { goal_unit_and_two_places(test); }

// a goal, its unit, from where, the two sides of something, where to write the better one
void goal_and_two_sides(RoutineCase& test) {
    const u32 one = goal_unit_and_two_places(test);
    if (test.skipped()) return;
    const u32 right = goal::mind(one) + mind::PATH + position::SIZE, chosen = right + position::SIZE;
    const u32 near = something_there(test) + thing::POSITION;
    set(test, position::x, right, position::x(near) + (u32)test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES));
    set(test, position::y, right, (u32)position::y(near));
    set(test, position::z, right, position::z(near) + (u32)test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES));
    test.argument(4, right);
    test.argument(5, chosen);
}

// a goal, a thing, where to write its two sides, from where, the direction
void goal_thing_and_direction(RoutineCase& test) {
    const s32 ONE = 4096;
    const u32 one = goal_to_go_somewhere(test);
    if (test.skipped()) return;
    const u32 what = something_there(test);
    const u32 left = goal::mind(one) + mind::PATH, right = left + position::SIZE, direction = right + position::SIZE;
    const u32 its_shape = what + thing::BODY + body::shape.offset;
    if (test.chance(60)) test.set32(its_shape, test.pick({body::BALL, body::PILLAR, body::BOX, 2u, body::NONE, ~0u}));
    set(test, position::x, direction, (u32)test.random_between(-ONE, ONE));
    set(test, position::z, direction, (u32)test.random_between(-ONE, ONE));
    test.argument(1, what);
    test.argument(2, left);
    test.argument(3, right);
    test.argument(4, mind::unit(goal::mind(one)) + unit::POSITION);
    test.argument(5, direction);
}

void a_goal(RoutineCase& test) { goal_to_go_somewhere(test); }

const RoutineTests tests("ai", {
    {"go_make", ra(0x800D2014u), ai_go_make, ANSWERS, memory_order_and_mind},
    {"go_make_to_place", ra(0x800D4708u), ai_go_make_to_place, ANSWERS, memory_order_and_mind},
    {"go_destroy", ra(0x800D1F14u), ai_go_destroy, NO_ANSWER, goal_to_let_go},
    {"go_destroy_with_place", ra(0x800D45E8u), ai_go_destroy, NO_ANSWER, goal_to_let_go},
    {"go_begin_to_act", ra(0x800D2170u), ai_go_begin_to_act, ANSWERS, goal_that_begins},
    {"go_act", ra(0x800D2B4Cu), ai_go_act, ANSWERS, goal_that_begins},
    {"go_is_done", ra(0x800D2C0Cu), ai_go_is_done, ANSWERS, goal_to_go},
    {"go_is_possible", ra(0x800D2E28u), ai_go_is_possible, ANSWERS, goal_to_go},
    {"go_finish", ra(0x800D48C4u), ai_go_finish, ANSWERS, goal_and_well},
    {"way_find", ra(0x800D3624u), ai_way_find, ANSWERS, goal_and_two_places},
    {"way_go_straight", ra(0x800D3B24u), ai_way_go_straight, ANSWERS, goal_and_two_places},
    {"way_free_side", ra(0x800D4018u), ai_way_free_side, ANSWERS, goal_and_two_sides},
    {"way_two_sides", ra(0x800D427Cu), ai_way_two_sides, ANSWERS, goal_thing_and_direction},
    {"way_order_beside", ra(0x800D3484u), ai_way_order_beside, ANSWERS, a_goal},
    {"way_order_along", ra(0x800D354Cu), ai_way_order_along, ANSWERS, a_goal},
});

}  // namespace
