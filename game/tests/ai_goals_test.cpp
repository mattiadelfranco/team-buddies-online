// ai_goals_test.cpp - test harness: the cases on which the routines of ai_goals.cpp, ai_goal_make.cpp and ai_walk.cpp are
// compared with the game's own (routine_test.h). Each takes a goal some mind of the battle has at that moment.
#include "game/battle/ai/ai_routines.h"
#include "ai_test.h"
#include <algorithm>
#include <iterator>

namespace {
using namespace ai_test;

constexpr u32 ORDERS = ra(0x80119ADCu), ORDER_COUNT = 700;   // -> the rows of the ACTION table
constexpr u32 THE_GROUND = 9;                                // among the kinds of things, what thing_at takes for the ground
constexpr s32 FULL_CIRCLE = 4096;

u32 kind_bit(u32 kind) { return 1u << kind; }

// ------------------------------------------------------------------ goals
void add_goals_below(std::vector<u32>& goals, u32 from) {
    for (u32 one = from; one; one = goal::older(one)) {
        goals.push_back(one);
        if (goal::child(one)) add_goals_below(goals, goal::child(one));
    }
}

std::vector<u32> goals_in_battle() {
    std::vector<u32> goals;
    for (const u32 buddy : units_in_battle())
        if (const u32 root = mind::root_goal(buddy + unit::MIND)) add_goals_below(goals, root);
    return goals;
}

// How its unit is, at random: what decides whether it gets free, walks or stands
void any_state_of_unit(RoutineCase& test, u32 of_mind) {
    const u32 LONGEST_STUCK = 60;
    const u32 buddy = mind::unit(of_mind);
    const std::vector<u32> crates = crates_in_battle();
    set(test, mind::stuck, of_mind, test.random(LONGEST_STUCK));
    set(test, mind::path_top, of_mind, (u32)test.random_between(-1, (s32)mind::PATH_PLACES - 1));
    set(test, mind::pad_square, of_mind, test.random(9));
    set(test, unit::touched, buddy, one_or_none(test, test.chance(50) ? crates : vehicles_in_battle()));
    set(test, unit::facing, buddy, test.chance(20) ? test.random(4) * FULL_CIRCLE / 4 : test.random(FULL_CIRCLE));
    if (test.chance(30)) set(test, unit::state_flags, buddy, unit::state_flags(buddy) ^ unit::SLIDING);
    if (test.chance(30)) set(test, unit::body_flags, buddy, unit::body_flags(buddy) ^ unit::IN_AIR);
}

} // namespace

// A goal, in a0. 0 when there is none.
u32 ai_test::any_goal(RoutineCase& test) {
    const std::vector<u32> goals = goals_in_battle();
    if (goals.empty()) {
        test.skip();
        return 0;
    }
    const u32 one = test.pick(goals);
    test.argument(0, one);
    any_state_of_unit(test, goal::mind(one));
    set(test, goal::time, one, (u32)test.random_between(-1, 6));
    for (const u32 other : goals) {
        const u32 flag = test.pick({goal::TO_START, goal::DONE});
        if (test.chance(20)) set(test, goal::flags, other, goal::flags(other) ^ flag);
    }
    return one;
}

namespace {

void a_goal(RoutineCase& test) { any_goal(test); }

// The game's own routines that look through a team's members, or through the teams against it: they do so where those were before
// the port moved the teams' records (team_table.h), and find something else than ours there. So they are not compared.
bool looks_where_teams_were(u32 act) {
    static const u32 ACTS[] = {
        ra(0x800D5954u),                                               // chooses a crate that no friend is after
        ra(0x800D98A8u), ra(0x800D9BD0u),                              // finds a free member, gives the team an order
        ra(0x800DECB8u), ra(0x800DED50u), ra(0x800DEDE8u),             // has the others take over what it is after:
        ra(0x800DEE80u), ra(0x800DEF18u), ra(0x800DEFB0u),             // enemy, crate, item, vehicle and two more
        ra(0x800DF3D8u), ra(0x800DF784u)};                             // finds a friend, an enemy
    return std::find(std::begin(ACTS), std::end(ACTS), act) != std::end(ACTS);
}

// One that is told to do a bit of its work
void a_goal_that_acts(RoutineCase& test) {
    const u32 ADDRESS = 4, ENTRY = 8, ACT = 2;              // in the table of its routines: a number, then the address
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    if (looks_where_teams_were(mem_read32(goal::routines(one) + ENTRY * ACT + ADDRESS))) test.skip();
}

// A goal whose order is made of others
void goal_of_parts(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    std::vector<u32> rows;
    for (u32 order = 0; order < ORDER_COUNT; order++) {
        const u32 row = mem_read32(ORDERS) + order_row::SIZE * order;
        if (order_row::part_count(row) != 0) rows.push_back(row);
    }
    set(test, goal::order_row, one, test.chance(10) ? 0 : test.pick(rows));
}

void goal_and_how(RoutineCase& test) {
    any_goal(test);
    test.argument(1, test.random(4));
}

void goal_and_well(RoutineCase& test) {
    any_goal(test);
    test.argument(1, test.random(2));
}

void goal_order_and_mind(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    test.argument(1, test.random(ORDER_COUNT));
    test.argument(2, goal::mind(one));
}

void goal_and_order(RoutineCase& test) {
    any_goal(test);
    test.argument(1, test.random(ORDER_COUNT));
}

// A goal that writes down when its order was carried out: one of the three that do
void goal_with_a_time(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped() || !goal::order_row(one)) return;
    set(test, order_row::number, goal::order_row(one), (u32)test.random_between(5, 9));
}

// An order whose sort is `sort`, if there is one
u32 order_of_sort(RoutineCase& test, std::initializer_list<u32> sorts) {
    const u32 sort = test.pick(sorts);
    std::vector<u32> orders;
    for (u32 order = 0; order < ORDER_COUNT; order++)
        if (order_row::sort(mem_read32(ORDERS) + order_row::SIZE * order) == sort) orders.push_back(order);
    return orders.empty() ? test.random(ORDER_COUNT) : test.pick(orders);
}

void goal_order_and_unit(RoutineCase& test) {
    any_goal(test);
    test.argument(1, order_of_sort(test, {7, 7, 7, 19}));
    test.argument(2, one_or_none(test, units_in_battle()));
}

// ------------------------------------------------------------------ places and things
} // namespace

std::vector<u32> ai_test::things_in_battle() {
    std::vector<u32> things = units_in_battle();
    for (const std::vector<u32>& more : {vehicles_in_battle(), crates_in_battle()}) things.insert(things.end(), more.begin(), more.end());
    return things;
}

u32 ai_test::something_there(RoutineCase& test) {
    const std::vector<u32> scenery = some_scenery(test);
    return test.pick(scenery.empty() || test.chance(75) ? things_in_battle() : scenery);
}

// Where the point of a mind is, moved to be near something of the battle, or on it
u32 ai_test::any_place(RoutineCase& test, u32 of_goal, s32 around) {
    const u32 near = something_there(test) + thing::POSITION;
    const u32 point = goal::mind(of_goal) + mind::POINT;
    set(test, position::x, point, position::x(near) + (u32)test.random_between(-around, around));
    set(test, position::y, point, (u32)position::y(near));
    set(test, position::z, point, position::z(near) + (u32)test.random_between(-around, around));
    return point;
}

namespace {

constexpr s32 A_FEW_SQUARES = 3000;

u32 any_radius_squared(RoutineCase& test) {
    const u32 radius = test.random(4000);
    return radius * radius;
}

// a goal, then its unit
u32 goal_and_its_unit(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (!test.skipped()) test.argument(1, mind::unit(goal::mind(one)));
    return one;
}

void a_goal_and_its_unit(RoutineCase& test) { goal_and_its_unit(test); }

void goal_unit_other_and_away(RoutineCase& test) {
    goal_and_its_unit(test);
    if (test.skipped()) return;
    test.argument(2, something_there(test));
    test.argument(3, test.random(2));
}

void goal_unit_and_place(RoutineCase& test) {
    const u32 one = goal_and_its_unit(test);
    if (test.skipped()) return;
    const u32 place = any_place(test, one, A_FEW_SQUARES);
    if (test.chance(30)) at_the_two_ends(test, mind::unit(goal::mind(one)) + unit::POSITION, place);
    test.argument(2, place);
}

void goal_and_place(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    test.argument(1, any_place(test, one, A_FEW_SQUARES));
}

// an order that goes some way, a place, whether the place is marked
void goal_order_and_place(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    test.argument(1, order_of_sort(test, {19, 41, 50, 52, 72, 114, 157, 199, 206, 210, 216, 223, 2}));
    test.argument(2, any_place(test, one, A_FEW_SQUARES));
    test.argument(3, test.random(2));
}

void goal_and_thing(RoutineCase& test) {
    any_goal(test);
    if (test.skipped()) return;
    test.argument(1, something_there(test));
}

void goal_radius_and_two_places(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    test.argument(1, any_radius_squared(test));
    test.argument(2, any_place(test, one, A_FEW_SQUARES));
    test.argument(3, something_there(test) + thing::POSITION);
}

void goal_unit_radius_and_place(RoutineCase& test) {
    goal_unit_and_place(test);
    if (test.skipped()) return;
    test.argument(3, g_cpu.r[6]);
    test.argument(2, any_radius_squared(test));
}

void place_to_write_and_unit(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    test.argument(0, goal::mind(one) + mind::POINT);
    test.argument(1, mind::unit(goal::mind(one)));
}

void goal_to_write_unit_and_square(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    test.argument(1, goal::mind(one) + mind::POINT);
    test.argument(2, mind::unit(goal::mind(one)));
    test.argument(3, test.random(9));
}

// a goal, where to write, who is to stand there, the target, how far from it, what is ignored, how large the target is
void goal_and_where_to_stand(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    const u32 on_path = goal::mind(one) + mind::PATH;
    const u32 size = on_path + position::SIZE;
    const u32 target = something_there(test);
    set(test, position::x, size, test.random(1000));
    set(test, position::z, size, test.random(1000));
    test.argument(1, on_path);
    test.argument(2, something_there(test));
    test.argument(3, test.chance(50) ? target + thing::POSITION : any_place(test, one, A_FEW_SQUARES));
    test.argument(4, test.random(1500));
    test.argument(5, test.chance(50) ? target : 0);
    test.argument(6, test.chance(50) ? size : 0);
}

// a goal, its unit, kinds and what the game's own search of them takes. For scenery alone the answer depends on
// what the caller left in a register (nearest_thing).
void goal_unit_and_kinds_to_find(RoutineCase& test) {
    goal_and_its_unit(test);
    const u32 CRATES = kind_bit(KIND_CRATE), TOYS = kind_bit(KIND_TOY), SCENERY = kind_bit(KIND_SCENERY);
    test.argument(2, test.pick({CRATES, TOYS, SCENERY, CRATES | TOYS, CRATES | SCENERY, CRATES | TOYS | SCENERY}));
    test.argument(3, test.random(3));
    test.argument(4, test.random(3));
}

u32 any_solid_kinds(RoutineCase& test) {
    u32 kinds = 0;
    for (const u32 kind : {(u32)KIND_UNIT, (u32)KIND_CRATE, (u32)KIND_VEHICLE, (u32)KIND_SCENERY, THE_GROUND})
        if (test.chance(50)) kinds |= kind_bit(kind);
    return kinds;
}

// a goal, from where, to where, kinds, at what height, what is ignored
void goal_and_a_line(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    test.argument(1, mind::unit(goal::mind(one)) + unit::POSITION);
    test.argument(2, any_place(test, one, A_FEW_SQUARES));
    test.argument(3, any_solid_kinds(test));
    test.argument(4, test.pick({0, -256, -512}));
    test.argument(5, test.chance(50) ? something_there(test) : 0);
    set(test, mind::other_crate, goal::mind(one), one_or_none(test, crates_in_battle()));
}

// a goal, its unit, a place, kinds, what is ignored
void goal_unit_place_and_kinds(RoutineCase& test) {
    const s32 VERY_NEAR = 400;
    const u32 one = goal_and_its_unit(test);
    if (test.skipped()) return;
    test.argument(2, any_place(test, one, VERY_NEAR));
    test.argument(3, any_solid_kinds(test));
    test.argument(4, test.chance(50) ? something_there(test) : 0);
    set(test, unit::vehicle, mind::unit(goal::mind(one)), one_or_none(test, vehicles_in_battle()));
}

// a goal, a vehicle, a way
void goal_vehicle_and_way(RoutineCase& test) {
    const s32 ONE = 4096;
    const u32 one = any_goal(test);
    const std::vector<u32> vehicles = vehicles_in_battle();
    if (test.skipped()) return;
    const u32 way = goal::mind(one) + mind::POINT;
    const u32 its_vehicle = test.pick(vehicles.empty() ? units_in_battle() : vehicles);   // the first is as good for this
    set(test, position::x, way, (u32)test.random_between(-ONE, ONE));
    set(test, position::z, way, (u32)test.random_between(-ONE, ONE));
    set(test, thing::facing, its_vehicle, test.random(FULL_CIRCLE));
    if (!vehicles.empty()) {
        set(test, vehicle::species, its_vehicle, (u32)test.random_between(1, 3));
        set(test, vehicle::front_turned, its_vehicle, (u32)test.random_between(-500, 500));
    }
    test.argument(1, its_vehicle);
    test.argument(2, way);
}

// a goal, two bodies, where the first is to be
void goal_and_two_bodies(RoutineCase& test) {
    const s32 VERY_NEAR = 700;
    const u32 SHAPE_TWO = 2; // nothing is known to have it
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    const u32 first = something_there(test), second = something_there(test);
    const u32 place = any_place(test, one, 0);
    set(test, position::x, place, position::x(second + thing::POSITION) + (u32)test.random_between(-VERY_NEAR, VERY_NEAR));
    set(test, position::y, place, (u32)position::y(second + thing::POSITION));
    set(test, position::z, place, position::z(second + thing::POSITION) + (u32)test.random_between(-VERY_NEAR, VERY_NEAR));
    for (const u32 body_of : {first, second})
        if (test.chance(30)) set(test, body::shape, body_of + thing::BODY, test.pick({body::BALL, body::PILLAR, body::BOX, SHAPE_TWO, body::NONE}));
    test.argument(1, first + thing::BODY);
    test.argument(2, second + thing::BODY);
    test.argument(3, place);
}

const RoutineTests tests("ai", {
    // a goal's life
    {"goal_take_memory", ra(0x800CED34u), ai_goal_take_memory, ANSWERS, a_goal},
    {"goal_construct", ra(0x800CEE74u), ai_goal_construct, ANSWERS, a_goal},
    {"goal_begin", ra(0x800CEE08u), ai_goal_begin, NO_ANSWER, goal_order_and_mind},
    {"goal_construct_and_begin", ra(0x800CEF1Cu), ai_goal_construct_and_begin, ANSWERS, goal_order_and_mind},
    {"goal_destroy", ra(0x800CEEB4u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"goal_destroy_7", ra(0x800D1DA4u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"goal_destroy_root", ra(0x800D1EA4u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"goal_begin_to_act", ra(0x800CEF90u), ai_goal_begin_to_act, ANSWERS, a_goal},
    {"goal_root_begin_to_act", ra(0x800D1EFCu), ai_goal_root_begin_to_act, ANSWERS, a_goal},
    {"goal_start", ra(0x800D0260u), ai_goal_start, ANSWERS, a_goal},
    {"goal_step", ra(0x800D034Cu), ai_goal_step, ANSWERS, a_goal_that_acts},
    {"goal_make_parts", ra(0x800D04ACu), ai_goal_make_parts, ANSWERS, goal_of_parts},
    {"goal_get_free", ra(0x800D0528u), ai_goal_get_free, ANSWERS, a_goal},
    {"goal_to_start", ra(0x800D06ECu), ai_goal_to_start, ANSWERS, a_goal},
    {"goal_acting", ra(0x800D0774u), ai_goal_acting, ANSWERS, a_goal},
    {"goal_finish", ra(0x800D12D0u), ai_goal_finish, ANSWERS, goal_and_well},
    {"goal_note_the_time", ra(0x800D1DF4u), ai_goal_note_the_time, ANSWERS, goal_with_a_time},
    // from an order to its goal
    {"goal_make", ra(0x800CF2DCu), ai_goal_make, ANSWERS, goal_and_order},
    {"goal_make_about", ra(0x800CEFB0u), ai_goal_make_about, ANSWERS, goal_order_and_unit},
    {"goal_make_on_the_way", ra(0x800CF094u), ai_goal_make_on_the_way, ANSWERS, goal_order_and_place},
    // walking
    {"walk_ahead", ra(0x800D08D8u), ai_walk_ahead, NO_ANSWER, a_goal_and_its_unit},
    {"walk_to", ra(0x800D0B50u), ai_walk_to, NO_ANSWER, goal_unit_other_and_away},
    {"walk_to_pad_square", ra(0x800D0C3Cu), ai_walk_to_pad_square, NO_ANSWER, a_goal_and_its_unit},
    {"walk_along", ra(0x800D0D88u), ai_walk_along, NO_ANSWER, goal_and_place},
    {"step_away_from", ra(0x800D188Cu), ai_step_away_from, NO_ANSWER, goal_and_thing},
    {"stand_beside", ra(0x800D0F20u), ai_stand_beside, ANSWERS, goal_and_where_to_stand},
    // what is near, faced or in the way
    {"faces_thing", ra(0x800D0950u), ai_faces_thing, ANSWERS, goal_unit_other_and_away},
    {"faces_place", ra(0x800D0AFCu), ai_faces_place, ANSWERS, goal_unit_and_place},
    {"facing_of", ra(0x800D0EDCu), ai_facing_of, NO_ANSWER, place_to_write_and_unit},
    {"nearest_thing", ra(0x800D1434u), ai_nearest_thing, ANSWERS, goal_unit_and_kinds_to_find},
    {"first_in_line", ra(0x800D1558u), ai_first_in_line, ANSWERS, goal_and_a_line},
    {"thing_at", ra(0x800D15D8u), ai_thing_at, ANSWERS, goal_unit_place_and_kinds},
    {"pad_square_middle", ra(0x800D1758u), ai_pad_square_middle, NO_ANSWER, goal_to_write_unit_and_square},
    {"places_within", ra(0x800D1784u), ai_places_within, ANSWERS, goal_radius_and_two_places},
    {"unit_within", ra(0x800D17E0u), ai_unit_within, ANSWERS, goal_unit_radius_and_place},
    {"next_step_within", ra(0x800D180Cu), ai_next_step_within, ANSWERS, goal_unit_radius_and_place},
    {"time_to_place", ra(0x800D19B4u), ai_time_to_place, ANSWERS, goal_and_place},
    {"time_to_next_step", ra(0x800D19E0u), ai_time_to_next_step, ANSWERS, a_goal},
    {"share_aside", ra(0x800D1A2Cu), ai_share_aside, ANSWERS, goal_vehicle_and_way},
    {"share_ahead", ra(0x800D1B08u), ai_share_ahead, ANSWERS, goal_vehicle_and_way},
    {"would_touch_body", ra(0x800D1BE0u), ai_would_touch_body, ANSWERS, goal_and_two_bodies},
});

}  // namespace
