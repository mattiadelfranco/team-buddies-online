// battle_test.cpp - test harness: the cases on which battle_ball.cpp and mode_objects.cpp are compared with the game's
// own routines (routine_test.h).
#include "game/battle/match/battle_routines.h"
#include "game/battle/rules/rule_routines.h"
#include "ai_test.h"
#include "routine_test.h"
#include "game/battle/teams/teams.h"

using ai_test::set;
using ai_test::some_scenery;
using ai_test::units_in_battle;

namespace {

const u32 BALLS = ra(0x80119590u), BALL_LIST = ra(0x80119574u), WAIT = ra(0x8011A374u);
const u32 RULES = ra(0x8011A384u), RULE_COUNT = ra(0x8011A380u), SENSORS = ra(0x8011A37Cu), SENSOR_COUNT = ra(0x801197BCu);
const u32 SOUND_ON = ra(0x8004A640u), SOUND_OFF = ra(0x8004A664u);
const u32 BATTLE_CLOCK = ra(0x800C048Cu);
constexpr u32 BATTLE_TYPES_BY_GAME = 5;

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

void messages(RoutineCase& test) {
    const u32 clock = mem_read32(BATTLE_CLOCK);
    test.set32(ra(0x800C0498u), test.chance(40) ? 0 : ra(0x800C0454u));           // shown
    test.set32(ra(0x800C049Cu), test.chance(40) ? 0 : ra(0x8004905Cu));           // and the next: the game only hands them on
    test.set32(ra(0x800C045Cu), clock - (u32)test.pick({0, 1, 89, 90, 91, 500, -1}));
}

const RoutineTests battle_tests("battle", {
    {"battle_ball_step", ra(0x800EAA9Cu), battle_ball_step, NO_ANSWER, ball_step},
    {"battle_ball_in_goal", ra(0x800ECD10u), battle_ball_in_goal, NO_ANSWER, ball_in_goal},
    {"message_begin", ra(0x800A71DCu), message_begin, NO_ANSWER, messages},
    {"message_step", ra(0x800B0E0Cu), message_step, NO_ANSWER, messages},
});

const RoutineTests rule_tests("rules", {
    {"mode_turn_objects", ra(0x800EF848u), mode_turn_objects, NO_ANSWER, rule_with_objects},
});

}  // namespace
