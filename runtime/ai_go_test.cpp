// ai_go_test.cpp - test harness: the cases on which the routines of ai_go.cpp and ai_way.cpp are compared with the game's
// own (routine_test.h).
#include "ai_test.h"

namespace {
using namespace ai_test;

constexpr s32 A_FEW_SQUARES = 3000, ACROSS_THE_MAP = 12000;
constexpr u32 ORDER_COUNT = 700;

// The numbers of the orders these goals do something of their own for, and two for which they don't
const std::vector<u32> k_numbers = {1,   59,  81,  97,  98,  99,  100, 101, 102, 103, 104, 106, 107, 108, 110, 111,
                                    112, 113, 114, 115, 116, 117, 118, 125, 130, 134, 404, 405, 406, 407, 419, 420,
                                    457, 611, 628, 629, 630, 655, 656, 105, 700};

// A goal of this sort is behind a word with its address. That is made for any goal here, in the free end of its memory:
// where such a word is there already it is the same one.
u32 goal_behind_a_word(RoutineCase& test) {
    const u32 FREE_END = 40;
    const u32 one = any_goal(test);
    if (test.skipped()) return 0;
    test.set32(one + FREE_END, one);
    test.argument(0, one + FREE_END);
    set(test, goal::order, one, test.pick(k_numbers));
    if (goal::order_row(one)) set(test, order_row::number, goal::order_row(one), test.pick(k_numbers));
    return one;
}

// Everything the orders may be about, each now and then not there
void any_aims(RoutineCase& test, u32 of_mind) {
    const std::vector<u32> units = units_in_battle(), vehicles = vehicles_in_battle(), crates = crates_in_battle();
    const std::vector<u32> routes = routes_in_battle();
    const u32 buddy = mind::unit(of_mind);
    const u32 its_vehicle = one_or_none(test, vehicles);
    set(test, mind::enemy, of_mind, one_or_none(test, test.chance(70) || vehicles.empty() ? units : vehicles));
    set(test, mind::friend_unit, of_mind, one_or_none(test, units));
    set(test, mind::vehicle, of_mind, its_vehicle);
    set(test, mind::crate, of_mind, one_or_none(test, crates));
    set(test, mind::other_crate, of_mind, one_or_none(test, crates));
    set(test, mind::item, of_mind, one_or_none(test, crates)); // any thing with a place will do
    set(test, mind::thing_244, of_mind, one_or_none(test, units));
    set(test, mind::thing_248, of_mind, one_or_none(test, units));
    set(test, unit::vehicle, buddy, test.chance(30) ? its_vehicle : 0);
    if (!routes.empty()) {
        const u32 its_round = test.pick(routes);
        const Field<u16> round_at{unit::round_by.offset - 2};
        set(test, unit::round, buddy, its_round);
        set(test, round_at, buddy, test.random(route::count(its_round)));
        set(test, unit::round_by, buddy, test.chance(50) ? 1 : (u32)-1);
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

u32 number_of(u32 of_goal) { return goal::order_row(of_goal) ? order_row::number(goal::order_row(of_goal)) : 0; }

// The mind's path leads to a place near something
void any_path(RoutineCase& test, u32 of_goal) {
    const u32 of_mind = goal::mind(of_goal);
    const u32 near = any_place(test, of_goal, test.pick({300, A_FEW_SQUARES}));
    const u32 on_path = of_mind + mind::PATH + position::SIZE * (u32)(mind::path_top(of_mind) > 0 ? mind::path_top(of_mind) : 0);
    test.set32(on_path, position::first_half(near));
    test.set32(on_path + 4, position::second_half(near));
}

void goal_to_go(RoutineCase& test) {
    const u32 one = goal_behind_a_word(test);
    if (test.skipped()) return;
    const u32 of_mind = goal::mind(one);
    any_aims(test, of_mind);
    any_path(test, one);
    now_and_then_stuck(test, mind::unit(of_mind));
}

// ... that begins: what is_possible makes sure of is there
void goal_that_begins(RoutineCase& test) {
    goal_to_go(test);
    if (test.skipped()) return;
    const u32 one = mem_read32(g_cpu.r[4]), of_mind = goal::mind(one), number = number_of(one);
    const bool wants_round = number == 404 || number == 405 || number == 407;
    if (wants_round && routes_in_battle().empty()) return test.skip();
    if (!mind::enemy(of_mind) || number == 115 || number == 117) set(test, mind::enemy, of_mind, test.pick(units_in_battle()));
    if (!mind::friend_unit(of_mind)) set(test, mind::friend_unit, of_mind, test.pick(units_in_battle()));
    if ((number == 107 || number == 108 || number == 130) && !mind::vehicle(of_mind)) test.skip();
}

void goal_and_well(RoutineCase& test) {
    goal_to_go(test);
    test.argument(1, test.random(2));
}

void goal_to_let_go(RoutineCase& test) {
    const u32 ALL_OF_IT = 2;
    goal_behind_a_word(test);
    test.argument(1, ALL_OF_IT | test.random(2));
}

// memory, that it is all of it, an order, a mind, and for one of the two a place
void memory_order_and_mind(RoutineCase& test) {
    const u32 IN_ONE_GO = 1;
    const u32 one = goal_behind_a_word(test);
    if (test.skipped()) return;
    const u32 of_mind = goal::mind(one);
    test.argument(0, one - 4);
    test.argument(1, IN_ONE_GO);
    test.argument(2, test.pick(k_numbers) % ORDER_COUNT);
    test.argument(3, of_mind);
    test.argument(4, any_place(test, one, A_FEW_SQUARES));
}

// ------------------------------------------------------------------ the way
// a goal, its unit, from where, to where
u32 goal_unit_and_two_places(RoutineCase& test) {
    const u32 one = goal_behind_a_word(test);
    if (test.skipped()) return 0;
    const u32 buddy = mind::unit(goal::mind(one));
    now_and_then_stuck(test, buddy);
    test.argument(1, buddy);
    test.argument(2, (test.chance(70) ? buddy : test.pick(things_in_battle())) + thing::POSITION);
    test.argument(3, any_place(test, one, test.pick({300, A_FEW_SQUARES, ACROSS_THE_MAP})));
    return one;
}

void goal_and_two_places(RoutineCase& test) { goal_unit_and_two_places(test); }

// a goal, its unit, from where, the two sides of something, where to write the better one
void goal_and_two_sides(RoutineCase& test) {
    const u32 one = goal_unit_and_two_places(test);
    if (test.skipped()) return;
    const u32 right = goal::mind(one) + mind::PATH + position::SIZE, chosen = right + position::SIZE;
    const u32 near = test.pick(things_in_battle()) + thing::POSITION;
    set(test, position::x, right, position::x(near) + (u32)test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES));
    set(test, position::y, right, (u32)position::y(near));
    set(test, position::z, right, position::z(near) + (u32)test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES));
    test.argument(4, right);
    test.argument(5, chosen);
}

// a goal, a thing, where to write its two sides, from where, the direction
void goal_thing_and_direction(RoutineCase& test) {
    const s32 ONE = 4096;
    const u32 one = goal_behind_a_word(test);
    if (test.skipped()) return;
    const u32 what = test.pick(things_in_battle());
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

void a_goal(RoutineCase& test) { goal_behind_a_word(test); }

const RoutineTests tests(OURS_AI, {
    {"go_make", ra(0x800D2014u), ANSWERS, memory_order_and_mind},
    {"go_make_to_place", ra(0x800D4708u), ANSWERS, memory_order_and_mind},
    {"go_destroy", ra(0x800D1F14u), NO_ANSWER, goal_to_let_go},
    {"go_destroy_with_place", ra(0x800D45E8u), NO_ANSWER, goal_to_let_go},
    {"go_begin_to_act", ra(0x800D2170u), ANSWERS, goal_that_begins},
    {"go_act", ra(0x800D2B4Cu), ANSWERS, goal_that_begins},
    {"go_is_done", ra(0x800D2C0Cu), ANSWERS, goal_to_go},
    {"go_is_possible", ra(0x800D2E28u), ANSWERS, goal_to_go},
    {"go_finish", ra(0x800D48C4u), ANSWERS, goal_and_well},
    {"way_find", ra(0x800D3624u), ANSWERS, goal_and_two_places},
    {"way_go_straight", ra(0x800D3B24u), ANSWERS, goal_and_two_places},
    {"way_free_side", ra(0x800D4018u), ANSWERS, goal_and_two_sides},
    {"way_two_sides", ra(0x800D427Cu), ANSWERS, goal_thing_and_direction},
    {"way_order_beside", ra(0x800D3484u), ANSWERS, a_goal},
    {"way_order_along", ra(0x800D354Cu), ANSWERS, a_goal},
});

}  // namespace
