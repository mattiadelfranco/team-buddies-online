// mode_deeds_test.cpp - test harness: the cases on which the routines of mode_deeds.cpp are compared with the game's own
// (routine_test.h). The rules are the battle's own, and ask for things that are in it.
#include "game/battle/rules/rule_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "routine_test.h"
#include "game/battle/memory/team_table.h"

namespace {

const u32 SETUP = ra(0x8004B394u);
const u32 CRATE_ZONES = ra(0x80119C28u), CRATE_ZONE_COUNT = ra(0x80119C24u);
const u32 CRATE_LIST = ra(0x8011603Cu);
const u32 UNIT_TYPES = ra(0x80119B00u), TYPE_COUNT = 62;
const u32 GROUP_COUNT = ra(0x800C04B8u);
const u32 PLACED_LIST = ra(0x8010E6DCu);             // of the units of the level's own (game_list), which are at NPC_UNITS
constexpr u32 NPC_SIZE = 904;
const u32 SENSORS = ra(0x8011A37Cu), SENSOR_COUNT = ra(0x801197BCu);
const u32 RULES = ra(0x8011A384u), RULE_COUNT = ra(0x8011A380u);

u32 any_sensor(RoutineCase& test) { return mem_read32(SENSORS) + test.random(mem_read16(SENSOR_COUNT)) * sensor::SIZE; }
u32 rule_at(u32 place) { return mem_read32(RULES) + place * rule::SIZE; }

// One of the level's rules, 0 when it has none
u32 any_rule(RoutineCase& test) {
    const u32 count = mem_read16(RULE_COUNT);
    if (!count) {
        test.skip();
        return 0;
    }
    const u32 one = rule_at(test.random(count));
    test.argument(0, one);
    return one;
}

void any_crate_zones(RoutineCase& test, u32 some_rule, u32 count) {
    const u32 zones = mem_read16(CRATE_ZONE_COUNT);
    if (!zones) return test.skip();
    test.set16(rule::crate_zone_count.at(some_rule), count | rule::place_unit_count(some_rule) << 8);
    for (u32 i = 0; i < count; i++)
        test.set32(rule::crate_zones.at(some_rule, i), mem_read32(CRATE_ZONES) + test.random(zones) * zone::SIZE);
}

void rule_and_half_tiles(RoutineCase& test) {
    const u32 some_rule = any_rule(test);
    if (test.skipped()) return;
    any_crate_zones(test, some_rule, test.random(3));
    test.argument(1, test.random(128));
    test.argument(2, test.random(128));
}

void rule_of_crate_zones(RoutineCase& test) {
    const u32 some_rule = any_rule(test);
    if (test.skipped()) return;
    any_crate_zones(test, some_rule, test.random(3));
    test.set32(rule::mode.at(some_rule), test.random(2));
}

void rule_and_lost_thing(RoutineCase& test) {
    const u32 some_rule = any_rule(test);
    const auto things = different_things(test, 3);
    if (test.skipped()) return;
    test.argument(1, things[0]);
    test.set16(rule::object_count.at(some_rule), test.random(3) | test.random(3) << 8);
    for (u32 i = 0; i < 2; i++) {
        test.set32(rule::objects.at(some_rule, i), things[test.random(3)]);
        test.set32(rule::vehicles.at(some_rule, i), things[test.random(3)]);
    }
}

// ---------------------------------------------------------------- units and vehicles
std::vector<u32> types_in_battle() {
    std::vector<u32> found;
    for (u32 type = 0; type < TYPE_COUNT; type++) {
        const u32 numbers = mem_read32(UNIT_TYPES + type * 4);
        if (numbers && unit_type::in_battle(numbers)) found.push_back(type);
    }
    return found;
}

std::vector<u32> all_units() {
    std::vector<u32> found;
    for (u32 number = 0; number < mem_read16(GROUP_COUNT); number++) {
        const u32 group = team_at(number), members = team::members.at(group);
        for (u32 place = game_list::first(members); place != game_list::END; place = game_list::next(members, place))
            found.push_back(team::units(group, place));
    }
    return found;
}

// No battle has the enemy whom the story's units come out of a vehicle with: it is made up, the only unit of the level's own,
// and something else of the battle is its vehicle
void any_bringer(RoutineCase& test) {
    constexpr u32 WHO_BRINGS_THEM = 8;
    const u32 numbers = mem_read32(UNIT_TYPES + test.pick(types_in_battle()) * 4);
    const auto things = different_things(test, 1);
    if (test.skipped()) return;
    const u32 place = NPC_PLACES - 1, bringer = NPC_UNITS + place * NPC_SIZE;   // the last: the units that come take others
    test.set32(game_list::first.at(PLACED_LIST), place);
    test.set16(unit::list_place.at(bringer), place);
    test.set32(unit::type.at(bringer), numbers);
    test.set32(unit_type::number.at(numbers), WHO_BRINGS_THEM);
    test.set32(unit::vehicle.at(bringer), test.chance(70) ? things[0] : 0);
}

void set_sent(RoutineCase& test, u32 sent, u32 type) {
    test.set16(rule_sends::type.at(sent), type);
    test.set16(rule_sends::count.at(sent), test.random(3));
    const u32 place = sent + rule_sends::PLACE;
    test.set16(position::x.at(place), (u32)test.random_between(-14000, 14000));
    test.set16(position::y.at(place), (u32)test.random_between(-900, 0));
    test.set16(position::z.at(place), (u32)test.random_between(-14000, 14000));
}

void rule_that_sends_units(RoutineCase& test) {
    constexpr u32 MAP_OUT_OF_A_VEHICLE = 4, MAP_ONE_ROUND = 23;
    const u32 some_rule = any_rule(test);
    const auto types = types_in_battle();
    if (test.skipped() || types.empty()) return test.skip();
    test.set16(rule::unit_count.at(some_rule), test.random(3));
    test.set16(rule::crate_zone_count.at(some_rule), rule::crate_zone_count(some_rule) | test.random(3) << 8);
    for (u32 i = 0; i < 2; i++) {
        test.set16(rule::unit_types.at(some_rule, i), test.pick(types));
        test.set16(rule::unit_counts.at(some_rule, i), test.random(3));
        set_sent(test, rule::units_sent(some_rule, i), test.pick(types));
    }
    if (test.chance(30)) test.set32(team::alive.at(team_at(test.random(2))), 4);   // no room for more in that one
    const u32 map = test.pick({6u, MAP_ONE_ROUND, MAP_OUT_OF_A_VEHICLE});
    test.set16(setup::map.at(SETUP), map);
    if (map == MAP_OUT_OF_A_VEHICLE) any_bringer(test);
}

void rule_that_brings_vehicles(RoutineCase& test) {
    constexpr u32 VEHICLE_NUMBERS = 84;
    const u32 some_rule = any_rule(test);
    if (test.skipped()) return;
    test.set16(rule::sent_vehicle_count.at(some_rule), test.random(3) | rule::condition_count(some_rule) << 8);
    for (u32 i = 0; i < 2; i++) set_sent(test, rule::vehicles_sent(some_rule, i), test.random(VEHICLE_NUMBERS));
}

void unit_to_take_away(RoutineCase& test) {
    const std::vector<u32> units = all_units();
    if (units.empty()) return test.skip();
    const u32 one = test.pick(units);
    test.argument(1, one);
    if (test.chance(20)) test.set32(thing::link.at(one), thing::NOT_LINKED);
}

void rule_with_black_crates(RoutineCase& test) {
    constexpr u32 TOYS_IN_BLACK = 9;
    const u32 some_rule = any_rule(test);
    if (test.skipped()) return;
    const u32 state = test.chance(80) ? (u32)rule::DONE : test.random(8);
    test.set16(rule::unit_count.at(some_rule), rule::unit_count(some_rule) | state << 8);
    test.set16(rule::black_crate_count.at(some_rule), test.random(3));
    for (u32 i = 0; i < 2; i++) {
        const u32 falls = rule::black_crate(some_rule, i);
        test.set16(rule_drops::x.at(falls), (u32)test.random_between(-14000, 14000));
        test.set16(rule_drops::y.at(falls), (u32)-4000);
        test.set16(rule_drops::z.at(falls), (u32)test.random_between(-14000, 14000));
        test.set16(rule_drops::pick.at(falls), test.random(TOYS_IN_BLACK));
    }
    if (test.chance(20)) test.set32(game_list::used.at(CRATE_LIST), crates_most());
}

void rule_with_objects(RoutineCase& test) {
    const u32 some_rule = any_rule(test);
    const auto things = different_things(test, 2);
    if (test.skipped()) return;
    test.set16(rule::object_count.at(some_rule), test.random(3) | rule::vehicle_count(some_rule) << 8);
    for (u32 i = 0; i < 2; i++) test.set32(rule::objects.at(some_rule, i), things[i]);
}

// ---------------------------------------------------------------- the zones that belong to a team
// Some of the rules switch or paint something of the scenery for a zone
void rules_about(RoutineCase& test, u32 a_zone) {
    for (u32 i = 0; i < 4; i++) {
        const u32 one = rule_at(test.random(mem_read16(RULE_COUNT)));
        if (!rule::condition_count(one)) continue;
        const u32 asks = rule::conditions(one, test.random(rule::condition_count(one)));
        test.set32(rule::mode.at(one), test.pick({(u32)rule::OBJECTS_ON, (u32)rule::OBJECTS_OFF, (u32)rule::PAINT_OBJECTS}));
        test.set32(condition::sensor_a.at(asks), a_zone);
        test.set32(rule::points_zone.at(one), test.chance(70) ? a_zone : 0);
        test.set16(rule::object_count.at(one), rule::vehicle_count(one) << 8);
    }
    test.set16(sensor::owner.at(a_zone), (u32)test.random_between(-1, 3));
}

void rule_and_zone(RoutineCase& test) {
    any_rule(test);
    if (test.skipped()) return;
    const u32 a_zone = any_sensor(test);
    test.argument(1, a_zone);
    rules_about(test, a_zone);
}

void two_teams(RoutineCase& test) {
    any_rule(test);
    if (test.skipped()) return;
    test.argument(0, (u32)test.random_between(-1, 3));
    test.argument(1, (u32)test.random_between(-1, 3));
    rules_about(test, any_sensor(test));
}

// Each rule about the scenery says whose a zone is, as the game expects
void first_zones(RoutineCase& test) {
    any_rule(test);
    if (test.skipped()) return;
    for (u32 i = 0; i < mem_read16(RULE_COUNT); i++) {
        const u32 one = rule_at(i);
        if (!rule::condition_count(one)) {
            test.set32(rule::mode.at(one), rule::SEND_UNITS);
            continue;
        }
        const u32 whose = rule::conditions(one, 0);
        test.set32(rule::mode.at(one), test.pick({(u32)rule::OBJECTS_ON, (u32)rule::OBJECTS_OFF, (u32)rule::START_CRATE_ZONE}));
        test.set16(rule::crate_zone_count.at(one), 0);
        test.set16(rule::object_count.at(one), rule::vehicle_count(one) << 8);
        test.set32(condition::operation.at(whose), condition::ZONE_BELONGS_TO);
        test.set32(condition::sensor_a.at(whose), any_sensor(test));
        test.set32(condition::value.at(whose), (u32)test.random_between(-1, 3));
    }
}

void any_modes(RoutineCase& test, u32 mode) {
    for (u32 i = 0; i < 6; i++) {
        const u32 one = any_sensor(test);
        test.set32(sensor::mode.at(one), test.chance(70) ? mode : test.random(9));
        test.set16(sensor::owner.at(one), (u32)test.random_between(-1, 3));
        test.set16(sensor::zone_count.at(one), test.random(3));
        test.set16(sensor::middle_x.at(one), (u32)test.random_between(-16000, 16000));
        test.set16(sensor::middle_z.at(one), (u32)test.random_between(-16000, 16000));
    }
}
void place_and_teams(RoutineCase& test) {
    const auto things = different_things(test, 1);
    if (test.skipped()) return;
    const u32 mode = test.random(9);
    test.argument(0, things[0] + thing::POSITION);
    test.argument(1, mode);
    test.argument(2, (u32)test.random_between(-1, 3));
    test.argument(3, (u32)test.random_between(-1, 3));
    any_modes(test, mode);
}
void mode_and_team(RoutineCase& test) {
    const u32 mode = test.random(9);
    test.argument(0, mode);
    test.argument(1, (u32)test.random_between(-1, 3));
    any_modes(test, mode);
}

const RoutineTests tests("rules", {
    {"mode_nearest_crate_zone", ra(0x800EE510u), mode_nearest_crate_zone, ANSWERS, rule_and_half_tiles},
    {"mode_switch_crate_zones", ra(0x800EEA04u), mode_switch_crate_zones, NO_ANSWER, rule_of_crate_zones},
    {"mode_rule_forget", ra(0x800EE648u), mode_rule_forget, NO_ANSWER, rule_and_lost_thing},
    {"mode_send_units", ra(0x800EEB08u), mode_send_units, NO_ANSWER, rule_that_sends_units},
    {"mode_bring_vehicles", ra(0x800EEEC0u), mode_bring_vehicles, NO_ANSWER, rule_that_brings_vehicles},
    {"mode_take_unit_away", ra(0x800EF110u), mode_take_unit_away, ANSWERS, unit_to_take_away},
    {"mode_drop_black_crates", ra(0x800EF270u), mode_drop_black_crates, NO_ANSWER, rule_with_black_crates},
    {"mode_paint_for_nobody", ra(0x800EF93Cu), mode_paint_for_nobody, NO_ANSWER, rule_with_objects},
    {"mode_show_owner", ra(0x800ED928u), mode_show_owner, NO_ANSWER, rule_and_zone},
    {"mode_hand_zones_over", ra(0x800EDA7Cu), mode_hand_zones_over, NO_ANSWER, two_teams},
    {"mode_give_first_zones", ra(0x800EDB50u), mode_give_first_zones, NO_ANSWER, first_zones},
    {"mode_nearest_zone_of", ra(0x800EBF5Cu), mode_nearest_zone_of, ANSWERS, place_and_teams},
    {"mode_count_not_of", ra(0x800EC094u), mode_count_not_of, ANSWERS, mode_and_team},
});

}  // namespace
