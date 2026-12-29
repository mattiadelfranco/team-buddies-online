// mode_lists.cpp - the rewrite's rules family: where the records of a level's mission script are (mode_rules.cpp tells what
// they are for). There is an array of each kind, as long as the script asks, and a list of the places of it in use.
#include "rules.h"
#include "game/battle/map/level_parts.h"
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/lists.h"
#include "game/battle/teams/teams.h"

namespace {

// ---------------------------------------------------------------- the four arrays
struct Records {
    u32 list;                                        // which of its places are in use (game_list)
    u32 count;                                       // u16: how many places there are
    u32 first;                                       // -> the first record
    u32 size;
    u32 at(u32 place) const { return mem_read32(first) + place * size; }
};
const Records CONDITIONS{ra(0x80119788u), ra(0x801197A0u), ra(0x8011A378u), condition::SIZE};
const Records SENSORS{ra(0x801197A4u), ra(0x801197BCu), ra(0x8011A37Cu), sensor::SIZE};
const Records RULES{ra(0x801197C0u), ra(0x8011A380u), ra(0x8011A384u), rule::SIZE};
const Records ENDINGS{ra(0x801197D8u), ra(0x801197F4u), ra(0x801197F0u), ending::SIZE};
constexpr u32 COUNT_BYTES = 8;                       // the rules and the endings have how many they are before them

const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the battle is decided
const u32 LIMIT_CONDITION = ra(0x801197FCu);         // -> the condition that holds when time or points are up, 0 none

const u32 VEHICLE_LIST = ra(0x80119800u), VEHICLE_RECORDS = ra(0x8011A388u), VEHICLE_SIZE = ra(0x8011A38Cu);
const u32 WORD_A518 = ra(0x8011A518u);               // the vehicles' too

u32 take(const Records& records) { return lists::take(records.list); }
void give_back(const Records& records, s16 place) { lists::give_back(records.list, (u32)(s32)place); }

u32 first_of(const Records& records) {
    const u32 place = game_list::first(records.list);
    return mem_read16(records.count) && place != game_list::END ? records.at(place) : 0;
}

// Its memory, with how many they are in front. -> the first
u32 take_counted_memory(const Records& records, u32 count) {
    const u32 memory = battle_storage::take(COUNT_BYTES + count * records.size);
    mem_write32(memory, count);
    return memory + COUNT_BYTES;
}

}  // namespace

namespace rules {

// ---------------------------------------------------------------- the conditions
void make_conditions(u32 count) {
    constexpr s32 NO_VALUE = -1;
    const u32 records = battle_storage::take(count * condition::SIZE);
    for (u32 i = 0; i < count; i++) {
        const u32 one = records + i * condition::SIZE;
        condition::sensor_a.set(one, 0);
        condition::sensor_b.set(one, 0);
        condition::operation.set(one, condition::NONE);
        condition::value.set(one, NO_VALUE);
        condition::always_true.set(one, 0);
    }
    mem_write32(CONDITIONS.first, records);
    mem_write16(CONDITIONS.count, (u16)count);
}

void list_conditions(u32 count) { lists::lay_out_list(CONDITIONS.list, count); }

u32 take_condition() {
    const u32 place = take(CONDITIONS), one = CONDITIONS.at(place);
    condition::place.set(one, (u16)place);
    return one;
}

void clocks_in_steps() {
    constexpr s32 STEPS_IN_A_SECOND = 25, MILLISECONDS = 1000;
    for (u32 place = game_list::first(CONDITIONS.list); place != game_list::END; place = game_list::next(CONDITIONS.list, place)) {
        const u32 one = CONDITIONS.at(place), operation = condition::operation(one);
        const bool only_switches = operation >= condition::START_CLOCK && operation <= condition::STOP_CLOCK_2;
        if (sensor::mode(condition::sensor_a(one)) != sensor::CLOCK || only_switches) continue;
        condition::value.set(one, product(condition::value(one), STEPS_IN_A_SECOND) / MILLISECONDS);
    }
}

// ---------------------------------------------------------------- the sensors
void make_sensors(u32 count) {
    const u32 records = battle_storage::take(count * sensor::SIZE);
    for (u32 i = 0; i < count; i++) {
        const u32 one = records + i * sensor::SIZE;
        sensor::routines.set(one, MAP_SENSOR.mark);
        sensor::on.set(one, sensor::ALWAYS_ON);
        sensor::types_listed.set(one, 0);
        sensor::zone_count.set(one, 0);
        sensor::count.set(one, 0);
    }
    mem_write32(SENSORS.first, records);
    mem_write16(SENSORS.count, (u16)count);
}

void list_sensors(u32 count) { lists::lay_out_list(SENSORS.list, count); }

u32 take_sensor() {
    const u32 place = take(SENSORS), one = SENSORS.at(place);
    sensor::place.set(one, (s16)place);
    return one;
}

u32 first_sensor() { return first_of(SENSORS); }

u32 next_sensor_of(u32 place, u32 mode) {
    while ((place = game_list::next(SENSORS.list, place)) != game_list::END) {
        const u32 one = SENSORS.at(place);
        if (sensor::mode(one) == mode) return one;
    }
    return 0;
}

u32 first_sensor_of(u32 mode) {
    const u32 first = first_of(SENSORS);             // with no sensor at all the game asks the start of the memory
    return sensor::mode(first) == mode ? first : next_sensor_of(game_list::first(SENSORS.list), mode);
}

// ---------------------------------------------------------------- the rules
void begin_rule(u32 one) {
    lists::make_bare(one);
    rule::routines.set(one, RULE.mark);
}

void make_rules(u32 count) {
    const u32 records = take_counted_memory(RULES, count);
    for (u32 i = 0; i < count; i++) begin_rule(records + i * rule::SIZE);
    mem_write32(RULES.first, records);
}

void list_rules(u32 count) {
    lists::lay_out_list(RULES.list, count);
    mem_write16(RULES.count, (u16)count);
}

u32 take_rule() {
    const u32 place = take(RULES), one = RULES.at(place);
    rule::place.set(one, (s16)place);
    return one;
}

void give_rule_back(u32 one) { give_back(RULES, rule::place(one)); }

namespace {
struct Rule final : Observer {
    using Observer::Observer;
    void end(CPU* c, u32 one, bool place_too) const override;
    void forget(CPU* c, u32 one, u32 gone) const override;
};

void Rule::end(CPU*, u32 one, bool place_too) const {
    rule::routines.set(one, mark);
    lists::end_bare(one);
    if (place_too) give_rule_back(one);
}

// An object or a vehicle of its that is no more
void Rule::forget(CPU*, u32 one, u32 gone) const {
    for (u32 i = 0; i < rule::object_count(one); i++)
        if (rule::objects(one, i) == gone) rule::objects.set(one, i, 0);
    for (u32 i = 0; i < rule::vehicle_count(one); i++)
        if (rule::vehicles(one, i) == gone) rule::vehicles.set(one, i, 0);
}
} // namespace
const Observer& RULE = Rule{ra(0x800C6598u)};

u32 first_rule() { return first_of(RULES); }

u32 rule_after(u32 one) {
    const u32 place = one ? game_list::next(RULES.list, (u32)(s32)rule::place(one)) : game_list::END;
    return place == game_list::END ? first_rule() : RULES.at(place);
}

// ---------------------------------------------------------------- the endings
void clear_ending(u32 one) {
    ending::condition_count.set(one, 0);
    ending::team_count.set(one, ending::EVERY_TEAM);
    ending::type.set(one, ending::NONE);
    ending::mission_count.set(one, 0);
    ending::unlock_count.set(one, 0);
    for (const u32 option : {ending::TEXT_WHEN_WON, ending::TEXT_WHEN_LOST, ending::TEXT_OF_PRIZE})
        ending::unlock_options.set(one, option, ending::NO_OPTION);
}

void make_endings(u32 count) {
    const u32 records = take_counted_memory(ENDINGS, count);
    for (u32 i = 0; i < count; i++) clear_ending(records + i * ending::SIZE);
    mem_write32(ENDINGS.first, records);
    mem_write16(ENDINGS.count, (u16)count);
    mem_write32(RULES_ARE_DONE, 0);
    mem_write32(LIMIT_CONDITION, 0);
}

void list_endings(u32 count) {
    mem_write16(ENDINGS.count, (u16)count);
    mem_write32(LIMIT_CONDITION, 0);
    lists::lay_out_list(ENDINGS.list, count);
}

u32 take_ending() {
    const u32 place = take(ENDINGS), one = ENDINGS.at(place);
    ending::place.set(one, (s16)place);
    return one;
}

void give_ending_back(u32 one) { give_back(ENDINGS, ending::place(one)); }

void end_ending(u32 one, bool place_too) {
    if (place_too) give_ending_back(one);
}

// ---------------------------------------------------------------- the vehicles, which are laid out with them
void list_vehicles() { lists::lay_out_list(VEHICLE_LIST, vehicle_places()); }

// A vehicle's record is as long as the longest of any species, the boss's. The game had such long ones only on the map of the
// boss's mission; a level of the editor can have it anywhere, and which vehicles there are is not known yet
void make_vehicles() {
    mem_write32(VEHICLE_SIZE, boss::SIZE);
    mem_write32(VEHICLE_RECORDS, battle_storage::take(boss::SIZE * vehicle_places()));
    mem_write32(WORD_A518, 0);
}

}  // namespace rules

// ---------------------------------------------------------------- still called by their addresses (recomp/mode_rules.inc)
namespace {

constexpr u32 DONE = 1;                              // what those that make something answer

// Who goes through the sensors keeps the place of the one they are at
u32 with_place_noted(u32 where, u32 one) {
    mem_write32(where, one ? (u32)(s32)sensor::place(one) : game_list::END);
    return one;
}

}  // namespace

u32 mode_conditions_memory(CPU* c) { rules::make_conditions((u16)c->r[4]); return DONE; }     // GAME 800EB9C8
void mode_conditions_list(CPU* c) { rules::list_conditions((u16)c->r[4]); }                   // GAME 800EBA50
u32 mode_condition_take(CPU*) { return rules::take_condition(); }                             // GAME 800EB8C0
void mode_clocks_in_steps(CPU*) { rules::clocks_in_steps(); }                                 // GAME 800EBA78
u32 mode_sensors_memory(CPU* c) { rules::make_sensors((u16)c->r[4]); return DONE; }           // GAME 800EBDE8
void mode_sensors_list(CPU* c) { rules::list_sensors((u16)c->r[4]); }                         // GAME 800EBE88
u32 mode_sensor_take(CPU*) { return rules::take_sensor(); }                                   // GAME 800EBBC0
u32 mode_sensor_first(CPU*) { return rules::first_sensor(); }                                 // GAME 800EBC38
u32 mode_sensor_next_of(CPU* c) { return with_place_noted(c->r[4], rules::next_sensor_of(mem_read32(c->r[4]), c->r[5])); }   // GAME 800EBCE8
u32 mode_sensor_first_of(CPU* c) { return with_place_noted(c->r[4], rules::first_sensor_of(c->r[5])); }                    // GAME 800EBC84
u32 mode_rule_record(CPU* c) { rules::begin_rule(c->r[4]); return c->r[4]; }                  // GAME 800EDCE4
u32 mode_rules_memory(CPU* c) { rules::make_rules((u16)c->r[4]); return DONE; }               // GAME 800ED500
void mode_rules_list(CPU* c) { rules::list_rules((u16)c->r[4]); }                             // GAME 800ED5A0
u32 mode_rule_take(CPU*) { return rules::take_rule(); }                                       // GAME 800ED3D0
void mode_rule_free(CPU* c) { rules::give_rule_back(c->r[4]); }                               // GAME 800ED420
void mode_rule_end(CPU* c) { rules::RULE.end(c, c->r[4], (c->r[5] & 1) != 0); }               // GAME 800EDD18
u32 mode_rule_first(CPU*) { return rules::first_rule(); }                                     // GAME 800ED448
u32 mode_rule_next(CPU* c) { return rules::rule_after(c->r[4]); }                             // GAME 800ED494
u32 mode_ending_clear(CPU* c) { rules::clear_ending(c->r[4]); return c->r[4]; }               // GAME 800F0698
u32 mode_endings_memory(CPU* c) { rules::make_endings((u16)c->r[4]); return DONE; }           // GAME 800EFF40
void mode_endings_list(CPU* c) { rules::list_endings((u16)c->r[4]); }                         // GAME 800F0000
u32 mode_ending_take(CPU*) { return rules::take_ending(); }                                   // GAME 800EFE20
void mode_ending_free(CPU* c) { rules::give_ending_back(c->r[4]); }                           // GAME 800EFE70
void mode_ending_end(CPU* c) { rules::end_ending(c->r[4], (c->r[5] & 1) != 0); }              // GAME 800F06C8
u32 mode_vehicles_list(CPU*) { rules::list_vehicles(); return DONE; }                         // GAME 800F22FC
u32 mode_vehicles_memory(CPU*) { rules::make_vehicles(); return DONE; }                       // GAME 800F2324
