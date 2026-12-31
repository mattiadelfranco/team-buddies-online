// special_crates_test.cpp - test harness: the cases on which the routines of special_crates.cpp are compared with the
// game's own (routine_test.h). They need a battle with such a crate, Bomb Ball or the fourth mission, and are skipped
// without one.
#include "game/battle/crates/crate_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "routine_test.h"
#include "game/battle/teams/teams.h"

namespace {

const u32 BALLS = ra(0x80119590u), BALL_LIST = ra(0x80119574u), BALL_PLACES = ra(0x8011958Cu);
const u32 LAST_TAKEN = ra(0x8011A370u), WAIT = ra(0x8011A374u);
const u32 MAP = setup::map.at(MATCH_SETUP);

u32 the_ball(RoutineCase& test) {
    if (!mem_read16(BALL_PLACES) || !game_list::used(BALL_LIST)) {
        test.skip();
        return 0;
    }
    const u32 ball = BALLS + game_list::first(BALL_LIST) * special_crate::SIZE;
    test.argument(0, ball);
    return ball;
}

void a_ball(RoutineCase& test) { the_ball(test); }
void nothing(RoutineCase& test) { if (!mem_read16(BALL_PLACES)) test.skip(); }

void a_ball_and_whether_all(RoutineCase& test) {
    the_ball(test);
    test.argument(1, test.random(4));
}

void a_free_place(RoutineCase& test) {
    if (!mem_read16(BALL_PLACES)) return test.skip();
    test.argument(0, BALLS);
    test.argument(1, test.random(2));
    test.set32(LAST_TAKEN, test.random(2));
}

void an_empty_list(RoutineCase& test) {
    if (!mem_read16(BALL_PLACES)) return test.skip();
    test.set32(game_list::used.at(BALL_LIST), 0);
    test.set32(game_list::first.at(BALL_LIST), game_list::END);
}

void a_place_and_a_time(RoutineCase& test) {
    const auto things = different_things(test, 1);
    if (test.skipped()) return;
    if (test.chance(80)) an_empty_list(test);
    if (test.skipped()) return;
    test.argument(0, things[0] + thing::POSITION);
    test.argument(1, test.random(200));
    test.set32(WAIT, test.chance(80) ? 0 : test.random(20));
}

void a_ball_to_throw(RoutineCase& test) {
    the_ball(test);
    test.argument(1, test.random(0x20000));
    test.argument(2, test.random(0x20000));
    test.argument(3, (u32)test.random_between(-20000, 20000));
}

void a_ball_and_a_holder(RoutineCase& test) {
    const u32 ball = the_ball(test);
    const auto things = different_things(test, 1);
    if (test.skipped()) return;
    test.argument(1, test.chance(20) ? 0 : things[0]);
    test.set32(special_crate::team.at(ball), test.chance(50) ? 0 : team_at(1));
}

// One of the level's zones becomes a goal and the ball comes down in it. Not every level has zones
void put_in_a_goal(RoutineCase& test, u32 ball) {
    const u32 SENSORS = mem_read32(ra(0x8011A37Cu)), COUNT = mem_read16(ra(0x801197BCu));
    std::vector<u32> with_zones;
    for (u32 i = 0; i < COUNT; i++)
        if (sensor::zone_count(SENSORS + i * sensor::SIZE)) with_zones.push_back(SENSORS + i * sensor::SIZE);
    if (with_zones.empty()) return;
    const u32 goal = test.pick(with_zones);
    test.set32(sensor::mode.at(goal), sensor::GOAL);
    test.set16(sensor::on.at(goal), 1);
    test.set16(sensor::owner.at(goal), test.random(teams_in_battle()));
    test.set16(crate::x.at(ball), (u16)sensor::middle_x(goal));
    test.set16(crate::z.at(ball), (u16)sensor::middle_z(goal));
    if (test.chance(50)) test.set32(special_crate::last_goal.at(ball), goal);
}

// Falling or not, near an edge or a goal or not, its fuse lit or not
void a_ball_in_play(RoutineCase& test) {
    constexpr u32 SCRIPTED_MAP = 4;
    const u32 ball = the_ball(test);
    if (test.skipped()) return;
    const s32 most = test.chance(40) ? 7600 : 3000;
    test.set16(crate::x.at(ball), (u32)test.random_between(-most, most));
    test.set16(crate::z.at(ball), (u32)test.random_between(-most, most));
    test.set16(crate::y.at(ball), (u32)test.random_between(-1500, 100));
    test.set16(crate::speed_x.at(ball), (u32)test.random_between(-9000, 9000));
    test.set16(crate::speed_z.at(ball), (u32)test.random_between(-9000, 9000));
    test.set16(crate::speed_y.at(ball), test.chance(30) ? 0 : (u32)test.random_between(-3000, 14000));
    test.set32(crate::flags.at(ball), crate::BALL | (test.chance(70) ? crate::LIT : 0) | (test.chance(20) ? crate::PARACHUTE : 0));
    test.set32(crate::state.at(ball), test.pick({0u, 0u, crate::LOOSE, crate::LOOSE}));
    test.set32(special_crate::steps_left.at(ball), test.chance(25) ? 1 : 1 + test.random(75));
    constexpr u32 COLOURS = 8;
    const u32 its_team = team_at(test.random(teams_in_battle()));
    test.set32(team::colour.at(its_team), test.random(COLOURS));   // a mission's teams have their number's
    test.set32(special_crate::team.at(ball), test.chance(25) ? 0 : its_team);
    if (test.chance(30)) test.set32(special_crate::last_goal.at(ball), 0);
    if (test.chance(20)) test.set16(MAP, SCRIPTED_MAP);
    if (test.chance(40)) put_in_a_goal(test, ball);
    if (test.chance(30)) test.set16(setup::battle_type.at(MATCH_SETUP), setup::BOMB_BALL);
}

const RoutineTests tests("rules", {
    {"special_crate_record", ra(0x800EA678u), special_crate_record, ANSWERS, a_ball},
    {"special_crate_begin", ra(0x800EA6ACu), special_crate_begin, ANSWERS, a_free_place},
    {"special_crate_end", ra(0x800EA7A0u), special_crate_end, NO_ANSWER, a_ball_and_whether_all},
    {"special_crates_begin", ra(0x800EA830u), special_crates_begin, NO_ANSWER, nothing},
    {"special_crates_wait", ra(0x800EA898u), special_crates_wait, NO_ANSWER, nothing},
    {"special_crate_first", ra(0x800EA8A8u), special_crate_first, ANSWERS, nothing},
    {"special_crate_take", ra(0x800EA940u), special_crate_take, ANSWERS, an_empty_list},
    {"special_crate_free", ra(0x800EA980u), special_crate_free, NO_ANSWER, a_ball},
    {"special_crate_put", ra(0x800EA9A8u), special_crate_put, NO_ANSWER, a_place_and_a_time},
    {"special_crate_step", ra(0x800EAEA8u), special_crate_step, ANSWERS, a_ball_in_play},
    {"special_crate_time", ra(0x800EB270u), special_crate_time, ANSWERS, nothing},
    {"special_crate_team", ra(0x800EB2ACu), special_crate_team, ANSWERS, a_ball},
    {"special_crate_throw", ra(0x800EB2B8u), special_crate_throw, NO_ANSWER, a_ball_to_throw},
    {"special_crate_set_holder", ra(0x800EB2E4u), special_crate_set_holder, NO_ANSWER, a_ball_and_a_holder},
    {"special_crate_tell_minds", ra(0x800EB754u), special_crate_tell_minds, NO_ANSWER, a_ball},
});

}
