// rule_routines.h - a level's rules, the types of battle and who has won.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

REC_API void battle_ball_step(CPU* c);       // battle_ball.cpp, and the next
REC_API void battle_ball_in_goal(CPU* c);

// OURS_RULES: the step of a battle's rules and who has won
// its routines (mode_rules.cpp, recomp/mode_rules.inc):
REC_API u32 mode_condition(CPU* c);
REC_API void mode_action(CPU* c);
REC_API void mode_sensors(CPU* c);
REC_API void mode_map_sensor(CPU* c);
REC_API void mode_count_vehicles(CPU* c);
REC_API void mode_count_items(CPU* c);
REC_API void mode_count_unit(CPU* c);
REC_API void mode_count_vehicle(CPU* c);
REC_API void mode_count_item(CPU* c);
REC_API void mode_zone_sensor(CPU* c);
REC_API void mode_rules(CPU* c);
REC_API void mode_run_rule(CPU* c);
REC_API void mode_switch_objects(CPU* c);    // mode_objects.cpp, and the next
REC_API void mode_turn_objects(CPU* c);
REC_API void mode_endings(CPU* c);
REC_API void mode_ending(CPU* c);

REC_API u32 mode_conditions_memory(CPU* c);  // mode_lists.cpp, and the rest of these
REC_API void mode_conditions_list(CPU* c);
REC_API u32 mode_condition_take(CPU* c);
REC_API void mode_clocks_in_steps(CPU* c);
REC_API u32 mode_sensors_memory(CPU* c);
REC_API void mode_sensors_list(CPU* c);
REC_API u32 mode_sensor_take(CPU* c);
REC_API u32 mode_sensor_first(CPU* c);
REC_API u32 mode_sensor_next_of(CPU* c);
REC_API u32 mode_sensor_first_of(CPU* c);
REC_API u32 mode_rule_record(CPU* c);
REC_API u32 mode_rules_memory(CPU* c);
REC_API void mode_rules_list(CPU* c);
REC_API u32 mode_rule_take(CPU* c);
REC_API void mode_rule_free(CPU* c);
REC_API void mode_rule_end(CPU* c);
REC_API u32 mode_rule_first(CPU* c);
REC_API u32 mode_rule_next(CPU* c);
REC_API u32 mode_ending_clear(CPU* c);
REC_API u32 mode_endings_memory(CPU* c);
REC_API void mode_endings_list(CPU* c);
REC_API u32 mode_ending_take(CPU* c);
REC_API void mode_ending_free(CPU* c);
REC_API void mode_ending_end(CPU* c);
REC_API u32 mode_vehicles_list(CPU* c);
REC_API u32 mode_vehicles_memory(CPU* c);
REC_API u32 mode_sensor_read(CPU* c);        // mode_script.cpp, and the rest of these
REC_API void mode_sensor_read_lists(CPU* c);
REC_API void mode_script_load(CPU* c);       // mode_load.cpp, and the next twelve
REC_API void mode_load_rule(CPU* c);
REC_API void mode_load_type_change(CPU* c);
REC_API void mode_load_sensor(CPU* c);
REC_API void mode_load_condition(CPU* c);
REC_API void mode_load_ending(CPU* c);
REC_API void mode_load_burnt_places(CPU* c);
REC_API void mode_load_vehicle_turned(CPU* c);
REC_API void mode_load_ground_animation(CPU* c);
REC_API void mode_load_scenery_change(CPU* c);
REC_API void mode_load_steam(CPU* c);
REC_API u32 mode_condition_on_counter(CPU* c);
REC_API u32 mode_condition_on_clock(CPU* c);
REC_API u32 mode_zone_sensor_read(CPU* c);
REC_API void mode_zone_sensor_read_lists(CPU* c);
REC_API u32 mode_counter_new(CPU* c);
REC_API u32 mode_clock_new(CPU* c);
REC_API u32 mode_rule_read(CPU* c);
REC_API void mode_rule_read_lists(CPU* c);
REC_API u32 mode_ending_read(CPU* c);
REC_API void mode_ending_no_units(CPU* c);
REC_API void mode_ending_time(CPU* c);
REC_API u32 mode_limit_reached(CPU* c);
REC_API void mode_ending_spent(CPU* c);
REC_API u32 mode_nearest_crate_zone(CPU* c);  // mode_deeds.cpp, and the rest of these
REC_API void mode_switch_crate_zones(CPU* c);
REC_API void mode_rule_forget(CPU* c);
REC_API void mode_send_units(CPU* c);
REC_API void mode_bring_vehicles(CPU* c);
REC_API u32 mode_take_unit_away(CPU* c);
REC_API void mode_drop_black_crates(CPU* c);
REC_API void mode_paint_for_nobody(CPU* c);
REC_API void mode_show_owner(CPU* c);
REC_API void mode_hand_zones_over(CPU* c);
REC_API void mode_give_first_zones(CPU* c);
REC_API u32 mode_nearest_zone_of(CPU* c);
REC_API u32 mode_count_not_of(CPU* c);

// Lists of a match's rules that the game has room for four in (recomp/mode_limits.inc). The first four stay where they were,
// so that a match which needs no more is the same as ever; the others have their place here. offset: in bytes from the list
const u32 MATCH_LIST_ROOM = 4;
const u32 MORE_SHOWN_WINNERS = PORT_RAM + 0x70000;   // u16 each: up to 31 in all, the most their count holds
const u32 MORE_WINNERS = PORT_RAM + 0x70040;         // u32 each: up to 12 in all, the most teams there are (team_table.h)
inline u32 match_list_place(u32 list, u32 offset, u32 entry_bytes, u32 more) {
    const u32 room = MATCH_LIST_ROOM * entry_bytes;
    return offset < room ? list + offset : more + (offset - room);
}
inline u32 winner_place(u32 list, u32 offset) { return match_list_place(list, offset, 4, MORE_WINNERS); }
inline u32 shown_winner_place(u32 list, u32 offset) { return match_list_place(list, offset, 2, MORE_SHOWN_WINNERS); }
// The level's file has the numbers of its start actions one after another, and is there until they are done: from the fifth on
// they are read from it, and what the game copies there is what is there already
const u32 LEVEL_START_ACTIONS = 40;
inline u32 start_action_place(u32 list, u32 offset, u32 level_header) {
    const u32 in_file = level_header + LEVEL_START_ACTIONS;
    return match_list_place(list, offset, 4, in_file + MATCH_LIST_ROOM * 4);
}
// The zones a place lies in are listed (GAME 800EC824) on the stack of whoever asks, with room for two: from the third on the
// list goes on here. It is read before anyone asks again
const u32 MORE_ZONES_HERE = PORT_RAM + 0x7A000;      // u32 each: up to 2048, the most records of a level's script
inline u32 zone_here_place(u32 list, u32 offset) { return offset < 8 ? list + offset : MORE_ZONES_HERE + (offset - 8); }
// A rule, a sensor or an ending with a longer list than its record has room for goes on in more records, its parts
// (tbmap.h, split_script). Which goes on in which is kept here while the level is played. Only the port's own engine
// knows of them, so a level with parts is always run by it.
const u32 SCRIPT_RECORDS_MOST = 2048;
const u32 PART_AFTER = PORT_RAM + 0x7C000;           // u16 for each record of each kind: the number of its next part + 1, 0 none
const u32 SCRIPT_HAS_PARTS = PART_AFTER + 3 * SCRIPT_RECORDS_MOST * 2;     // u32: how many there are
const u32 FIRST_PART = SCRIPT_HAS_PARTS + 4;         // u32 for each kind: the number of its first part ...
const u32 PART_COUNT = FIRST_PART + 3 * 4;           // ... and how many follow. After them come the records the game adds
REC_API u32 script_loaded(u32 level_header);
REC_API u32 mode_zones_at(CPU* c);
REC_API u32 mode_sensor_takes_type(CPU* c);
REC_API u32 counted_unit_place(u32 some_sensor, u32 offset);   // where a sensor keeps a unit it counted (mode_rules.cpp)
REC_API u32 mode_team_alone(CPU* c);

static inline bool rules_are_ours() { return ours(OURS_RULES) || mem_read32(SCRIPT_HAS_PARTS) != 0; }

// The operations of a level's conditions that the game doesn't have (rule_operations.cpp says what each one does). A level
// that uses one runs on either engine: the game's asks ours for these alone.
const u32 FIRST_NEW_OPERATION = 32, OPERATIONS_END = 36;
const u32 OWNER_OF_THE_ZONE = 0xFFFF;              // in place of a team's number: the team that owns the zone of sensor A
static inline bool is_new_operation(u32 some_condition) {
    const u32 OPERATION = 12;                      // condition::operation: the game's code has no game_records.h
    return mem_read32(some_condition + OPERATION) >= FIRST_NEW_OPERATION;
}
REC_API bool new_operation_holds(u32 some_condition);
REC_API void new_operation_act(u32 some_condition);

// What sets the types of battle apart (battle_types.cpp has a card for each type). recomp/battle_types.inc puts these in
// the place of the game's own comparisons.
namespace battle_trait {
enum BattleTrait : u32 {
    IS_MISSION,            // people with a name, no limit of points; an end, a pause menu and counters of its own
    GHOSTS,                // in place of the last member of a player's team that dies a ghost comes
    ENDS_WITHOUT_PLAYERS,  // it is over once no player's team is left
    SHOWS_COUNTERS,        // the screen has three counters for each team
    SHUFFLED_TEAMS,        // which team starts where is drawn
    BARE_GROUND,           // no weapons lie on the ground at the start
    HIDDEN_POWERUPS,       // a crate's power-up looks like a question mark
    SENDS_UNITS,           // the level's rules can send units
    NEVER_BEATEN,          // a team without Buddies stays in and gets new ones
    CAPTIVES,              // units to be captured
    HELD_ZONES,            // zones that a team holds
    NO_STUNS,              // a blow stuns nobody
    BALL,                  // a ball, and minds of the computers that play with it
};
}
REC_API bool battle_type_has(u32 type, u32 trait);
// The number of a type that no code looks for
const u16 NO_BATTLE_TYPE = 0xFFFF;
// asked: the number the game's code compares the type's with. It gets that one when the type has the trait
inline u16 battle_type_as(u32 trait, u16 asked, u16 type) {
    if (battle_type_has(type, trait)) return asked;
    return type == asked ? NO_BATTLE_TYPE : type;
}
inline u16 type_if_mission(u32 at) { return battle_type_as(battle_trait::IS_MISSION, 0, mem_read16(at)); }
inline u16 type_if_ghosts(u32 at) { return battle_type_as(battle_trait::GHOSTS, 1, mem_read16(at)); }
inline u16 type_if_ends_without_players(u32 at) { return battle_type_as(battle_trait::ENDS_WITHOUT_PLAYERS, 1, mem_read16(at)); }
inline u16 type_if_counters(u32 at) { return battle_type_as(battle_trait::SHOWS_COUNTERS, 1, mem_read16(at)); }
inline u16 type_if_mission_or_counters(u32 at) { return battle_type_as(battle_trait::IS_MISSION, 0, type_if_counters(at)); }
inline u16 type_if_shuffled_teams(u32 at) { return battle_type_as(battle_trait::SHUFFLED_TEAMS, 1, mem_read16(at)); }
inline u16 type_if_bare_ground(u32 at) { return battle_type_as(battle_trait::BARE_GROUND, 1, mem_read16(at)); }
inline u16 type_if_hidden_powerups(u32 at) { return battle_type_as(battle_trait::HIDDEN_POWERUPS, 1, mem_read16(at)); }
inline u16 type_if_sends_units(u32 at) { return battle_type_as(battle_trait::SENDS_UNITS, 0, mem_read16(at)); }
inline u16 type_if_never_beaten(u32 at) { return battle_type_as(battle_trait::NEVER_BEATEN, 3, mem_read16(at)); }
inline u16 type_if_captives(u32 at) { return battle_type_as(battle_trait::CAPTIVES, 2, mem_read16(at)); }
inline u16 type_if_held_zones(u32 at) { return battle_type_as(battle_trait::HELD_ZONES, 3, mem_read16(at)); }
inline u16 type_if_no_stuns(u32 at) { return battle_type_as(battle_trait::NO_STUNS, 4, mem_read16(at)); }
inline u16 type_if_ball(u32 at) { return battle_type_as(battle_trait::BALL, 4, mem_read16(at)); }
inline u16 type_if_ball_or_captives(u32 at) { return battle_type_as(battle_trait::BALL, 4, type_if_captives(at)); }

// The units that the rules send (sent_units.cpp)
REC_API bool sent_unit_left_out(u32 type);
REC_API u32 sent_unit_group(u32 type, u32 index);
const u32 TYPES_WITH_MOVES = PORT_RAM + 0x71000;     // u32 each: up to 62, every type there is
REC_API u32 types_with_moves_list(u32 stack_list);
