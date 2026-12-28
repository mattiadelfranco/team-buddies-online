// battle_test.cpp - test harness: the cases on which battle_toy_out.cpp, battle_ball.cpp and mode_objects.cpp are compared
// with the game's own routines (routine_test.h).
#include "ai_test.h"
#include "routine_test.h"
#include "teams.h"

using ai_test::set;
using ai_test::some_scenery;
using ai_test::units_in_battle;

namespace {

const u32 TOYS_OF_PILES = ra(0x8011A328u);           // -> the toy each pile gives: those whose models this battle has
const u32 ALL_TOYS = ra(0x800BE820u);            // -> all the toys there are
const u32 VEHICLE_LIST = ra(0x8011736Cu), GUN_LIST = ra(0x801198D8u);
const u32 BALLS = ra(0x80119590u), BALL_LIST = ra(0x80119574u), WAIT = ra(0x8011A374u);
const u32 RULES = ra(0x8011A384u), RULE_COUNT = ra(0x8011A380u), SENSORS = ra(0x8011A37Cu), SENSOR_COUNT = ra(0x801197BCu);
const u32 SOUND_ON = ra(0x8004A640u), SOUND_OFF = ra(0x8004A664u);
constexpr u32 PILES = 18, BATTLE_TYPES_BY_GAME = 5;

u32 toy_record(u32 row) { return mem_read32(ALL_TOYS) + row * toy::SIZE; }

u32 any_toy(RoutineCase& test) {
    if (test.chance(10)) return toy_record(toy::BELL);
    if (test.chance(15)) return toy_record(toy::FIRST_POWERUP + test.random(20));
    return mem_read32(TOYS_OF_PILES + 4 * test.random(PILES));
}

void toy_out(RoutineCase& test) {
    const std::vector<u32> buddies = units_in_battle();
    const u32 a_toy = any_toy(test);
    if (buddies.empty() || !a_toy) return test.skip();
    const u32 opener = test.pick(buddies), beside = test.pick(buddies);
    test.argument(0, items_at() + (items_most() - 1) * item::SIZE);
    test.argument(1, a_toy);
    test.argument(2, test.chance(15) ? 0 : opener);
    test.argument(3, beside + thing::POSITION);
    set(test, thing::x, opener, (u32)test.random_between(-6000, 6000));
    set(test, thing::z, opener, (u32)test.random_between(-6000, 6000));
    set(test, unit::control, opener, test.chance(60) ? unit::BY_PLAYER : unit::BY_COMPUTER);
    set(test, unit::view, opener, view_at(0));
    set(test, team::alive, unit::team(opener), test.random(6));
    set(test, setup::battle_type, MATCH_SETUP, test.random(BATTLE_TYPES_BY_GAME));
    set(test, setup::tutorial, MATCH_SETUP, test.chance(10));
    if (test.chance(20)) set(test, unit_type::number, unit::type(opener), 52);
    if (toy::kind(a_toy) == toy::BUDDY && test.chance(50))
        for (const u32 one : buddies) test.set16(unit_type::flags_68.at(unit::type(one)), unit_type::GREETS);
    if (test.chance(20)) set(test, game_list::used, VEHICLE_LIST, vehicles_most());
    if (test.chance(20)) set(test, game_list::used, GUN_LIST, guns_most() - 1 - test.random(3));
}

void any_ball_battle(RoutineCase& test) {
    set(test, setup::battle_type, MATCH_SETUP, test.chance(90) ? (u32)setup::BOMB_BALL : test.random(BATTLE_TYPES_BY_GAME));
    if (test.chance(20)) set(test, setup::map, MATCH_SETUP, 4);
    if (game_list::first(BALL_LIST) == game_list::END) return;
    const u32 ball = BALLS + game_list::first(BALL_LIST) * special_crate::SIZE;
    set(test, special_crate::steps_left, ball, (u32)test.random_between(-3, 3));
    set(test, special_crate::team, ball, test.chance(10) ? 0 : team_at(test.random(teams_in_battle())));
}

void ball_step(RoutineCase& test) {
    any_ball_battle(test);
    test.set32(WAIT, (u32)test.pick({0, 0, 1, 90, -1, -125, -126, -126}));
    for (u32 i = 0; i < teams_in_battle(); i++)
        if (test.chance(40)) set(test, team::alive, team_at(i), 0);
}

void ball_in_goal(RoutineCase& test) {
    const u32 sensors = mem_read16(SENSOR_COUNT);
    if (!sensors) return test.skip();
    any_ball_battle(test);
    const u32 goal = mem_read32(SENSORS) + test.random(sensors) * sensor::SIZE;
    test.set16(sensor::owner.at(goal), (u32)test.random_between(-1, 3));
    test.argument(0, goal);
    test.argument(1, BALLS + (game_list::first(BALL_LIST) == game_list::END ? 0 : game_list::first(BALL_LIST)) * special_crate::SIZE);
}

void rule_with_objects(RoutineCase& test) {
    const std::vector<u32> scenery = some_scenery(test);
    const u32 rules = mem_read16(RULE_COUNT), sensors = mem_read16(SENSOR_COUNT);
    if (scenery.empty() || !rules || !sensors) return test.skip();
    const u32 some_rule = mem_read32(RULES) + test.random(rules) * rule::SIZE;
    test.argument(0, some_rule);
    set(test, rule::mode, some_rule, test.chance(90) ? rule::OBJECTS_ON + test.random(3) : test.random(9));
    const u32 count_and_neighbours = rule::object_count.at(some_rule) - 2, objects = test.random(3);
    test.set32(count_and_neighbours, (mem_read32(count_and_neighbours) & 0xFF00FFFFu) | objects << 16);
    for (u32 i = 0; i < objects; i++) {
        const u32 one = test.pick(scenery);
        test.set32(rule::objects.at(some_rule, i), one);
        set(test, scenery::flags, one, test.random(64));
        set(test, scenery::tilt, one, test.pick({0u, 0u, 2048u, 300u}));
        set(test, scenery::height_turned, one, (u32)test.random_between(-500, 500));
        set(test, scenery::own_colour, one, test.random(10));
    }
    for (u32 i = 0; i < rule::condition_count(some_rule); i++)
        set(test, condition::operation, rule::conditions(some_rule, i), test.chance(70) ? (u32)condition::ZONE_JUST_TAKEN : test.random(20));
    for (u32 i = 0; i < sensors; i++)
        test.set16(sensor::owner.at(mem_read32(SENSORS) + i * sensor::SIZE), (u32)test.random_between(-1, 3));
    test.set16(SOUND_ON, (u32)test.random_between(-1, 20));
    test.set16(SOUND_OFF, (u32)test.random_between(-1, 20));
    if (test.chance(30)) set(test, setup::map, MATCH_SETUP, 18);
}

const RoutineTests battle_tests(OURS_BATTLE, {
    {"battle_toy_out", ra(0x80073640u), ANSWERS, toy_out},
    {"battle_ball_step", ra(0x800EAA9Cu), NO_ANSWER, ball_step},
    {"battle_ball_in_goal", ra(0x800ECD10u), NO_ANSWER, ball_in_goal},
});

const RoutineTests rule_tests(OURS_RULES, {
    {"mode_switch_objects", ra(0x800EF4F8u), NO_ANSWER, rule_with_objects},
    {"mode_turn_objects", ra(0x800EF848u), NO_ANSWER, rule_with_objects},
});

}  // namespace
