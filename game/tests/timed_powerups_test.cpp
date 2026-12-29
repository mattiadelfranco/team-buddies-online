// timed_powerups_test.cpp - test harness: the cases on which the routines of timed_powerups.cpp and level_start.cpp are
// compared with the game's own (routine_test.h). The places and the timers are made up, in records of the battle's things.
#include "game/battle/items/powerup_routines.h"
#include "game/battle/map/level_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "routine_test.h"

namespace {

const u32 PLACE_COUNT = ra(0x800BC218u), PLACES = ra(0x800BC21Cu);
const u32 TIMER_COUNT = ra(0x800BC220u), TIMERS = ra(0x800BC224u);
const u32 STOPPED = ra(0x800BC23Cu), CLOCK = ra(0x800BFEF8u);
constexpr u32 MOST_PLACES = 10, MOST_TIMERS = 3;

void as_the_level_says(RoutineCase&) {}

void set_places(RoutineCase& test, u32 places) {
    test.set32(PLACE_COUNT, test.random(MOST_PLACES + 1));
    test.set32(PLACES, places);
    for (u32 i = 0; i < MOST_PLACES; i++) {
        test.set16(powerup_place::x.at(places + i * powerup_place::SIZE), (u32)test.random_between(-6000, 6000));
        test.set16(powerup_place::z.at(places + i * powerup_place::SIZE), (u32)test.random_between(-6000, 6000));
    }
}

void any_settings(RoutineCase& test) {
    const auto things = different_things(test, 3);
    if (test.skipped()) return;
    const u32 rows = things[0], toys = things[1];
    set_places(test, things[2]);
    const u32 count = test.random(MOST_TIMERS + 1);
    test.argument(0, count);
    test.argument(1, rows);
    test.argument(2, toys);
    u32 toy = 0;
    for (u32 i = 0; i < count; i++) {
        const u32 row = rows + i * timer_row::SIZE;
        const u32 toy_count = test.random(5);
        test.set32(timer_row::once.at(row), test.random(2));
        test.set32(timer_row::every.at(row), test.random(200));
        test.set32(timer_row::starts.at(row), test.random(100));
        test.set32(timer_row::ends.at(row), test.random(500));
        test.set32(timer_row::place_count.at(row), test.random(4));
        test.set32(timer_row::toy_count.at(row), toy_count);
        for (u32 end = toy + toy_count; toy < end; toy++) test.set32(toys + toy * 4, test.random(20));
    }
}

void any_timers(RoutineCase& test) {
    const auto things = different_things(test, 3);
    if (test.skipped()) return;
    const u32 count = test.random(3), clock = test.random(300);
    set_places(test, things[2]);
    test.set32(TIMER_COUNT, count);
    test.set32(TIMERS, things[0]);
    test.set32(CLOCK, clock);
    test.set32(STOPPED, test.chance(5));
    for (u32 i = 0; i < count; i++) {
        const u32 timer = things[0] + i * powerup_timer::SIZE;
        const u32 starts = test.chance(50) ? 0 : clock + 1 + (u32)test.random_between(-2, 2), every = 1 + test.random(20);
        const u32 toy_count = test.random(4), place_count = test.random(4);
        test.set32(powerup_timer::toy_count.at(timer), toy_count);
        test.set32(powerup_timer::place_count.at(timer), place_count);
        for (u32 toy = 0; toy < toy_count; toy++) test.set32(powerup_timer::toys.at(timer, toy), test.random(20));
        for (u32 place = 0; place < place_count; place++)
            test.set32(powerup_timer::places.at(timer, place), things[2] + test.random(MOST_PLACES) * powerup_place::SIZE);
        test.set32(powerup_timer::every.at(timer), every);
        test.set32(powerup_timer::steps_since.at(timer), test.chance(60) ? every : test.random(every));
        test.set32(powerup_timer::starts.at(timer), starts);
        test.set32(powerup_timer::ends.at(timer), test.pick({0u, starts, clock, clock + 1, clock + 50}));
    }
}

void any_powerups(RoutineCase& test) {
    constexpr u32 MOST = 12;
    const auto things = different_things(test, 1);
    if (test.skipped()) return;
    const u32 count = test.random(MOST + 1);
    test.argument(0, things[0]);
    test.set32(things[0], count);
    for (u32 i = 0; i < 2 * count; i++) test.set32(things[0] + 4 + i * 4, test.random(200));
}

const RoutineTests tests("rules", {
    {"timed_powerups_begin", ra(0x80083C14u), timed_powerups_begin, NO_ANSWER, as_the_level_says},
    {"timed_powerups_read", ra(0x8008397Cu), timed_powerups_read, NO_ANSWER, any_settings},
    {"timed_powerups_step", ra(0x80083C40u), timed_powerups_step, NO_ANSWER, any_timers},
    {"level_powerups_read", ra(0x800835C0u), level_powerups_read, NO_ANSWER, any_powerups},
});

}
