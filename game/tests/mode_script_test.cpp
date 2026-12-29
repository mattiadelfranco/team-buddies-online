// mode_script_test.cpp - test harness: the cases on which the routines of mode_lists.cpp, mode_script.cpp and mode_load.cpp are
// compared with the game's own (routine_test.h). A script is made up for each case, in the record of a thing that is in the battle.
#include "game/battle/rules/rule_routines.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "ai_test.h"
#include "routine_test.h"

namespace {

const u32 SETUP = ra(0x8004B394u);
const u32 SCENERY = ra(0x800BB40Cu), SCENERY_COUNT = ra(0x800BE000u);
const u32 LIMIT_CONDITION = ra(0x801197FCu);

struct Records {
    u32 list, count, first, size;
    u32 any(RoutineCase& test) const { return mem_read32(first) + test.random(mem_read16(count)) * size; }
};
const Records CONDITIONS{ra(0x80119788u), ra(0x801197A0u), ra(0x8011A378u), condition::SIZE};
const Records SENSORS{ra(0x801197A4u), ra(0x801197BCu), ra(0x8011A37Cu), sensor::SIZE};
const Records RULES{ra(0x801197C0u), ra(0x8011A380u), ra(0x8011A384u), rule::SIZE};
const Records ENDINGS{ra(0x801197D8u), ra(0x801197F4u), ra(0x801197F0u), ending::SIZE};

void any_mission(RoutineCase& test) {
    test.set16(setup::battle_type.at(SETUP), test.random(5));
    if (test.chance(50)) test.set16(setup::map.at(SETUP), test.pick({29u, 30u, 45u}));
}
// Only there the game's own records of the vehicles have room for the boss, as the port's have in every battle
void mission_of_boss(RoutineCase& test) { test.set16(setup::map.at(SETUP), 30); }

// ---------------------------------------------------------------- the lists
void few(RoutineCase& test) { test.argument(0, test.random(5) + test.pick({0u, 0x10000u})); }
void as_it_is(RoutineCase&) {}

template <const Records& records> void one_place_free(RoutineCase& test) {
    if (game_list::full(records.list)) test.set32(game_list::used.at(records.list), game_list::used(records.list) - 1);
}
void any_limit(RoutineCase& test) {
    one_place_free<SENSORS>(test);
    one_place_free<CONDITIONS>(test);
    one_place_free<ENDINGS>(test);
    any_mission(test);
}
template <const Records& records> void any_one(RoutineCase& test) {
    if (!mem_read16(records.count)) return test.skip();
    test.argument(0, records.any(test));
    test.argument(1, test.random(4));
}
template <const Records& records> void maybe_empty(RoutineCase& test) {
    const u32 what = test.random(10);
    if (what == 0) test.set16(records.count, 0);
    if (what == 1) test.set32(game_list::first.at(records.list), game_list::END);
}
void any_rule_or_none(RoutineCase& test) {
    any_one<RULES>(test);
    if (test.chance(30)) test.argument(0, 0);
    maybe_empty<RULES>(test);
}
void a_cursor(RoutineCase& test) {
    const u32 cursor = different_things(test, 1)[0];
    if (test.skipped()) return;
    test.argument(0, cursor);
    test.argument(1, test.random(sensor::VEHICLE_HEALTH + 1));
    test.set32(cursor, test.random(mem_read16(SENSORS.count)));
}
void any_first(RoutineCase& test) {
    a_cursor(test);
    if (test.skipped()) return;
    test.argument(1, 1 + test.random(sensor::VEHICLE_HEALTH));     // nobody asks for sensors that measure nothing
    maybe_empty<SENSORS>(test);
}
void any_clocks(RoutineCase& test) {
    for (u32 i = 0; i < 4; i++) {
        const u32 one = CONDITIONS.any(test);
        test.set32(condition::value.at(one), (u32)test.random_between(-90000, 9000000));
        test.set32(condition::operation.at(one), test.random(condition::OPERATIONS));
        test.set32(condition::sensor_a.at(one), SENSORS.any(test));
        test.set32(sensor::mode.at(condition::sensor_a(one)), sensor::CLOCK);
    }
}

// ---------------------------------------------------------------- the script
// Written word by word where a thing is
class Script {
public:
    Script(RoutineCase& test, u32 record, u32 lists) : test_(test), next_(record + lists) {}
    Script& word(u32 value) {
        test_.set32(next_, value);
        next_ += 4;
        return *this;
    }
    Script& half_tiles() { return word(test_.random(128)).word(test_.random(128)); }

private:
    RoutineCase& test_;
    u32 next_;
};

// A record of the script and what it is read into, which has something in it already
template <const Records& records> u32 any_file(RoutineCase& test) {
    const auto things = different_things(test, 1);
    if (test.skipped() || !mem_read16(records.count)) {
        test.skip();
        return 0;
    }
    test.argument(0, records.any(test));
    test.argument(1, things[0]);
    any_mission(test);
    return things[0];
}

void sensor_head(RoutineCase& test, u32 file, u32 types, u32 teams, u32 zones, u32 vehicles, u32 items) {
    const u32 mode = test.random(sensor::VEHICLE_HEALTH + 1);
    test.set32(sensor_in_file::mode.at(file), mode);
    test.set32(sensor_in_file::who.at(file), test.random(4));
    test.set32(sensor_in_file::types_listed.at(file), types);
    test.set32(sensor_in_file::teams_listed.at(file), teams);
    test.set32(sensor_in_file::zone_count.at(file), zones);
    test.set32(sensor_in_file::on.at(file), (u32)test.random_between(-1, 2));
    test.set32(sensor_in_file::strength.at(file), (u32)test.random_between(-40000000, 40000000));
    test.set32(sensor_in_file::vehicles_listed.at(file), vehicles);
    test.set32(sensor_in_file::owner.at(file), (u32)test.random_between(-1, 6));
    test.set32(sensor_in_file::items_listed.at(file), items);
}

void any_sensor_in_file(RoutineCase& test) {
    const u32 file = any_file<SENSORS>(test);
    if (test.skipped()) return;
    const bool nothing = test.chance(40);
    const auto listed = [&](u32 most) { return nothing ? 0 : test.random(most + 1); };
    sensor_head(test, file, listed(4), listed(4), listed(4), listed(2), listed(2));
}

void any_sensor_lists(RoutineCase& test) {
    constexpr u32 EVERY_TEAM = 0xFFFFFFFF;
    const u32 file = any_file<SENSORS>(test);
    if (test.skipped()) return;
    const u32 types = test.random(5), zones = test.random(4) + 1, vehicles = test.random(3), items = test.random(3);
    const u32 teams = test.chance(20) ? EVERY_TEAM : test.random(5);
    sensor_head(test, file, types, teams, zones, vehicles, items);
    const u32 one = SENSORS.any(test);
    test.argument(0, one);
    test.set16(sensor::types_listed.at(one), types);
    test.set16(sensor::teams_listed.at(one), teams);
    test.set16(sensor::zone_count.at(one), zones);
    test.set16(sensor::vehicles_listed.at(one), vehicles);
    test.set16(sensor::items_listed.at(one), items);
    test.set32(sensor::mode.at(one), test.random(sensor::VEHICLE_HEALTH + 1));
    test.set16(sensor::owner.at(one), (u32)test.random_between(-1, 6));
    test.set16(sensor::on.at(one), (u32)test.random_between(-1, 1));
    Script script(test, file, sensor_in_file::LISTS);
    for (u32 i = 0; i < types; i++) script.word(test.random(62)).word(0);
    if (teams != EVERY_TEAM)
        for (u32 i = 0; i < teams; i++) script.word(test.random(6)).word(test.random(2));
    for (u32 i = 0; i < vehicles; i++) script.word(test.random(84)).word(0);
    for (u32 i = 0; i < items; i++) script.word(test.random(60));
    for (u32 i = 0; i < zones; i++) script.half_tiles().word(test.random(20)).word(test.random(20));
}
void no_zones(RoutineCase& test) {
    any_sensor_lists(test);
    if (test.skipped()) return;
    for (u32 i = 0; i < mem_read16(SENSORS.count); i++)
        test.set16(sensor::zone_count.at(mem_read32(SENSORS.first) + i * sensor::SIZE), test.random(2));
}

void any_rule_in_file(RoutineCase& test) {
    const u32 file = any_file<RULES>(test);
    if (test.skipped()) return;
    test.set32(rule_in_file::mode.at(file), test.random(8));
    for (u32 word = 4; word < rule_in_file::LISTS; word += 4) test.set32(file + word, test.random(65536) * 65537);
}

// Whatever a rule finds nearest to a place is as thick as a pillar
void scenery_of_pillars(RoutineCase& test) {
    const u32 first = mem_read32(SCENERY);
    for (u32 i = 0; i < mem_read16(SCENERY_COUNT); i++)
        test.set32(body::shape.at(first + i * scenery::SIZE + thing::BODY), body::PILLAR);
}

// Every list of it, each as long as the record of the game has room for
void any_rule_lists(RoutineCase& test) {
    const u32 file = any_file<RULES>(test);
    if (test.skipped()) return;
    const u32 one = RULES.any(test);
    test.argument(0, one);
    test.set32(rule::mode.at(one), test.random(rule::BRING_VEHICLES + 1));
    if (test.chance(30)) scenery_of_pillars(test);
    const u32 zones = test.random(2), at_place = test.random(3), objects = test.random(3), vehicles = test.random(2);
    const u32 sent = test.random(3), conditions = test.random(6), units = test.random(3), crates = test.random(3);
    const u32 animations = test.random(4), ready = test.random(5), strengths = test.random(5);
    test.set16(rule::crate_zone_count.at(one), zones | at_place << 8);          // bytes, two at a time
    test.set16(rule::object_count.at(one), objects | vehicles << 8);
    test.set16(rule::sent_vehicle_count.at(one), sent | conditions << 8);
    test.set16(rule::unit_count.at(one), units);
    test.set16(rule::black_crate_count.at(one), crates);
    test.set16(rule::animation_count.at(one), animations);
    test.set16(rule::ready_count.at(one), ready);
    test.set16(rule::strength_count.at(one), strengths);
    Script script(test, file, rule_in_file::LISTS);
    for (u32 i = 0; i < zones; i++) script.half_tiles();
    for (u32 i = 0; i < units; i++) script.word(test.random(62)).word(test.random(5));
    for (u32 i = 0; i < at_place; i++) script.word(test.random(62)).word(test.random(5)).half_tiles();
    for (u32 i = 0; i < conditions; i++) {
        const u32 place = test.random(mem_read16(CONDITIONS.count));
        script.word(place);
        if (test.chance(30))
            test.set32(condition::operation.at(mem_read32(CONDITIONS.first) + place * condition::SIZE), condition::ZONE_JUST_TAKEN);
    }
    for (u32 i = 0; i < objects; i++) script.half_tiles();
    for (u32 i = 0; i < vehicles; i++) script.half_tiles();
    for (u32 i = 0; i < crates; i++) script.half_tiles().word(0).word(test.random(180));
    for (u32 i = 0; i < animations; i++) script.word(test.random(20));
    for (u32 i = 0; i < ready; i++) script.word(test.random(65536) * 65537);
    for (u32 i = 0; i < strengths; i++) script.word(test.random(mem_read16(SENSORS.count))).word((u32)test.random_between(-900, 900));
    for (u32 i = 0; i < sent; i++) script.word(test.random(84)).word(test.random(5)).half_tiles();
}

void any_ending_in_file(RoutineCase& test) {
    const u32 file = any_file<ENDINGS>(test);
    if (test.skipped()) return;
    const u32 conditions = test.random(6), teams = test.random(6), unlocks = test.random(4), missions = test.random(5);
    const u32 as_byte = (teams - 1) & 0xFF;                                    // -1 to 4
    test.set32(ending_in_file::type.at(file), test.pick({(u32)ending::WIN, (u32)ending::LOSE, (u32)ending::BONUS}));
    test.set32(ending_in_file::condition_count.at(file), conditions | as_byte << 8 | unlocks << 16 | test.random(256) << 24);
    test.set32(ending_in_file::text_of_prize.at(file), test.random(65536) * 65537);
    test.set32(ending_in_file::mission_count.at(file), missions);
    Script script(test, file, ending_in_file::LISTS);
    for (u32 i = 0; i < conditions; i++) script.word(test.random(mem_read16(CONDITIONS.count)));
    for (u32 i = 1; i < teams; i++) script.word(test.random(4));
    for (u32 i = 0; i < unlocks + missions; i++) script.word(test.random(256));
}

void any_time(RoutineCase& test) {
    any_limit(test);
    const auto things = different_things(test, 1);
    if (test.skipped()) return;
    test.argument(0, things[0]);
    test.argument(1, test.chance(30) ? test.random(9) : 0);
    test.set32(script_head::milliseconds.at(things[0]), test.random(6000000));
    test.set16(setup::time_limit.at(SETUP), test.chance(30) ? (u32)-1 : test.random(30000));
    test.set16(setup::points_limit.at(SETUP), (u32)test.random_between(-2, 3));
}
void any_limit_condition(RoutineCase& test) {
    const u32 one = CONDITIONS.any(test);
    test.set32(LIMIT_CONDITION, test.chance(20) ? 0 : one);
    test.set32(condition::value.at(one), test.random(3));
}

// ---------------------------------------------------------------- whole records, each behind the number of its sort
constexpr u32 CURSOR = 0x1F8003F0;                   // where the game keeps its place in the script: not in a thing it could find

// -> where its own numbers begin
u32 any_record(RoutineCase& test) {
    const auto things = different_things(test, 1);
    if (test.skipped()) return 0;
    any_mission(test);
    test.argument(0, CURSOR);
    test.set32(CURSOR, things[0]);
    return things[0] + 4;
}
void a_rule_record(RoutineCase& test) {
    one_place_free<RULES>(test);
    const u32 file = any_record(test);
    if (test.skipped()) return;
    const u32 places = test.random(2), at_place = test.random(3), units = test.random(3), conditions = test.random(4);
    const u32 objects = test.random(3), vehicles = test.random(2), crates = test.random(3), ready = test.random(5);
    const u32 strengths = test.random(3), sent = test.random(2);
    test.set32(rule_in_file::mode.at(file), test.random(rule::BRING_VEHICLES + 1));
    test.set32(file + 4, places | at_place << 16 | units << 24);               // its bytes, four at a time
    test.set32(file + 8, conditions | objects << 8 | vehicles << 16 | crates << 24);
    test.set32(file + 12, ready << 8 | strengths << 16 | test.random(3) << 24);
    test.set32(rule_in_file::owner_points.at(file), test.random(65536) * 65537);
    test.set32(rule_in_file::sent_vehicles.at(file), sent);
    Script script(test, file, rule_in_file::LISTS);
    for (u32 i = 0; i < places; i++) script.half_tiles();
    for (u32 i = 0; i < units; i++) script.word(test.random(62)).word(test.random(5));
    for (u32 i = 0; i < at_place; i++) script.word(test.random(62)).word(test.random(5)).half_tiles();
    for (u32 i = 0; i < conditions; i++) script.word(test.random(mem_read16(CONDITIONS.count)));
    for (u32 i = 0; i < objects + vehicles; i++) script.half_tiles();
    for (u32 i = 0; i < crates; i++) script.half_tiles().word(0).word(test.random(180));
    for (u32 i = 0; i < ready; i++) script.word(test.random(65536) * 65537);
    for (u32 i = 0; i < strengths; i++) script.word(test.random(mem_read16(SENSORS.count))).word(test.random(900));
    for (u32 i = 0; i < sent; i++) script.word(test.random(84)).word(test.random(5)).half_tiles();
}
void a_type_record(RoutineCase& test) {
    const u32 file = any_record(test), UNIT_TYPES = ra(0x80119B00u), TYPES = 62;
    if (test.skipped()) return;
    std::vector<u32> in_battle;
    for (u32 type = 0; type < TYPES; type++)
        if (mem_read32(UNIT_TYPES + type * 4)) in_battle.push_back(type);
    test.set32(type_change_in_file::type.at(file), test.pick(in_battle));
    test.set16(type_change_in_file::comes_back_after.at(file), test.random(65536));
}
void a_sensor_record(RoutineCase& test) {
    one_place_free<SENSORS>(test);
    const u32 file = any_record(test);
    if (test.skipped()) return;
    const u32 types = test.random(4), teams = test.random(5), vehicles = test.random(3), items = test.random(3);
    const u32 zones = 1 + test.random(3);            // the console's game stops at one that looks into none
    sensor_head(test, file, types, test.chance(20) ? ~0u : teams, zones, vehicles, items);
    Script script(test, file, sensor_in_file::LISTS);
    for (u32 i = 0; i < types; i++) script.word(test.random(62)).word(0);
    for (u32 i = 0; i < teams; i++) script.word(test.random(4)).word(test.chance(20));
    for (u32 i = 0; i < vehicles; i++) script.word(test.random(84)).word(0);
    for (u32 i = 0; i < items; i++) script.word(test.random(84));
    for (u32 i = 0; i < zones; i++) script.half_tiles().word(test.random(20)).word(test.random(20));
}
void a_condition_record(RoutineCase& test) {
    one_place_free<CONDITIONS>(test);
    const u32 file = any_record(test);
    if (test.skipped()) return;
    const auto a_sensor = [&] { return test.chance(30) ? ~0u : test.random(mem_read16(SENSORS.count)); };
    test.set32(condition_in_file::sensor_a.at(file), a_sensor());
    test.set32(condition_in_file::operation.at(file), test.random(condition::OPERATIONS));
    test.set32(condition_in_file::value.at(file), (u32)test.random_between(-3, 3));
    test.set32(condition_in_file::sensor_b.at(file), a_sensor());
}
void an_ending_record(RoutineCase& test) {
    one_place_free<ENDINGS>(test);
    any_ending_in_file(test);
    if (test.skipped()) return;
    const u32 file = different_things(test, 1)[0];
    const u32 conditions = test.random(6), teams = test.random(6), unlocks = test.random(4), missions = test.random(5);
    test.argument(0, CURSOR);
    test.set32(CURSOR, file);
    test.set32(ending_in_file::type.at(file), test.pick({(u32)ending::WIN, (u32)ending::LOSE, (u32)ending::MOST_POINTS}));
    test.set32(ending_in_file::condition_count.at(file), conditions | ((teams - 1) & 0xFF) << 8 | unlocks << 16 | test.random(256) << 24);
    test.set32(ending_in_file::mission_count.at(file), missions);
    Script script(test, file, ending_in_file::LISTS);
    for (u32 i = 0; i < conditions; i++) script.word(test.random(mem_read16(CONDITIONS.count)));
    for (u32 i = 1; i < teams; i++) script.word(test.random(4));
    for (u32 i = 0; i < unlocks + missions; i++) script.word(test.random(256));
}
void a_scenery_record(RoutineCase& test) {
    const u32 file = any_record(test);
    if (test.skipped()) return;
    const u32 object = mem_read32(SCENERY) + test.random(mem_read16(SCENERY_COUNT)) * scenery::SIZE;
    const u32 its_body = object + thing::BODY;       // one part, so wide that it is over the corner of its half tile
    constexpr u32 WIDE = 500;
    test.set32(body::next.at(its_body), 0);
    test.set32(body::shape.at(its_body), body::PILLAR);
    test.set16(body::x.at(its_body), (u16)thing::x(object));
    test.set16(body::z.at(its_body), (u16)thing::z(object));
    test.set16(body::radius.at(its_body), WIDE);
    test.set32(body::radius_squared.at(its_body), WIDE * WIDE);
    test.set32(scenery_change_in_file::colour.at(file), (u32)test.random_between(-1, 8));
    test.set32(scenery_change_in_file::life.at(file), (u32)test.random_between(-1, 900));
    test.set32(scenery_change_in_file::x.at(file), (u32)(thing::x(object) + (s32)MAP_HX) >> 8);
    test.set32(scenery_change_in_file::z.at(file), (u32)((s32)MAP_HZ - thing::z(object)) >> 8);
}
void burnt_places_record(RoutineCase& test) {
    const u32 file = any_record(test);
    if (test.skipped()) return;
    const u32 places = test.random(4);
    Script script(test, file, 0);
    script.word(places);
    for (u32 i = 0; i < places; i++) script.half_tiles().word(test.random(12)).word(test.random(100));
}
void a_vehicle_turned_record(RoutineCase& test) {
    constexpr u32 TURN = 4096;
    const u32 file = any_record(test);
    if (test.skipped()) return;
    if (ai_test::vehicles_in_battle().empty()) return test.skip();
    Script(test, file, 0).word(test.random(2 * TURN)).half_tiles();
}
void a_steam_record(RoutineCase& test) {
    constexpr u32 TURN = 4096;
    const u32 file = any_record(test);
    if (test.skipped()) return;
    test.set32(file, test.random(3) << 16);
    test.set32(steam_in_file::words.at(file), test.random(8));
    Script(test, file, steam_in_file::LINE).half_tiles().half_tiles().word(test.random(TURN)).word(test.random(100));
}
void a_new_condition(RoutineCase& test) {
    one_place_free<CONDITIONS>(test);
    one_place_free<SENSORS>(test);
    test.argument(0, test.random(condition::OPERATIONS));
    test.argument(1, test.random(5000));
}

const RoutineTests tests("rules", {
    {"mode_conditions_memory", ra(0x800EB9C8u), mode_conditions_memory, ANSWERS, few},
    {"mode_conditions_list", ra(0x800EBA50u), mode_conditions_list, NO_ANSWER, few},
    {"mode_condition_take", ra(0x800EB8C0u), mode_condition_take, ANSWERS, one_place_free<CONDITIONS>},
    {"mode_clocks_in_steps", ra(0x800EBA78u), mode_clocks_in_steps, NO_ANSWER, any_clocks},
    {"mode_sensors_memory", ra(0x800EBDE8u), mode_sensors_memory, ANSWERS, few},
    {"mode_sensors_list", ra(0x800EBE88u), mode_sensors_list, NO_ANSWER, few},
    {"mode_sensor_take", ra(0x800EBBC0u), mode_sensor_take, ANSWERS, one_place_free<SENSORS>},
    {"mode_sensor_first", ra(0x800EBC38u), mode_sensor_first, ANSWERS, maybe_empty<SENSORS>},
    {"mode_sensor_next_of", ra(0x800EBCE8u), mode_sensor_next_of, ANSWERS, a_cursor},
    {"mode_sensor_first_of", ra(0x800EBC84u), mode_sensor_first_of, ANSWERS, any_first},
    {"mode_rule_record", ra(0x800EDCE4u), mode_rule_record, ANSWERS, any_one<RULES>},
    {"mode_rules_memory", ra(0x800ED500u), mode_rules_memory, ANSWERS, few},
    {"mode_rules_list", ra(0x800ED5A0u), mode_rules_list, NO_ANSWER, few},
    {"mode_rule_take", ra(0x800ED3D0u), mode_rule_take, ANSWERS, one_place_free<RULES>},
    {"mode_rule_free", ra(0x800ED420u), mode_rule_free, NO_ANSWER, any_one<RULES>},
    {"mode_rule_end", ra(0x800EDD18u), mode_rule_end, NO_ANSWER, any_one<RULES>},
    {"mode_rule_first", ra(0x800ED448u), mode_rule_first, ANSWERS, maybe_empty<RULES>},
    {"mode_rule_next", ra(0x800ED494u), mode_rule_next, ANSWERS, any_rule_or_none},
    {"mode_ending_clear", ra(0x800F0698u), mode_ending_clear, ANSWERS, any_one<ENDINGS>},
    {"mode_endings_memory", ra(0x800EFF40u), mode_endings_memory, ANSWERS, few},
    {"mode_endings_list", ra(0x800F0000u), mode_endings_list, NO_ANSWER, few},
    {"mode_ending_take", ra(0x800EFE20u), mode_ending_take, ANSWERS, one_place_free<ENDINGS>},
    {"mode_ending_free", ra(0x800EFE70u), mode_ending_free, NO_ANSWER, any_one<ENDINGS>},
    {"mode_ending_end", ra(0x800F06C8u), mode_ending_end, NO_ANSWER, any_one<ENDINGS>},
    {"mode_vehicles_list", ra(0x800F22FCu), mode_vehicles_list, ANSWERS, as_it_is},
    {"mode_vehicles_memory", ra(0x800F2324u), mode_vehicles_memory, ANSWERS, mission_of_boss},
    {"mode_sensor_read", ra(0x800EC1C4u), mode_sensor_read, ANSWERS, any_sensor_in_file},
    {"mode_zone_sensor_read", ra(0x800ED098u), mode_zone_sensor_read, ANSWERS, any_sensor_in_file},
    {"mode_counter_new", ra(0x800ECEA0u), mode_counter_new, ANSWERS, one_place_free<SENSORS>},
    {"mode_rule_read", ra(0x800EDD6Cu), mode_rule_read, ANSWERS, any_rule_in_file},
    {"mode_rule_read_lists", ra(0x800EDE64u), mode_rule_read_lists, NO_ANSWER, any_rule_lists},
    {"mode_ending_read", ra(0x800F06F0u), mode_ending_read, ANSWERS, any_ending_in_file},
    {"mode_ending_no_units", ra(0x800F1838u), mode_ending_no_units, NO_ANSWER, any_limit},
    {"mode_limit_reached", ra(0x800F02C0u), mode_limit_reached, ANSWERS, any_limit_condition},
    {"mode_ending_spent", ra(0x800F1A44u), mode_ending_spent, NO_ANSWER, any_one<ENDINGS>},
    {"mode_load_rule", ra(0x80071830u), mode_load_rule, NO_ANSWER, a_rule_record},
    {"mode_load_type_change", ra(0x80071920u), mode_load_type_change, NO_ANSWER, a_type_record},
    {"mode_load_condition", ra(0x80071A94u), mode_load_condition, NO_ANSWER, a_condition_record},
    {"mode_load_ending", ra(0x80071C04u), mode_load_ending, NO_ANSWER, an_ending_record},
    {"mode_load_burnt_places", ra(0x80071AECu), mode_load_burnt_places, NO_ANSWER, burnt_places_record},
    {"mode_load_vehicle_turned", ra(0x80071EFCu), mode_load_vehicle_turned, NO_ANSWER, a_vehicle_turned_record},
    {"mode_load_scenery_change", ra(0x800720B8u), mode_load_scenery_change, NO_ANSWER, a_scenery_record},
    {"mode_load_steam", ra(0x800721ECu), mode_load_steam, NO_ANSWER, a_steam_record},
    {"mode_condition_on_counter", ra(0x800728F8u), mode_condition_on_counter, ANSWERS, a_new_condition},
});

}  // namespace
