// ai_fight_test.cpp - test harness: the cases on which the routines of ai_turn.cpp, ai_fight.cpp and ai_team_orders.cpp are
// compared with the game's own (routine_test.h).
#include "ai_test.h"

namespace {
using namespace ai_test;

constexpr s32 AT_HAND = 150, NEAR = 700, A_FEW_SQUARES = 3000;

// The sorts and the orders each does something of its own for, and one or two more
const std::vector<u32> k_turns = {73, 74, 183, 226, 226, 245, 246, 75};
const std::vector<u32> k_taken_over = {157, 159, 161, 163, 178, 567, 616};
const std::vector<u32> k_skills = {268, 268, 451, 451, 452, 653, 654, 662, 662, 664, 664, 665, 665, 450, 660, 663};
const std::vector<u32> k_flights = {664, 665};
const std::vector<u32> k_fights = {101, 101, 102, 102, 103, 104, 105, 106, 107, 108, 217, 217, 218, 227, 100, 109};
// Where other orders have their time: the states an order leads to and those with a look, what is said, the orders given
const std::vector<u32> k_states = {7, 8, 10, 11, 12, 13, 14, 15, 17, 18, 19, 21, 28, 157, 45, 46, 75, 106, 112, 113, 115, 131};
const std::vector<u32> k_orders = {142, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268, 269, 270, 271, 573};
constexpr u32 THINGS_SAID = 18;

struct Fighter {
    u32 of_goal, of_mind, buddy;
    Aims aims;
};

// What it fights: mostly someone, or a vehicle, a crate, a tree, a base
u32 any_enemy(RoutineCase& test) {
    switch (test.random(6)) {
    case 0: return one_or_none(test, vehicles_in_battle());
    case 1: return test.chance(50) ? one_or_none(test, some_scenery(test)) : one_or_none(test, base_things_in_battle());
    case 2: return one_or_none(test, crates_in_battle());
    default: return one_or_none(test, units_in_battle());
    }
}

void any_state_of_enemy(RoutineCase& test, u32 enemy) {
    const s32 COLDEST = -9000, HOTTEST = 5000;
    now_and_then_flip(test, unit::state_flags, enemy, {unit::DYING, unit::REMOVED});
    set(test, unit::warmth, enemy, (u32)test.random_between(COLDEST, HOTTEST));
    set(test, unit::swollen, enemy, test.random(2 * 3896));
}

void any_state_of_fighter(RoutineCase& test, u32 buddy, u32 enemy) {
    const u32 held = unit::in_hand(buddy);
    if (held && test.chance(50)) set(test, unit::in_hand, buddy, 0);
    if (held) any_distances_of_weapon(test, held);
    now_and_then_flip(test, unit::state_flags, buddy, {unit::TARGET_IN_REACH, unit::AIM_POSSIBLE});
    set(test, unit::target, buddy, test.chance(60) ? enemy : one_or_none(test, units_in_battle()));
    set(test, unit::not_hit_steps, buddy, test.random(4));
    set(test, unit::unseen_steps, buddy, test.chance(50) ? 0 : test.random(200));
    set(test, body::shape, buddy + unit::BODY, test.pick({body::BALL, body::PILLAR, body::BOX}));
    set(test, unit::control, buddy, test.pick({unit::BY_PLAYER, unit::BY_COMPUTER}));
}

// A mind with one of these goals, and everything around it at random
Fighter any_fighter(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped() || !goal::order_row(one)) {
        test.skip();
        return {};
    }
    const u32 of_mind = goal::mind(one), buddy = mind::unit(of_mind);
    any_unit(test, of_mind);
    Aims aims = any_aims(test, of_mind);
    aims.enemy = any_enemy(test);
    set(test, mind::enemy, of_mind, aims.enemy);
    set(test, mind::attacker, of_mind, test.chance(20) ? buddy : any_enemy(test));
    set(test, mind::item, of_mind, 0);
    any_state_of_fighter(test, buddy, aims.enemy);
    any_place(test, one, NEAR);
    if (aims.enemy && test.chance(70))
        put_near(test, buddy + unit::POSITION, aims.enemy + thing::POSITION, test.pick({AT_HAND, NEAR, A_FEW_SQUARES}));
    if (aims.friend_unit && aims.friend_unit != buddy && test.chance(20))
        at_the_two_ends(test, buddy + unit::POSITION, aims.friend_unit + unit::POSITION);
    return {one, of_mind, buddy, aims};
}

void set_sort(RoutineCase& test, u32 one, const std::vector<u32>& sorts) { set(test, order_row::sort, goal::order_row(one), test.pick(sorts)); }
void set_time(RoutineCase& test, u32 one, u32 time) { set(test, order_row::time, goal::order_row(one), time); }

void goal_and_how(RoutineCase& test) {
    any_goal(test);
    test.argument(1, test.random(4));
}

void a_goal(RoutineCase& test) { any_goal(test); }

// The first arguments of a routine that begins a goal
void order_and_mind_too(RoutineCase& test, const Fighter& who) {
    if (test.skipped()) return;
    test.argument(1, goal::order(who.of_goal));
    test.argument(2, who.of_mind);
}

// ------------------------------------------------------------------ it turns
void goal_to_turn(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    if (!test.skipped()) set_sort(test, who.of_goal, k_turns);
}

// ... at work: what is_possible makes sure of is there
void goal_that_turns(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    if (test.skipped() || !who.aims.enemy || !who.aims.friend_unit) return test.skip();
    set_sort(test, who.of_goal, k_turns);
    const u32 its_pad = team::pad(unit::team(who.buddy));
    if (!its_pad || test.chance(50)) return;
    set_sort(test, who.of_goal, {226});
    put_near(test, who.buddy + unit::POSITION, its_pad + thing::POSITION, NEAR);
}

void goal_to_begin_to_turn(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    order_and_mind_too(test, who);
    if (!test.skipped()) set_sort(test, who.of_goal, k_turns);
}

// ------------------------------------------------------------------ it takes over what a friend has in mind
void a_mind_full_of_things(RoutineCase& test, u32 of_mind) {
    set(test, mind::enemy, of_mind, any_enemy(test));
    set(test, mind::crate, of_mind, one_or_none(test, crates_in_battle()));
    set(test, mind::vehicle, of_mind, one_or_none(test, vehicles_in_battle()));
    set(test, mind::thing_248, of_mind, one_or_none(test, units_in_battle()));
}

void goal_to_take_over(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    if (test.skipped()) return;
    set_number(test, who.of_goal, k_taken_over);
}

void goal_that_takes_over(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    if (test.skipped() || !who.aims.friend_unit) return test.skip();
    if (who.aims.friend_unit != who.buddy) a_mind_full_of_things(test, who.aims.friend_unit + unit::MIND);
    set_number(test, who.of_goal, k_taken_over);
}

void goal_order_mind_and_friend(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    order_and_mind_too(test, who);
    test.argument(3, one_or_none(test, units_in_battle()));
}

// ------------------------------------------------------------------ what only some of them can
void any_type(RoutineCase& test, u32 buddy) {
    const u32 its_type = unit::type(buddy), number = test.pick({3u, 33u, 37u, 41u, 0u, 35u});
    set(test, unit_type::number, its_type, number);
}

// One that sneaks can't be seen after a while, when it carries nothing
void hide(RoutineCase& test, u32 buddy) {
    const u32 LONG = 199;
    set(test, unit::effect_flags, buddy, unit::effect_flags(buddy) | unit::OUT_OF_SIGHT);
    set(test, unit::unseen_steps, buddy, LONG);
    set(test, unit::carries, buddy, 0);
}

// Some of the scenery gets the mark of a mission's hiding places, of which no other map has any
void any_hiding_places(RoutineCase& test) {
    const u32 HIDING_PLACE = 0x2000, MOST = 4;
    const std::vector<u32> scenery = some_scenery(test);
    if (scenery.empty()) return;
    for (u32 i = test.random(MOST); i > 0; i--) {
        const u32 one = test.pick(scenery);
        set(test, scenery::flags, one, scenery::flags(one) | HIDING_PLACE);
    }
}

// The record of the ship is longer than another vehicle's: here its last words fall on the vehicle after it in the list
void any_ship(RoutineCase& test, u32 buddy) {
    const std::vector<u32> vehicles = vehicles_in_battle();
    if (vehicles.empty() || test.chance(20)) return set(test, unit::vehicle, buddy, 0);
    set(test, unit::vehicle, buddy, vehicles.front());
    set(test, vehicle::trip, vehicles.front(), test.random(3));
}

Fighter prepare_a_skill(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    if (test.skipped()) return who;
    any_type(test, who.buddy);
    any_hiding_places(test);
    if (test.chance(50)) hide(test, who.buddy);
    any_ship(test, who.buddy);
    set(test, unit::grabbed, who.buddy, one_or_none(test, units_in_battle()));
    set_number(test, who.of_goal, k_skills);
    return who;
}

void goal_for_a_skill(RoutineCase& test) { prepare_a_skill(test); }

void goal_with_a_skill_at_work(RoutineCase& test) {
    const Fighter who = prepare_a_skill(test);
    if (test.skipped() || !who.aims.enemy) return test.skip();
    const std::vector<u32> units = units_in_battle();
    const u32 in_its_hands = test.pick(units);
    set(test, unit::grabbed, who.buddy, in_its_hands);
    any_state_of_enemy(test, in_its_hands);
}

// Without its ship it can't fly there; the game does not look
void goal_that_uses_a_skill(RoutineCase& test) {
    const Fighter who = prepare_a_skill(test);
    if (test.skipped() || !who.aims.enemy) return test.skip();
    const std::vector<u32> vehicles = vehicles_in_battle();
    if (!vehicles.empty()) {
        set(test, unit::vehicle, who.buddy, vehicles.front());
        if (test.chance(30)) set_number(test, who.of_goal, k_flights);
        return;
    }
    set_number(test, who.of_goal, {451, 451, 452, 653, 654, 662, 450});
}

void goal_to_begin_a_skill(RoutineCase& test) {
    const Fighter who = prepare_a_skill(test);
    order_and_mind_too(test, who);
}

// ------------------------------------------------------------------ in a fight
void goal_to_fight(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    if (!test.skipped()) set_sort(test, who.of_goal, k_fights);
}

void goal_that_fights(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    if (test.skipped() || !who.aims.enemy) return test.skip();
    any_state_of_enemy(test, who.aims.enemy);
    set_sort(test, who.of_goal, k_fights);
    test.left_in_s3(test.pick({0u, 0x80000000u}));
}

// The guns of a vehicle are for one that sits in it
void goal_that_fires(RoutineCase& test) {
    const u32 FIRE_ONCE = 136, GO_UP_TO_ENEMY = 655;    // the orders made here: their rows have to keep their own sorts
    const Fighter who = any_fighter(test);
    if (test.skipped() || !who.aims.enemy) return test.skip();
    if (goal::order(who.of_goal) == FIRE_ONCE || goal::order(who.of_goal) == GO_UP_TO_ENEMY) return test.skip();
    any_state_of_enemy(test, who.aims.enemy);
    const std::vector<u32> vehicles = vehicles_in_battle();
    if (!vehicles.empty() && test.chance(40)) {
        set(test, unit::vehicle, who.buddy, test.pick(vehicles));
        return set_sort(test, who.of_goal, {217, 218});
    }
    set_sort(test, who.of_goal, {101, 102, 103, 104, 105, 106, 107, 108, 227, 109});
}

void goal_to_begin_to_fight(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    order_and_mind_too(test, who);
    if (test.skipped()) return;
    set_sort(test, who.of_goal, k_fights);
    set_time(test, who.of_goal, test.random(6000));
}

// ------------------------------------------------------------------ orders to itself and to its team
void goal_to_change_state(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    if (!test.skipped()) set_time(test, who.of_goal, test.pick(k_states));
}

void goal_to_say(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    if (!test.skipped()) set_time(test, who.of_goal, test.random(THINGS_SAID));
}

void goal_to_find_a_member(RoutineCase& test) {
    const u32 ATTITUDES = 7;
    any_fighter(test);
    if (test.skipped()) return;
    for (const u32 other : units_in_battle()) {
        if (test.chance(40)) set(test, unit::control, other, unit::BY_PLAYER);
        set(test, mind::attitude_given, other + unit::MIND, test.chance(50) ? test.random(ATTITUDES) : 0);
    }
}

// A mark on the screen of a player's last order: any effect there is will do, for each knows how to end itself
void any_order_mark(RoutineCase& test, u32 of_team) {
    const u32 EFFECTS_IN_USE = ra(0x800BC240u), EFFECTS = ra(0x800BFF00u), EFFECT_SIZE = ra(0x800BFF04u);
    const u32 first = game_list::first(EFFECTS_IN_USE);
    if (first == game_list::END || test.chance(30)) return;
    set(test, team::order_mark, of_team, mem_read32(EFFECTS) + first * mem_read32(EFFECT_SIZE));
}

// The friend may sit in a vehicle with others, itself too
void goal_to_give_an_order(RoutineCase& test) {
    const Fighter who = any_fighter(test);
    // an order to itself would let go of the goal that gives it
    if (test.skipped() || who.aims.friend_unit == who.buddy) return test.skip();
    set_time(test, who.of_goal, test.pick(k_orders));
    any_order_mark(test, unit::team(who.buddy));
    const std::vector<u32> vehicles = vehicles_in_battle(), units = units_in_battle();
    if (!who.aims.friend_unit || vehicles.empty() || test.chance(40)) return;
    const u32 its_vehicle = test.pick(vehicles);
    set(test, unit::vehicle, who.aims.friend_unit, its_vehicle);
    for (u32 seat = 0; seat < vehicle::MOST_SEATS; seat++)
        test.set32(vehicle::seats.at(its_vehicle, seat), test.chance(50) ? test.pick(units) : 0);
}

void goal_and_its_mind(RoutineCase& test) { any_fighter(test); }

const RoutineTests tests(OURS_AI, {
    {"turn_destroy", ra(0x800D7A74u), NO_ANSWER, goal_and_how},
    {"turn_begin", ra(0x800D7AC4u), NO_ANSWER, goal_to_begin_to_turn},
    {"turn_act", ra(0x800D7B04u), ANSWERS, goal_that_turns},
    {"turn_is_done", ra(0x800D7CC4u), ANSWERS, goal_that_turns},
    {"turn_is_possible", ra(0x800D7E1Cu), ANSWERS, goal_to_turn},
    {"turn_is_stuck", ra(0x800D7EC0u), ANSWERS, goal_to_turn},
    {"turn_get_free", ra(0x800D7F20u), ANSWERS, goal_to_turn},
    {"take_over_destroy", ra(0x800D7F8Cu), NO_ANSWER, goal_and_how},
    {"take_over_begin", ra(0x800D7FDCu), NO_ANSWER, goal_order_mind_and_friend},
    {"take_over_is_possible", ra(0x800D8018u), ANSWERS, goal_to_take_over},
    {"take_over_act", ra(0x800D802Cu), ANSWERS, goal_that_takes_over},
    {"skill_destroy", ra(0x800D8148u), NO_ANSWER, goal_and_how},
    {"skill_begin", ra(0x800D8198u), NO_ANSWER, goal_to_begin_a_skill},
    {"skill_begin_to_act", ra(0x800D8220u), ANSWERS, goal_for_a_skill},
    {"skill_is_possible", ra(0x800D8314u), ANSWERS, goal_for_a_skill},
    {"skill_is_done", ra(0x800D8504u), ANSWERS, goal_with_a_skill_at_work},
    {"skill_act", ra(0x800D8678u), ANSWERS, goal_that_uses_a_skill},
    {"fight_destroy", ra(0x800D87E4u), NO_ANSWER, goal_and_how},
    {"fight_begin", ra(0x800D8834u), NO_ANSWER, goal_to_begin_to_fight},
    {"fight_act", ra(0x800D8900u), ANSWERS, goal_that_fires},
    {"fight_is_done", ra(0x800D8D14u), ANSWERS, goal_that_fights},
    {"fight_is_possible", ra(0x800D8EA8u), ANSWERS, goal_to_fight},
    {"fight_is_stuck", ra(0x800D9148u), ANSWERS, goal_that_fights},
    {"fight_get_free", ra(0x800D91E4u), ANSWERS, goal_that_fights},
    {"state_destroy", ra(0x800D947Cu), NO_ANSWER, goal_and_how},
    {"state_act", ra(0x800D94CCu), ANSWERS, goal_to_change_state},
    {"say_destroy", ra(0x800D962Cu), NO_ANSWER, goal_and_how},
    {"say_act", ra(0x800D967Cu), ANSWERS, goal_to_say},
    {"nothing_destroy", ra(0x800D96F8u), NO_ANSWER, goal_and_how},
    {"nothing_act", ra(0x800D9748u), ANSWERS, a_goal},
    {"team_order_destroy", ra(0x800D9784u), NO_ANSWER, goal_and_how},
    {"free_member_destroy", ra(0x800D9858u), NO_ANSWER, goal_and_how},
    {"free_member_act", ra(0x800D98A8u), ANSWERS, goal_to_find_a_member},
    {"order_friend_destroy", ra(0x800D992Cu), NO_ANSWER, goal_and_how},
    {"order_friend_act", ra(0x800D9B30u), ANSWERS, goal_to_give_an_order},
    {"order_team_destroy", ra(0x800D9B80u), NO_ANSWER, goal_and_how},
    {"order_team_act", ra(0x800D9BD0u), ANSWERS, goal_to_give_an_order},
    {"keep_attitude_destroy", ra(0x800D9D94u), NO_ANSWER, goal_and_how},
    {"keep_attitude_act", ra(0x800D9DE4u), ANSWERS, goal_and_its_mind},
    {"drop_attitude_destroy", ra(0x800D9E3Cu), NO_ANSWER, goal_and_how},
    {"drop_attitude_act", ra(0x800D9E8Cu), ANSWERS, goal_and_its_mind},
});

}  // namespace
