// ai_find_test.cpp - test harness: the cases on which the routines of ai_find.cpp, ai_place.cpp and ai_pose.cpp are compared
// with the game's own (routine_test.h): a mind with one of their orders, and everything that order may look for.
#include "game/battle/ai/ai_routines.h"
#include "ai_test.h"
#include <algorithm>

namespace {
using namespace ai_test;

constexpr s32 A_FEW_SQUARES = 3000;

// The sorts and the orders each does something of its own for, and one more
const std::vector<u32> k_friends = {75, 77, 78, 79, 80, 82, 84, 96, 97, 99, 121, 122, 230, 0};
const std::vector<u32> k_enemies = {42, 70, 85, 86, 87, 88, 89, 90, 92, 93, 94, 95, 98, 119, 120, 156, 228, 232, 241, 155, 0};
const std::vector<u32> k_vehicles = {84, 181, 613, 614, 617, 618, 674, 0};
const std::vector<u32> k_things = {86, 87, 185, 422, 423, 469, 555, 0};
const std::vector<u32> k_items = {418, 418, 0};
const std::vector<u32> k_places = {2, 5, 121, 135, 148, 184, 416, 492, 615, 626, 637, 638, 647, 0};

// ------------------------------------------------------------------ what there is to find
void any_units_to_find(RoutineCase& test, u32 buddy) {
    const std::vector<u32> units = units_in_battle();
    for (const u32 other : units) {
        if (test.chance(30)) set(test, unit::control, other, test.pick({(u32)unit::BY_PLAYER, (u32)unit::BY_COMPUTER}));
        if (test.chance(20)) hide(test, other);
        if (test.chance(10)) make_ghost(test, other);
        if (test.chance(30)) put_near(test, other + unit::POSITION, buddy + unit::POSITION, A_FEW_SQUARES);
        now_and_then_flip(test, unit::state_flags, other, {unit::GONE});
    }
    if (test.chance(20)) set(test, unit_type::number, unit::type(test.pick(units)), unit_type::BOSS);
    if (test.chance(10)) at_the_two_ends(test, buddy + unit::POSITION, test.pick(units) + unit::POSITION);
}

// The unit it has to bring home, and the ball, each perhaps in somebody's hands
void any_treasures(RoutineCase& test, u32 buddy) {
    const std::vector<u32> units = units_in_battle();
    const u32 treasured = test.chance(70) ? any_treasure(test, unit::team(test.chance(70) ? buddy : test.pick(units)), units) : 0;
    if (treasured) set(test, unit::held_by, treasured, one_or_none(test, units));
    if (test.chance(70)) set(test, crate::holder, any_special_crate(test), one_or_none(test, units));
}

// The points of the teams, for the one in the lead. While all have 0 none is, and the game would go round in circles
// through a list at address 0
void any_points(RoutineCase& test) {
    for (u32 i = 0; i < TEAMS_BY_GAME; i++) set(test, team::points, team_at(i), 1 + test.random(5));
}

// What it is after may be any thing, even some scenery
void any_enemy(RoutineCase& test, u32 of_mind) {
    set(test, mind::enemy, of_mind, test.chance(10) ? 0 : something_there(test));
}

// A mind with an order, and everything there may be to find for it. 0: there is none
u32 any_seeker(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped() || !goal::order_row(one)) return test.skip(), 0;
    const u32 of_mind = goal::mind(one), buddy = mind::unit(of_mind);
    any_unit(test, of_mind);
    any_aims(test, of_mind);
    any_enemy(test, of_mind);
    set(test, mind::thing_248, of_mind, one_or_none(test, units_in_battle()));
    any_units_to_find(test, buddy);
    any_treasures(test, buddy);
    any_points(test);
    if (test.chance(10)) set(test, team::pad, unit::team(buddy), 0);
    return one;
}

u32 seeker_with_sort(RoutineCase& test, const std::vector<u32>& sorts) {
    const u32 one = any_seeker(test);
    if (one) set(test, order_row::sort, goal::order_row(one), test.pick(sorts));
    return one;
}

u32 seeker_with_order(RoutineCase& test, const std::vector<u32>& orders) {
    const u32 one = any_seeker(test);
    if (one) set_number(test, one, orders);
    return one;
}

void goal_to_find_friend(RoutineCase& test) { seeker_with_sort(test, k_friends); }

void goal_to_find_enemy(RoutineCase& test) {
    const u32 one = seeker_with_sort(test, k_enemies);
    if (!one) return;
    const u32 any_flags = test.pick({0u, 1u << test.random(24), 1u << test.random(24)});
    set(test, order_row::time, goal::order_row(one), any_flags);
}

void goal_to_find_vehicle(RoutineCase& test) {
    seeker_with_order(test, k_vehicles);
    for (const u32 one : vehicles_in_battle())
        if (test.chance(50)) set(test, vehicle::species, one, 1 + test.random(12));
}

// GAME 800E0804 trusts that is_possible has seen to an enemy with a team
void goal_to_find_thing(RoutineCase& test) {
    const u32 one = seeker_with_order(test, k_things);
    if (one) set(test, mind::enemy, goal::mind(one), test.pick(units_in_battle()));
}

void goal_that_may_find_thing(RoutineCase& test) { seeker_with_order(test, k_things); }

void any_item_spawners(RoutineCase& test) {
    const u32 ITEM_SPAWNERS = ra(0x800BC218u);
    test.set32(ITEM_SPAWNERS, test.random(2));
}

void goal_to_find_item(RoutineCase& test) {
    seeker_with_order(test, k_items);
    any_item_spawners(test);
}

constexpr u32 SENSORS = ra(0x8011A37Cu), SENSOR_COUNT = ra(0x801197BCu);

// One of the level's zones is as large as the map
void one_zone_everywhere(RoutineCase& test) {
    const u32 ALWAYS_ON = ~0u, HALF_TILES = 255;
    const u32 count = mem_read16(SENSOR_COUNT);
    if (!count) return;
    const u32 one = mem_read32(SENSORS) + sensor::SIZE * test.random(count);
    set(test, sensor::mode, one, sensor::IN_ZONES);
    set(test, sensor::on, one, ALWAYS_ON);
    set(test, sensor::zone_count, one, 1);
    test.set16(sensor::zone_left.at(one, 0), 0);
    test.set16(sensor::zone_top.at(one, 0), 0);
    test.set16(sensor::zone_right.at(one, 0), HALF_TILES);
    test.set16(sensor::zone_bottom.at(one, 0), HALF_TILES);
}

// The orders of a player's pad: only a player has a view to look about in
void goal_of_the_pad(RoutineCase& test) {
    const u32 one = any_seeker(test);
    if (test.skipped()) return;
    const u32 buddy = mind::unit(goal::mind(one));
    std::vector<u32> views;
    for (const u32 other : units_in_battle())
        if (unit::view(other)) views.push_back(unit::view(other));
    const u32 its_view = views.empty() ? 0 : test.pick(views);
    set(test, unit::view, buddy, its_view);
    set(test, unit::target, buddy, test.chance(50) ? something_there(test) : 0);
    set(test, unit::buttons_held, buddy, test.pick({0u, (u32)unit::KEEP_FACING, its_view ? (u32)unit::LOOK_ABOUT : 0u}));
    if (its_view && test.chance(70))
        put_near(test, view::camera(its_view) + camera::FOCUS, something_there(test) + thing::POSITION, 200);
    if (test.chance(30)) one_zone_everywhere(test);
}

// ------------------------------------------------------------------ where to go
// The level's sensors become zones of any sort, of any team
void any_zones(RoutineCase& test) {
    for (u32 i = 0; i < mem_read16(SENSOR_COUNT); i++) {
        const u32 one = mem_read32(SENSORS) + sensor::SIZE * i;
        set(test, sensor::mode, one, test.pick({(u32)sensor::HEALTH_ZONE, (u32)sensor::ZONE_TO_TAKE, (u32)sensor::GOAL, (u32)sensor::IN_ZONES}));
        set(test, sensor::zone_count, one, test.random(3));
        set(test, sensor::owner, one, (u32)test.random_between(-1, (s32)TEAMS_BY_GAME - 1));
        set(test, sensor::middle_x, one, (u32)test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES));
        set(test, sensor::middle_z, one, (u32)test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES));
    }
}

u32 any_traveller(RoutineCase& test) {
    const u32 one = seeker_with_order(test, k_places);
    if (!one) return 0;
    any_zones(test);
    const u32 buddy = mind::unit(goal::mind(one));
    const std::vector<u32> routes = routes_in_battle();
    if (!routes.empty()) {
        const u32 its_round = test.pick(routes);
        set(test, unit::route, buddy, test.chance(10) ? 0 : its_round);
        set(test, unit::route_place, buddy, test.random(route::count(its_round)));
        set(test, unit::route_way, buddy, test.chance(50) ? 1 : (u32)-1);
    }
    return one;
}

void goal_that_may_go(RoutineCase& test) { any_traveller(test); }

// Of the places a level lists, one already in the mind of another of its team, or none at all
void now_and_then_taken(RoutineCase& test, u32 buddy) {
    const u32 LEVEL = ra(0x800C04F8u), COUNT_BYTES = 4;
    const u32 part = mem_read32(LEVEL) + test.pick({4u, 56u, 60u}), list = mem_read32(LEVEL) + mem_read32(part);
    if (!mem_read32(list)) return;
    if (test.chance(20)) return test.set32(list, 0);
    const u32 place = list + COUNT_BYTES + position::SIZE * test.random(mem_read32(list));
    u32 other = 0;
    ai::each_member(unit::team(buddy), [&](u32 member) {
        if (member != buddy) other = member;
        return other == 0;
    });
    if (!other) return;
    for (u32 word = 0; word < position::SIZE; word += 4) test.set32(other + unit::MIND + mind::POINT + word, mem_read32(place + word));
}

// is_possible has seen that there is ground of that sort, and a round
void goal_that_goes(RoutineCase& test) {
    const u32 NEAREST_GROUND = 416, AREA_COUNT = ra(0x800BFEECu);
    const std::vector<u32> STOPS = {637, 638, 647}, routes = routes_in_battle();
    const u32 one = any_traveller(test);
    if (!one) return;
    const u32 buddy = mind::unit(goal::mind(one));
    std::vector<u32> places = {2, 5, 121, 135, 148, 492, 615, 626, 0};
    // The goal of its own: not of a team beyond the game's four, whose number the original takes for a group's (FIRST_GROUP)
    const u32 OWN_GOAL = 184;
    if (team::number(unit::team(buddy)) < TEAMS_BY_GAME) places.push_back(OWN_GOAL);
    if (mem_read32(AREA_COUNT)) places.push_back(NEAREST_GROUND);
    if (!routes.empty()) {
        places.insert(places.end(), STOPS.begin(), STOPS.end());
        set(test, unit::route, buddy, test.pick(routes));
    }
    set_number(test, one, places);
    if (test.chance(70)) now_and_then_taken(test, buddy);
}

// ------------------------------------------------------------------ how it looks
// A move of its own, which it may be in the middle of
void goal_with_a_move(RoutineCase& test) {
    const u32 CATEGORIES = 12, SOME_MOVES = 6;
    const s32 FEW_FRAMES = 6;
    const u32 one = any_goal(test);
    if (test.skipped() || !goal::order_row(one)) return test.skip();
    any_unit(test, goal::mind(one));
    const u32 buddy = mind::unit(goal::mind(one)), moves = unit_type::moves(unit::type(buddy)), category = test.random(CATEGORIES);
    const u32 farthest = test.random(SOME_MOVES);
    u32 move = moveset::chain(moves, category);
    if (!move) return test.skip();
    u32 its_place = 0;
    for (; its_place < farthest && clip::next(move); its_place++) move = clip::next(move);
    set(test, order_row::time, goal::order_row(one), category << 16 | its_place);
    if (test.chance(70)) set(test, unit::speed_x, buddy, 0);
    if (test.chance(70)) set(test, unit::speed_z, buddy, 0);
    for (u32 part = 0; part < unit::PARTS; part++) {
        test.set16(unit::frame.at(buddy, part), (u32)(clip::last(move) + test.random_between(-FEW_FRAMES, FEW_FRAMES)));
        if (test.chance(70)) test.set32(unit::clip.at(buddy, part), move);
    }
}

void goal_with_flags(RoutineCase& test) {
    const u32 one = any_seeker(test);
    if (test.skipped()) return;
    set(test, order_row::time, goal::order_row(one), 1u << test.random(32) | 1u << test.random(32));
}

void goal_with_a_mark(RoutineCase& test) {
    const u32 SIGNS = 12;
    const u32 one = any_goal(test);
    if (test.skipped() || !goal::order_row(one)) return test.skip();
    set(test, order_row::time, goal::order_row(one), test.random(SIGNS));
    set(test, unit::bubble, mind::unit(goal::mind(one)), test.chance(20));
}

// ------------------------------------------------------------------ all of them
void goal_order_and_mind(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped() || !goal::order_row(one)) return test.skip();
    test.argument(1, goal::order(one));
    test.argument(2, goal::mind(one));
}

void goal_and_how(RoutineCase& test) {
    any_goal(test);
    test.argument(1, test.random(4));
}

const RoutineTests tests("ai", {
    {"find_friend_is_possible", ra(0x800DF694u), ai_find_friend_is_possible, ANSWERS, goal_to_find_friend},
    {"find_enemy_is_possible", ra(0x800DFB74u), ai_find_enemy_is_possible, ANSWERS, goal_to_find_enemy},
    {"find_item_act", ra(0x800E062Cu), ai_find_item_act, ANSWERS, goal_to_find_item},
    {"find_item_is_possible", ra(0x800E0600u), ai_find_item_is_possible, ANSWERS, goal_to_find_item},
    {"find_thing_act", ra(0x800E0804u), ai_find_thing_act, ANSWERS, goal_to_find_thing},
    {"find_thing_is_possible", ra(0x800E06F0u), ai_find_thing_is_possible, ANSWERS, goal_that_may_find_thing},
    {"find_what_it_looks_at_act", ra(0x800E0DF4u), ai_find_what_it_looks_at_act, ANSWERS, goal_of_the_pad},
    {"find_vehicle_act", ra(0x800E1040u), ai_find_vehicle_act, ANSWERS, goal_to_find_vehicle},
    {"find_vehicle_is_possible", ra(0x800E0FC8u), ai_find_vehicle_is_possible, ANSWERS, goal_to_find_vehicle},
    {"enemy_as_friend_act", ra(0x800E0A04u), ai_enemy_as_friend_act, ANSWERS, goal_to_find_friend},
    {"enemy_as_friend_is_possible", ra(0x800E0A54u), ai_enemy_as_friend_is_possible, ANSWERS, goal_to_find_friend},
    {"enemy_as_item_act", ra(0x800E0B18u), ai_enemy_as_item_act, ANSWERS, goal_to_find_friend},
    {"enemy_as_item_is_possible", ra(0x800E0B68u), ai_enemy_as_item_is_possible, ANSWERS, goal_to_find_friend},
    {"enemy_as_crate_act", ra(0x800E0C0Cu), ai_enemy_as_crate_act, ANSWERS, goal_to_find_friend},
    {"enemy_as_crate_is_possible", ra(0x800E0C5Cu), ai_enemy_as_crate_is_possible, ANSWERS, goal_to_find_friend},
    {"enemy_as_vehicle_act", ra(0x800E0D00u), ai_enemy_as_vehicle_act, ANSWERS, goal_to_find_friend},
    {"enemy_as_vehicle_is_possible", ra(0x800E0D50u), ai_enemy_as_vehicle_is_possible, ANSWERS, goal_to_find_friend},
    {"place_act", ra(0x800E01D4u), ai_place_act, ANSWERS, goal_that_goes},
    {"place_is_possible", ra(0x800E0028u), ai_place_is_possible, ANSWERS, goal_that_may_go},
    {"play_begin", ra(0x800E1204u), ai_play_begin, NO_ANSWER, goal_order_and_mind},
    {"play_act", ra(0x800E1230u), ai_play_act, ANSWERS, goal_with_a_move},
    {"play_is_done", ra(0x800E1340u), ai_play_is_done, ANSWERS, goal_with_a_move},
    {"play_is_possible", ra(0x800E1314u), ai_play_is_possible, ANSWERS, goal_with_flags},
    {"gait_act", ra(0x800E1440u), ai_gait_act, ANSWERS, goal_with_flags},
    {"flags_act", ra(0x800E2A4Cu), ai_flags_act, ANSWERS, goal_with_flags},
    {"flags_is_possible", ra(0x800E2AB8u), ai_flags_is_possible, ANSWERS, goal_with_flags},
    {"mark_act", ra(0x800E2B1Cu), ai_mark_act, ANSWERS, goal_with_a_mark},
    {"find_friend_destroy", ra(0x800DF388u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"find_enemy_destroy", ra(0x800DF734u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"place_destroy", ra(0x800DFC24u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"find_item_destroy", ra(0x800E05B0u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"find_thing_destroy", ra(0x800E06A0u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"enemy_as_friend_destroy", ra(0x800E09B4u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"enemy_as_item_destroy", ra(0x800E0AC8u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"enemy_as_crate_destroy", ra(0x800E0BBCu), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"enemy_as_vehicle_destroy", ra(0x800E0CB0u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"find_what_it_looks_at_destroy", ra(0x800E0DA4u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"find_vehicle_destroy", ra(0x800E0F78u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"play_destroy", ra(0x800E11B4u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"gait_destroy", ra(0x800E13F0u), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"flags_destroy", ra(0x800E29FCu), ai_goal_destroy, NO_ANSWER, goal_and_how},
    {"mark_destroy", ra(0x800E2ACCu), ai_goal_destroy, NO_ANSWER, goal_and_how},
});

}  // namespace
