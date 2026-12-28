// mode_lists.cpp - the rewrite's rules family: where the records of a level's mission script are (mode_rules.cpp tells what
// they are for). There is an array of each kind, as long as the script asks, and a list of the places of it in use.
#include "game/battle/map/level_parts.h"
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

const u32 SENSOR_ROUTINES = ra(0x800C6558u);         // the table of the routines of a sensor (sensor::routines)
const u32 RULE_ROUTINES = ra(0x800C6598u);           // and of a rule (rule::routines)
const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the battle is decided
const u32 LIMIT_CONDITION = ra(0x801197FCu);         // -> the condition that holds when time or points are up, 0 none

const u32 VEHICLE_LIST = ra(0x80119800u), VEHICLE_RECORDS = ra(0x8011A388u), VEHICLE_SIZE = ra(0x8011A38Cu);
const u32 NAME_OF_THEIR_MEMORY = ra(0x800C65F4u);    // a text
const u32 WORD_A518 = ra(0x8011A518u);               // the vehicles' too

const u32 ROUTINE_LAY_OUT_LIST = ra(0x8007490Cu);    // (a list, how many places)
const u32 ROUTINE_TAKE_PLACE = ra(0x800749C4u);      // (a list) -> the place taken
const u32 ROUTINE_FREE_PLACE = ra(0x80074A34u);      // (a list, the place)
const u32 ROUTINE_BEGIN_WATCHER = ra(0x80074AB0u);   // (a record): it can be told when a thing it points at ends
const u32 ROUTINE_END_WATCHER = ra(0x80074AD0u);     // (it, 1: its memory too)

u32 count_given(CPU* c) { return c->r[4] & 0xFFFF; }

void lay_out(CPU* c, const Records& records, u32 count) { call_game(c, ROUTINE_LAY_OUT_LIST, records.list, count); }

u32 take(CPU* c, const Records& records) { return call_game(c, ROUTINE_TAKE_PLACE, records.list) & 0xFFFF; }

u32 first_of(const Records& records) {
    const u32 place = game_list::first(records.list);
    return mem_read16(records.count) && place != game_list::END ? records.at(place) : 0;
}

// Its memory, with how many they are in front. -> the first
u32 take_counted_memory(CPU* c, const Records& records, u32 count) {
    const u32 memory = take_memory(c, COUNT_BYTES + count * records.size);
    mem_write32(memory, count);
    return memory + COUNT_BYTES;
}

void clear_ending(u32 some_ending) {
    ending::condition_count.set(some_ending, 0);
    ending::team_count.set(some_ending, ending::EVERY_TEAM);
    ending::type.set(some_ending, ending::NONE);
    ending::mission_count.set(some_ending, 0);
    ending::unlock_count.set(some_ending, 0);
    for (const u32 option : {ending::TEXT_WHEN_WON, ending::TEXT_WHEN_LOST, ending::TEXT_OF_PRIZE})
        ending::unlock_options.set(some_ending, option, ending::NO_OPTION);
}

}  // namespace

// ---------------------------------------------------------------- the conditions
// GAME 800EB9C8 (how many)
void mode_conditions_memory(CPU* c) {
    constexpr s32 NO_VALUE = -1;
    const u32 count = count_given(c);
    const u32 records = take_memory(c, count * condition::SIZE);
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
    c->r[2] = 1;
}

// GAME 800EBA50 (how many)
void mode_conditions_list(CPU* c) { lay_out(c, CONDITIONS, count_given(c)); }

// GAME 800EB8C0 () -> a free one, taken
void mode_condition_take(CPU* c) {
    const u32 place = take(c, CONDITIONS), one = CONDITIONS.at(place);
    condition::place.set(one, (u16)place);
    c->r[2] = one;
}

// GAME 800EBA78 (): those about a clock have their value in milliseconds, and count steps from now on
void mode_clocks_in_steps(CPU*) {
    constexpr s32 STEPS_IN_A_SECOND = 25, MILLISECONDS = 1000;
    for (u32 place = game_list::first(CONDITIONS.list); place != game_list::END; place = game_list::next(CONDITIONS.list, place)) {
        const u32 one = CONDITIONS.at(place), operation = condition::operation(one);
        const bool only_switches = operation >= condition::START_CLOCK && operation <= condition::STOP_CLOCK_2;
        if (sensor::mode(condition::sensor_a(one)) != sensor::CLOCK || only_switches) continue;
        condition::value.set(one, product(condition::value(one), STEPS_IN_A_SECOND) / MILLISECONDS);
    }
}

// ---------------------------------------------------------------- the sensors
// GAME 800EBDE8 (how many)
void mode_sensors_memory(CPU* c) {
    const u32 count = count_given(c);
    const u32 records = take_memory(c, count * sensor::SIZE);
    for (u32 i = 0; i < count; i++) {
        const u32 one = records + i * sensor::SIZE;
        sensor::routines.set(one, SENSOR_ROUTINES);
        sensor::on.set(one, sensor::ALWAYS_ON);
        sensor::types_listed.set(one, 0);
        sensor::zone_count.set(one, 0);
        sensor::count.set(one, 0);
    }
    mem_write32(SENSORS.first, records);
    mem_write16(SENSORS.count, (u16)count);
    c->r[2] = 1;
}

// GAME 800EBE88 (how many)
void mode_sensors_list(CPU* c) { lay_out(c, SENSORS, count_given(c)); }

// GAME 800EBBC0 () -> a free one, taken
void mode_sensor_take(CPU* c) {
    const u32 place = take(c, SENSORS), one = SENSORS.at(place);
    sensor::place.set(one, (s16)place);
    c->r[2] = one;
}

// GAME 800EBC38 () -> the first in use, 0 none
void mode_sensor_first(CPU* c) { c->r[2] = first_of(SENSORS); }

// GAME 800EBCE8 (-> the place of one, a sensor::Mode) -> the next that measures that, 0 none; its place is written there
void mode_sensor_next_of(CPU* c) {
    const u32 cursor = c->r[4], mode = c->r[5];
    u32 found = 0;
    u32 place = game_list::next(SENSORS.list, mem_read32(cursor));
    while (place != game_list::END) {
        found = SENSORS.at(place);
        if (sensor::mode(found) == mode) break;
        place = game_list::next(SENSORS.list, (u32)(s32)sensor::place(found));
    }
    mem_write32(cursor, place);
    c->r[2] = place == game_list::END ? 0 : found;
}

// GAME 800EBC84 (where its place goes, a sensor::Mode) -> the first that measures that, 0 none
void mode_sensor_first_of(CPU* c) {
    const u32 cursor = c->r[4], mode = c->r[5];
    const u32 first = first_of(SENSORS);
    mem_write32(cursor, game_list::first(SENSORS.list));
    c->r[2] = first;
    if (sensor::mode(first) != mode) mode_sensor_next_of(c);   // with no sensor at all the game asks the start of the memory
}

// ---------------------------------------------------------------- the rules
// GAME 800EDCE4 (its place in memory) -> it, made ready before any script
void mode_rule_record(CPU* c) {
    const u32 one = c->r[4];
    call_game(c, ROUTINE_BEGIN_WATCHER, one);
    rule::routines.set(one, RULE_ROUTINES);
    c->r[2] = one;
}

// GAME 800ED500 (how many)
void mode_rules_memory(CPU* c) {
    const u32 count = count_given(c);
    const u32 records = take_counted_memory(c, RULES, count);
    for (u32 i = 0; i < count; i++) {
        c->r[4] = records + i * rule::SIZE;
        mode_rule_record(c);
    }
    mem_write32(RULES.first, records);
    c->r[2] = 1;
}

// GAME 800ED5A0 (how many)
void mode_rules_list(CPU* c) {
    const u32 count = count_given(c);
    lay_out(c, RULES, count);
    mem_write16(RULES.count, (u16)count);
}

// GAME 800ED3D0 () -> a free one, taken
void mode_rule_take(CPU* c) {
    const u32 place = take(c, RULES), one = RULES.at(place);
    rule::place.set(one, (s16)place);
    c->r[2] = one;
}

// GAME 800ED420 (it): its place is free again
void mode_rule_free(CPU* c) {
    const u32 one = c->r[4];
    call_game(c, ROUTINE_FREE_PLACE, RULES.list, (u32)(s32)rule::place(one));
}

// GAME 800EDD18 (it, 1: its place too)
void mode_rule_end(CPU* c) {
    const u32 one = c->r[4];
    const bool place_too = c->r[5] & 1;
    rule::routines.set(one, RULE_ROUTINES);
    call_game(c, ROUTINE_END_WATCHER, one, 0);
    if (place_too) call_game(c, ROUTINE_FREE_PLACE, RULES.list, (u32)(s32)rule::place(one));
}

// GAME 800ED448 () -> the first in use, 0 none
void mode_rule_first(CPU* c) { c->r[2] = first_of(RULES); }

// GAME 800ED494 (one or 0) -> the one after it; after the last, and after 0, the first
void mode_rule_next(CPU* c) {
    const u32 one = c->r[4];
    const u32 place = one ? game_list::next(RULES.list, (u32)(s32)rule::place(one)) : game_list::END;
    c->r[2] = place == game_list::END ? first_of(RULES) : RULES.at(place);
}

// ---------------------------------------------------------------- the endings
// GAME 800F0698 (it) -> it, empty
void mode_ending_clear(CPU* c) {
    const u32 one = c->r[4];
    clear_ending(one);
    c->r[2] = one;
}

// GAME 800EFF40 (how many)
void mode_endings_memory(CPU* c) {
    const u32 count = count_given(c);
    const u32 records = take_counted_memory(c, ENDINGS, count);
    for (u32 i = 0; i < count; i++) clear_ending(records + i * ending::SIZE);
    mem_write32(ENDINGS.first, records);
    mem_write16(ENDINGS.count, (u16)count);
    mem_write32(RULES_ARE_DONE, 0);
    mem_write32(LIMIT_CONDITION, 0);
    c->r[2] = 1;
}

// GAME 800F0000 (how many)
void mode_endings_list(CPU* c) {
    const u32 count = count_given(c);
    mem_write16(ENDINGS.count, (u16)count);
    mem_write32(LIMIT_CONDITION, 0);
    lay_out(c, ENDINGS, count);
}

// GAME 800EFE20 () -> a free one, taken
void mode_ending_take(CPU* c) {
    const u32 place = take(c, ENDINGS), one = ENDINGS.at(place);
    ending::place.set(one, (s16)place);
    c->r[2] = one;
}

// GAME 800EFE70 (it): its place is free again
void mode_ending_free(CPU* c) {
    const u32 one = c->r[4];
    call_game(c, ROUTINE_FREE_PLACE, ENDINGS.list, (u32)(s32)ending::place(one));
}

// GAME 800F06C8 (it, 1: its place too)
void mode_ending_end(CPU* c) {
    const u32 one = c->r[4];
    const bool place_too = c->r[5] & 1;
    if (place_too) call_game(c, ROUTINE_FREE_PLACE, ENDINGS.list, (u32)(s32)ending::place(one));
}

// ---------------------------------------------------------------- the vehicles, which are laid out with them
// GAME 800F22FC ()
void mode_vehicles_list(CPU* c) {
    call_game(c, ROUTINE_LAY_OUT_LIST, VEHICLE_LIST, vehicle_places());
    c->r[2] = 1;
}

// GAME 800F2324 (): a vehicle's record is as long as the longest of any species
void mode_vehicles_memory(CPU* c) {
    constexpr u32 LONGEST = 1540, LONGEST_OF_THE_BOSS = 1832, MAP_OF_THE_BOSS = 30;
    const u32 size = setup::map(MATCH_SETUP) == MAP_OF_THE_BOSS ? LONGEST_OF_THE_BOSS : LONGEST;
    mem_write32(VEHICLE_SIZE, size);
    mem_write32(VEHICLE_RECORDS, take_memory(c, size * vehicle_places(), NAME_OF_THEIR_MEMORY));
    mem_write32(WORD_A518, 0);
    c->r[2] = 1;
}
