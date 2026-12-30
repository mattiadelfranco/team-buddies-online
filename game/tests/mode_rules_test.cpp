// mode_rules_test.cpp - test harness: the cases on which the routines of mode_rules.cpp are compared with the game's own
// (routine_test.h). They try what no level of the disc asks for: every operation on every sensor, every kind of sensor
// on every unit. The records are the battle's own, with what the routine reads drawn at random.
#include "game/battle/rules/rule_routines.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "routine_test.h"
#include "game/battle/memory/team_table.h"

namespace {

const u32 A_LIST = PORT_RAM + 0x7A000;                // nothing uses it
const u32 SENSORS = ra(0x8011A37Cu), SENSOR_COUNT = ra(0x801197BCu);
const u32 RULES = ra(0x8011A384u), RULE_COUNT = ra(0x8011A380u);
const u32 ENDINGS = ra(0x801197F0u), ENDING_COUNT = ra(0x801197F4u);
const u32 VEHICLE_LIST = ra(0x8011736Cu), VEHICLES = ra(0x80117EF4u), VEHICLE_SIZE = ra(0x8011A38Cu);
const u32 ITEM_LIST = ra(0x800B5874u);
const u32 GROUP_COUNT = ra(0x800C04B8u);
constexpr u32 SENSOR_MODES = 9, KINDS_OF_WHO = 4, TEAMS_OF_A_BATTLE = 4, OTHER_TYPES = 0x40;

using Records = std::vector<u32>;

Records records(u32 first, u32 how_many, u32 size) {
    Records found;
    for (u32 i = 0; i < how_many; i++) found.push_back(first + i * size);
    return found;
}
Records sensors() { return records(mem_read32(SENSORS), mem_read16(SENSOR_COUNT), sensor::SIZE); }
Records rules() { return records(mem_read32(RULES), mem_read16(RULE_COUNT), rule::SIZE); }
Records endings() { return records(mem_read32(ENDINGS), mem_read16(ENDING_COUNT), ending::SIZE); }

Records in_list(u32 some_list, u32 first, u32 size) {
    Records found;
    for (u32 place = game_list::first(some_list); place != game_list::END; place = game_list::next(some_list, place))
        found.push_back(first + place * size);
    return found;
}
Records vehicles() { return in_list(VEHICLE_LIST, mem_read32(VEHICLES), mem_read32(VEHICLE_SIZE)); }
Records items() { return in_list(ITEM_LIST, ITEM_UNITS, item::SIZE); }

Records conditions() {
    Records found;
    for (const u32 some_ending : endings())
        for (u32 i = 0; i < ending::condition_count(some_ending); i++) found.push_back(ending::conditions(some_ending, i));
    for (const u32 some_rule : rules())
        for (u32 i = 0; i < rule::condition_count(some_rule); i++) found.push_back(rule::conditions(some_rule, i));
    return found;
}

Records units() {
    Records found;
    for (const u32 some_team : records(TEAM_TABLE, mem_read16(GROUP_COUNT), team::SIZE)) {
        const u32 members = team::members.at(some_team);
        for (u32 place = game_list::first(members); place != game_list::END; place = game_list::next(members, place))
            found.push_back(team::units(some_team, place));
    }
    return found;
}

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}

// Mostly a small number, so that two of them are often equal; now and then any that fits
u32 count(RoutineCase& test) { return test.chance(10) ? test.random(65536) : test.random(6); }

// What a sensor has measured so far, and whether it is on
void any_measure(RoutineCase& test, u32 some_sensor) {
    set(test, sensor::teams_in, some_sensor, count(test));
    set(test, sensor::vehicles_in, some_sensor, count(test));
    set(test, sensor::count, some_sensor, count(test));
    set(test, sensor::teams_met, some_sensor, test.random(1u << TEAMS_OF_A_BATTLE));
    set(test, sensor::on, some_sensor, test.chance(20) ? 0 : (u32)test.random_between(-2, 5));
    set(test, sensor::taken, some_sensor, test.random(2));
    set(test, sensor::taken_before, some_sensor, test.random(2));
    set(test, sensor::total_before, some_sensor, count(test));
    set(test, sensor::owner, some_sensor, (u32)test.random_between(-1, TEAMS_OF_A_BATTLE - 1));
    set(test, sensor::flags, some_sensor, test.random(4));
}

// What a sensor looks for; `type` is that of the thing it is about to be shown, so that it is often one of them
void any_search(RoutineCase& test, u32 some_sensor, u32 type) {
    const auto any_type = [&] { return test.chance(40) ? type : test.random(OTHER_TYPES); };
    set(test, sensor::mode, some_sensor, test.chance(5) ? (u32)sensor::NOTHING : test.random(SENSOR_MODES));
    set(test, sensor::who, some_sensor, test.random(KINDS_OF_WHO));
    set(test, sensor::types_listed, some_sensor, test.random(4));
    set(test, sensor::teams_listed, some_sensor, (u32)test.random_between(-1, 4));
    set(test, sensor::vehicles_listed, some_sensor, test.random(3));
    set(test, sensor::items_listed, some_sensor, test.random(3));
    for (u32 i = 0; i < 4; i++) test.set16(sensor::types.at(some_sensor, i), any_type());
    for (u32 i = 0; i < 4; i++) test.set16(sensor::teams.at(some_sensor, i), test.random(mem_read16(GROUP_COUNT)));
    for (u32 i = 0; i < 2; i++) test.set16(sensor::vehicles.at(some_sensor, i), any_type());
    for (u32 i = 0; i < 2; i++) test.set16(sensor::items.at(some_sensor, i), any_type());
}

// The units it has counted already, as many as it has room for once one more is counted
void any_units_inside(RoutineCase& test, u32 some_sensor) {
    const Records all = units();
    const u32 inside = test.random(sensor::UNIT_PLACES);
    set(test, sensor::units_in, some_sensor, inside);
    const bool one_unit_only = test.chance(30);
    const u32 first = test.pick(all);
    for (u32 i = 0; i < inside; i++) test.set32(sensor::units.at(some_sensor, i), one_unit_only ? first : test.pick(all));
    set(test, sensor::strength, some_sensor, (u32)test.random_between(-20, 20));
}

void any_condition(RoutineCase& test) {
    const u32 some_condition = test.pick(conditions());
    const u32 a = test.pick(sensors()), b = test.pick(sensors());
    test.argument(0, some_condition);
    any_measure(test, a);
    if (b != a) any_measure(test, b);
    set(test, condition::sensor_a, some_condition, a);
    set(test, condition::sensor_b, some_condition, b);
    set(test, condition::operation, some_condition, test.random(condition::OPERATIONS + 3));   // and a few that do not exist
    const bool wild = test.chance(10);
    set(test, condition::value, some_condition, (u32)(wild ? test.random_between(-70000, 70000) : test.random_between(-1, 10)));
    set(test, condition::always_true, some_condition, test.chance(10) ? 1 : 0);
}

void any_sensor(RoutineCase& test, u32 type) {
    const u32 some_sensor = test.pick(sensors());
    test.argument(0, some_sensor);
    any_measure(test, some_sensor);
    any_search(test, some_sensor, type);
    any_units_inside(test, some_sensor);
}

void sensor_and_unit(RoutineCase& test) {
    const u32 some_unit = test.pick(units());
    any_sensor(test, mem_read16(unit::type(some_unit)));
    test.argument(1, some_unit);
    set(test, unit::control, some_unit, test.random(3));
    set(test, unit::held_by, some_unit, test.chance(20) ? some_unit : 0);
    set(test, unit::body_flags, some_unit, test.random(16));
    if (test.chance(30)) test.set32(unit::type(some_unit), test.pick({0x22u, 0x35u}));   // the two types sensors treat apart
}

void sensor_and_vehicle(RoutineCase& test) {
    const Records all = vehicles();
    if (all.empty()) return test.skip();
    const u32 some_vehicle = test.pick(all);
    any_sensor(test, vehicle_type::number(vehicle::type(some_vehicle)));
    test.argument(1, some_vehicle);
    set(test, vehicle::riders, some_vehicle, count(test));
}

void sensor_and_item(RoutineCase& test) {
    const Records all = items();
    if (all.empty()) return test.skip();
    const u32 some_item = test.pick(all);
    any_sensor(test, mem_read16(item::type(some_item)));
    test.argument(1, some_item);
}

// a sensor that looks at all there is: for a type that some unit, vehicle or item has
void sensor_alone(RoutineCase& test) {
    const Records all_vehicles = vehicles(), all_items = items();
    u32 type = mem_read16(unit::type(test.pick(units())));
    if (!all_vehicles.empty() && test.chance(30)) type = vehicle_type::number(vehicle::type(test.pick(all_vehicles)));
    else if (!all_items.empty() && test.chance(30)) type = mem_read16(item::type(test.pick(all_items)));
    any_sensor(test, type);
}

// A sensor and a type it may look for
void sensor_and_type(RoutineCase& test) {
    const u32 type = mem_read16(unit::type(test.pick(units())));
    any_sensor(test, type);
    test.argument(1, type);
}

// A unit's place, with some zones laid round it.
void place_in_zones(RoutineCase& test) {
    const u32 some_unit = test.pick(units());
    const s32 x = (thing::x(some_unit) + MAP_HX) / 256, z = (thing::z(some_unit) + MAP_HZ) / 256;
    u32 room = 2;                                  // zones it is in at most: the game's has no place of its own for a third
    for (const u32 some_sensor : sensors()) {
        const bool around = room && test.chance(40);
        set(test, sensor::on, some_sensor, test.chance(30) ? 0 : (u32)test.random_between(-1, 2));
        set(test, sensor::mode, some_sensor, test.random(3));
        if (!around) continue;
        room--;
        set(test, sensor::zone_count, some_sensor, test.random(5));
        for (u32 i = 0; i < 4; i++) {
            test.set16(sensor::zone_left.at(some_sensor, i), (u32)(x - test.random_between(-1, 3)));
            test.set16(sensor::zone_right.at(some_sensor, i), (u32)(x + test.random_between(-1, 3)));
            test.set16(sensor::zone_top.at(some_sensor, i), (u32)(z - test.random_between(-1, 3)));
            test.set16(sensor::zone_bottom.at(some_sensor, i), (u32)(z + test.random_between(-1, 3)));
        }
    }
    test.argument(0, some_unit + thing::POSITION);
    test.argument(1, A_LIST);
}

// Some of the sensors as they never were, so that rules start and endings hold
void any_moment(RoutineCase& test) {
    for (const u32 some_sensor : sensors())
        if (test.chance(50)) any_measure(test, some_sensor);
    for (const u32 some_condition : conditions())
        if (test.chance(30)) set(test, condition::always_true, some_condition, 1);
}

const RoutineTests tests("rules", {
    {"mode_condition", ra(0x80072528u), mode_condition, ANSWERS, any_condition},
    {"mode_count_vehicle", ra(0x800ECC2Cu), mode_count_vehicle, NO_ANSWER, sensor_and_vehicle},
    {"mode_count_vehicles", ra(0x800EC4F4u), mode_count_vehicles, NO_ANSWER, sensor_alone},
    {"mode_count_item", ra(0x800ECCACu), mode_count_item, NO_ANSWER, sensor_and_item},
    {"mode_count_items", ra(0x800EC59Cu), mode_count_items, NO_ANSWER, sensor_alone},
    {"mode_zones_at", ra(0x800EC824u), mode_zones_at, ANSWERS, place_in_zones},
    {"mode_sensor_takes_type", ra(0x800ECE48u), mode_sensor_takes_type, ANSWERS, sensor_and_type},
    {"mode_rules", ra(0x800ED5D8u), mode_rules, NO_ANSWER, any_moment},
});

}  // namespace
