// level_layout_test.cpp - test harness: the cases on which level_layout.cpp is compared with the game's own routines
// (routine_test.h). The levels' settings are gone once a battle has begun: a case makes some of its own.
#include "game/battle/map/level_routines.h"
#include "ai_test.h"
#include "game/battle/map/level_parts.h"
#include "routine_test.h"
#include "game/battle/teams/teams.h"

using ai_test::set;

namespace {

const u32 LEVEL_FILE = ra(0x800C04F8u);              // -> where each part of the level begins, from the start of the file
const u32 GOALS = ra(0x80119AECu);                   // -> the memory for goals, whose last places no battle comes to
constexpr u32 MOST_ZONES = 4, TOYS = 84;

u32 spare_memory() {
    constexpr u32 PLACES = 60;
    return mem_read32(GOALS) + (mind_places() - PLACES) * goal::SIZE;
}

void a_zone_row(RoutineCase& test, u32 row) {
    for (u32 colour = 0; colour < zone::COLOURS; colour++) {
        const u32 from = test.chance(50) ? 0 : test.random(500);
        test.set32(zone_row::at_first.at(row, colour), test.chance(50) ? 0 : test.random(8));
        test.set32(zone_row::from.at(row, colour), from);
        test.set32(zone_row::to.at(row, colour), test.chance(50) ? 0 : from + test.random(3000));
        test.set32(zone_row::pause.at(row, colour), test.random(300));
        test.set32(zone_row::most.at(row, colour), test.random(8));
    }
}

void zones_of_a_map(RoutineCase& test) {
    const u32 rows = spare_memory(), first = test.random(2);
    for (u32 i = 0; i < first + MOST_ZONES; i++) a_zone_row(test, rows + i * zone_row::SIZE);
    test.argument(0, test.random(MOST_ZONES + 1));
    test.argument(1, first);
    test.argument(2, rows);
}

void hidden_toys(RoutineCase& test, u32 row) {
    for (u32 i = 0; i < level_row::hidden_toys.count; i++)
        test.set16(level_row::hidden_toys.at(row, i), test.chance(30) ? (u32)level_row::NO_TOY : test.random(TOYS));
}

void a_row_with_toys(RoutineCase& test) {
    test.argument(0, spare_memory());
    hidden_toys(test, spare_memory());
}

void some_places(RoutineCase& test) {
    const u32 file = mem_read32(LEVEL_FILE), part = spare_memory();
    test.set32(file + level_part::PLACES, part - file);
    test.set32(part, test.random(6));
}

void settings_of_the_levels(RoutineCase& test) {
    constexpr u32 MAPS = 3, TIMERS = 3, TOYS_OF_TIMERS = 6;
    const u32 file = spare_memory(), map = test.random(MAPS);
    // the number of maps says where all the rest is: it is there before the game's routine asks, and the case puts it back
    const u32 row = level_settings::row(file, map), counts = level_settings::row(file, MAPS);
    const u32 timers = counts + 8, toys = timers + TIMERS * timer_row::SIZE, zones = toys + TOYS_OF_TIMERS * 4 + 4;
    test.set16(level_settings::map_count.at(file), MAPS);
    test.set32(level_settings::timer_count.at(counts), TIMERS);
    test.set32(level_settings::toy_count.at(counts), TOYS_OF_TIMERS);
    for (u32 i = 0; i < level_row::SIZE; i += 4) test.set32(row + i, test.random(1000));
    test.set32(level_row::cold_limit.at(row), test.chance(10) ? (u32)-100 : (u32)test.random_between(-150, 60));
    test.set32(level_row::pause.at(row), test.random(8));
    test.set32(level_row::timer_count.at(row), test.random(3));
    test.set32(level_row::first_timer.at(row), test.random(2));
    test.set32(level_row::zone_count.at(row), test.random(MOST_ZONES));
    test.set32(level_row::first_zone.at(row), test.random(2));
    hidden_toys(test, row);
    for (u32 i = 0; i < TIMERS; i++) {
        const u32 timer = timers + i * timer_row::SIZE;
        for (u32 word = 0; word < timer_row::SIZE; word += 4) test.set32(timer + word, test.random(100));
        test.set32(timer_row::once.at(timer), test.random(2));
        test.set32(timer_row::place_count.at(timer), test.random(3));
        test.set32(timer_row::first_toy.at(timer), i * 2);
        test.set32(timer_row::toy_count.at(timer), test.random(3));
    }
    for (u32 i = 0; i < TOYS_OF_TIMERS; i++) test.set32(toys + i * 4, test.random(TOYS));
    for (u32 i = 0; i < MOST_ZONES + 1; i++) a_zone_row(test, zones + i * zone_row::SIZE);
    test.argument(0, map);
    test.argument(1, file);
}

void a_world(RoutineCase& test) {
    test.argument(0, test.random(9));
}

const RoutineTests tests("battle", {
    {"level_lay_out", ra(0x800702F4u), level_lay_out, NO_ANSWER, settings_of_the_levels},
    {"crate_zone_rows_read", ra(0x8007057Cu), crate_zone_rows_read, NO_ANSWER, zones_of_a_map},
    {"level_hidden_toys_read", ra(0x800713B4u), level_hidden_toys_read, NO_ANSWER, a_row_with_toys},
    {"level_places_choose", ra(0x800717A0u), level_places_choose, NO_ANSWER, some_places},
    {"level_backdrop_begin", ra(0x80097090u), level_backdrop_begin, NO_ANSWER, a_world},
});

}  // namespace
