// mode_script.cpp - the rewrite's rules family: a level's mission script is read into the records of its sensors, rules and
// endings (game_records.h; where they are: mode_lists.cpp, what they do: mode_rules.cpp). The script itself, record by record,
// is described in the level editor's docs/FORMATS.md, "Mission script": here, what of it goes where.
#include "game/battle/map/level_parts.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/teams/teams.h"

namespace {

const u32 CONDITIONS = ra(0x8011A378u), SENSORS = ra(0x8011A37Cu);   // -> the first record
const u32 LIMIT_CONDITION = ra(0x801197FCu);         // -> the condition that holds when time or points are up
const u32 HALF_7F6 = ra(0x801197F6u);
const u32 GROUND_ANIMATIONS = ra(0x800BCB44u);       // -> the first animation of the ground
constexpr u32 GROUND_ANIMATION_BYTES = 208;
const u32 TEAMS_THAT_SCORE = ra(0x800C04B0u);        // how many teams the battle has

const u32 SENSOR_ROUTINES = ra(0x800C6558u);         // the tables of the routines of a sensor (sensor::routines),
const u32 ZONE_SENSOR_ROUTINES = ra(0x800C6538u);    // of one with zones,
const u32 RULE_ROUTINES = ra(0x800C6598u);           // and of a rule (rule::routines)

const u32 ROUTINE_TAKE_SENSOR = ra(0x800EBBC0u), ROUTINE_TAKE_ENDING = ra(0x800EFE20u);   // () -> it
const u32 ROUTINE_CLEAR_ENDING = ra(0x800F0698u);    // (it)
const u32 ROUTINE_NEW_CONDITION = ra(0x800728F8u);   // (an operation, a value) -> it, about a new counter ...
const u32 ROUTINE_NEW_CLOCK = ra(0x80072954u);       // ... or about a new clock
const u32 ROUTINE_CONDITION_HOLDS = ra(0x80072528u); // (it)
const u32 ROUTINE_COUNT_VEHICLES = ra(0x800EC4F4u), ROUTINE_COUNT_ITEMS = ra(0x800EC59Cu);   // (a sensor)

const u32 ROUTINE_BEGIN_WATCHER = ra(0x80074AB0u);   // (a record): it can be told when a thing it points at ends
const u32 ROUTINE_JOIN_WATCHERS = ra(0x80074B0Cu);   // (it): from now on it is
const u32 ROUTINE_POINTS_AT = ra(0x80074B30u);       // (it, a thing)
const u32 ROUTINE_NEAREST_SCENERY = ra(0x800ABD20u); // (where it goes, -> a place, 0, how far at most)
const u32 ROUTINE_NEAREST_VEHICLE = ra(0x800F27D0u); // (-> a place, 0) -> it
const u32 ROUTINE_NEAREST_CRATE_ZONE = ra(0x800EE510u);   // (a rule, x, z) -> the nearest that is not the rule's yet
const u32 ROUTINE_BODY_RADIUS = ra(0x80081428u);     // (a body)
const u32 ROUTINE_PAINT_FOR_NOBODY = ra(0x800EF93Cu); // (a rule): its objects have no team's colour
const u32 ROUTINE_TURN_OBJECTS = ra(0x800EF848u);    // (a rule): its objects lie down
const u32 ROUTINE_PROGRESS = ra(0x800431E4u);        // () -> what the story's player has done so far (progress)

// The script's lists, one after the other: each reads its numbers and goes on
class Reader {
public:
    explicit Reader(u32 at) : at_(at) {}
    u32 at() const { return at_; }
    u32 word(u32 index) const { return mem_read32(at_ + index * WORD); }
    u16 half(u32 index) const { return mem_read16(at_ + index * WORD); }   // most of its numbers are words with a short one inside
    void go_on(u32 words) { at_ += words * WORD; }

private:
    static constexpr u32 WORD = 4;
    u32 at_;
};

// ---------------------------------------------------------------- places on the map
// The script has them in half-tiles from a corner, x from the left and z from the far end or the near one
constexpr u32 HALF_TILE_SHIFT = 8;
s16 across(u32 x) { return (s16)((x << HALF_TILE_SHIFT) - MAP_HX); }
s16 from_far_end(u32 z) { return (s16)(MAP_HZ - (z << HALF_TILE_SHIFT)); }
u32 last_half_tile() { return MAP_H * 2 - 1; }
s16 row_from_near_end(u32 z) { return (s16)(((last_half_tile() - z) << HALF_TILE_SHIFT) - MAP_HZ); }

void put_on_ground(CPU* c, u32 place, s16 x, s16 z) {
    position::x.set(place, x);
    position::z.set(place, z);
    position::y.set(place, (s16)ground_height(c, place));
}

// ---------------------------------------------------------------- the sensors
constexpr u32 WORDS_OF_A_LISTED = 2;                 // a type of unit, a team or a vehicle; an item has one

// The teams it looks for, or groups of the level's units, which the script counts from 0 too. A team that does not play is
// left out
void read_teams(u32 some_sensor, Reader& script) {
    constexpr u32 EVERY_TEAM = 0xFFFFFFFF;
    const s32 listed = sensor::teams_listed(some_sensor);
    if ((u32)listed == EVERY_TEAM) return;
    u32 kept = 0;
    for (s32 i = 0; i < listed; i++) {
        const bool is_group = script.word(1) != 0;
        const u16 number = (u16)(script.half(0) + (is_group ? FIRST_GROUP : 0));
        sensor::teams.set(some_sensor, kept, number);
        if (is_group || number < mem_read32(TEAMS_THAT_SCORE)) kept++;
        script.go_on(WORDS_OF_A_LISTED);
    }
    if ((s32)kept != listed) sensor::teams_listed.set(some_sensor, (s16)kept);
}

void read_what_it_looks_for(CPU* c, u32 some_sensor, u32 file) {
    Reader script(file + sensor_in_file::LISTS);
    for (u32 i = 0; i < sensor::types_listed(some_sensor); i++, script.go_on(WORDS_OF_A_LISTED))
        sensor::types.set(some_sensor, i, script.half(0));
    read_teams(some_sensor, script);
    for (s32 i = 0; i < sensor::vehicles_listed(some_sensor); i++, script.go_on(WORDS_OF_A_LISTED))
        sensor::vehicles.set(some_sensor, (u32)i, script.half(0));
    for (s32 i = 0; i < sensor::items_listed(some_sensor); i++, script.go_on(1))
        sensor::items.set(some_sensor, (u32)i, script.half(0));
    if (sensor::items_listed(some_sensor)) call_game(c, ROUTINE_COUNT_ITEMS, some_sensor);
    const bool on_map = !sensor::zone_count(some_sensor) && sensor::on(some_sensor);
    if (sensor::vehicles_listed(some_sensor) > 0 && on_map) call_game(c, ROUTINE_COUNT_VEHICLES, some_sensor);
    else sensor::vehicles_in.set(some_sensor, 0);
}

// Its head
void read_sensor(u32 some_sensor, u32 file) {
    constexpr u16 NOT_COUNTED_YET = 666;
    sensor::routines.set(some_sensor, SENSOR_ROUTINES);
    sensor::zone_count.set(some_sensor, (u16)sensor_in_file::zone_count(file));
    sensor::count.set(some_sensor, sensor_in_file::types_listed(file) ? NOT_COUNTED_YET : 0);
    sensor::on.set(some_sensor, (s16)sensor_in_file::on(file));
    sensor::types_listed.set(some_sensor, (u16)sensor_in_file::types_listed(file));
    sensor::teams_listed.set(some_sensor, (s16)sensor_in_file::teams_listed(file));
    sensor::items_listed.set(some_sensor, (s16)sensor_in_file::items_listed(file));
    sensor::vehicles_listed.set(some_sensor, (s16)sensor_in_file::vehicles_listed(file));
    const u32 mode = sensor_in_file::mode(file);
    sensor::mode.set(some_sensor, mode);
    sensor::who.set(some_sensor, sensor_in_file::who(file));
    const bool looks_for_teams = mode != sensor::GOAL && sensor_in_file::teams_listed(file);
    sensor::teams_in.set(some_sensor, looks_for_teams ? (u16)(mem_read32(GROUP_COUNT) + 1) : 0);   // more than there are: not counted yet
    sensor::units_in.set(some_sensor, 0);
    sensor::teams_met.set(some_sensor, 0);
    sensor::owner.set(some_sensor, (s16)sensor_in_file::owner(file));
    const bool looks_for_nothing = !sensor::any_units_listed(some_sensor) && !sensor::any_things_listed(some_sensor);
    if (looks_for_nothing && mode != sensor::CLOCK) {
        sensor::mode.set(some_sensor, sensor::NOTHING);
        sensor::count.set(some_sensor, 0);
    }
    sensor::flags.set(some_sensor, 0);
    sensor::vehicles_in.set(some_sensor, 0);
    sensor::taken_before.set(some_sensor, 0);
    sensor::taken.set(some_sensor, 0);
}

// The zones, each by its corner and its size. In the script z grows the other way
void read_zones(u32 some_sensor, Reader script) {
    constexpr u32 WORDS_OF_A_ZONE = 4;
    const u32 zones = sensor::zone_count(some_sensor);
    u32 middles_x = 0, middles_z = 0;
    for (u32 i = 0; i < zones; i++, script.go_on(WORDS_OF_A_ZONE)) {
        const u32 left = script.word(0), wide = script.word(2), high = script.word(3);
        const u32 top = last_half_tile() - high - script.word(1);
        sensor::zone_left.set(some_sensor, i, (s16)left);
        sensor::zone_top.set(some_sensor, i, (s16)top);
        sensor::zone_right.set(some_sensor, i, (s16)(left + wide));
        sensor::zone_bottom.set(some_sensor, i, (s16)(top + high));
        middles_x += left + (u32)((s32)wide / 2);
        middles_z += top + (u32)((s32)high / 2);
    }
    if (!zones) return;                              // the console's game stops at such a script
    sensor::middle_x.set(some_sensor, across((u32)((s16)middles_x / (s32)zones)));
    sensor::middle_z.set(some_sensor, (s16)(((s16)middles_z / (s32)zones << HALF_TILE_SHIFT) - MAP_HZ));
}

// ---------------------------------------------------------------- the rules
// The scenery it switches or that must be wrecked first. What the rule gives is shown in the middle of them; the game has the
// last one's place only, and divides that
void read_objects(CPU* c, u32 some_rule, Reader& script) {
    constexpr u32 ANY_DISTANCE = 0x7FFFFFFF, FOUND_AT = 8;
    const StackRoom room(c, 2 * position::SIZE);
    const u32 place = room.address();
    const u32 count = rule::object_count(some_rule);
    for (u32 i = 0; i < count; i++, script.go_on(2)) {
        const s16 x = across(script.word(0)), z = from_far_end(script.word(1));
        rule::shown_x.set(some_rule, x);
        rule::shown_z.set(some_rule, z);
        put_on_ground(c, place, x, z);
        c->r[6] = 0;
        c->r[7] = ANY_DISTANCE;
        call_game(c, ROUTINE_NEAREST_SCENERY, place + FOUND_AT, place);
        const u32 object = mem_read32(place + FOUND_AT);
        rule::objects.set(some_rule, i, object);
        call_game(c, ROUTINE_POINTS_AT, some_rule, object);
    }
    if (!count) return;
    rule::shown_x.set(some_rule, (s16)(rule::shown_x(some_rule) / (s32)count));
    rule::shown_z.set(some_rule, (s16)(rule::shown_z(some_rule) / (s32)count));
}

bool waits_for_zone(u32 some_rule) {
    for (u32 i = 0; i < rule::condition_count(some_rule); i++)
        if (condition::operation(rule::conditions(some_rule, i)) == condition::ZONE_JUST_TAKEN) return true;
    return false;
}

// What stands in a zone to take is a little slimmer, so that one can get round it
void slim_objects(CPU* c, u32 some_rule) {
    constexpr u32 KEPT = 1845;                       // of 2048
    for (u32 i = 0; i < rule::object_count(some_rule); i++) {
        const u32 its_body = rule::objects(some_rule, i) + thing::BODY;
        if (body::shape(its_body) != body::PILLAR) continue;
        const u32 radius = (call_game(c, ROUTINE_BODY_RADIUS, its_body) * KEPT >> 11) & 0xFFFF;
        body::radius.set(its_body, (u16)radius);
        body::radius_squared.set(its_body, radius * radius);
    }
}

void read_vehicles(CPU* c, u32 some_rule, Reader& script) {
    const StackRoom room(c, position::SIZE);
    const u32 place = room.address();
    for (u32 i = 0; i < rule::vehicle_count(some_rule); i++, script.go_on(2)) {
        put_on_ground(c, place, across(script.word(0)), row_from_near_end(script.word(1)));
        const u32 the_vehicle = call_game(c, ROUTINE_NEAREST_VEHICLE, place, 0);
        rule::vehicles.set(some_rule, i, the_vehicle);
        call_game(c, ROUTINE_POINTS_AT, some_rule, the_vehicle);
    }
}

void read_crate_zones(CPU* c, u32 some_rule, Reader& script) {
    const u32 count = rule::crate_zone_count(some_rule);
    for (u32 i = 0; i < count; i++) rule::crate_zones.set(some_rule, i, 0);
    for (u32 i = 0; i < count; i++, script.go_on(2)) {
        c->r[6] = script.word(1);
        const u32 the_zone = call_game(c, ROUTINE_NEAREST_CRATE_ZONE, some_rule, script.word(0));
        rule::crate_zones.set(some_rule, i, the_zone);
        if (rule::mode(some_rule) == rule::START_CRATE_ZONE) zone::closed.set(the_zone, 1);   // until then
    }
}

// Of what it brings: which type, how many and where
void read_sent(CPU* c, u32 sent, Reader& script) {
    rule_sends::type.set(sent, script.half(0));
    rule_sends::count.set(sent, script.half(1));
    put_on_ground(c, sent + rule_sends::PLACE, across(script.word(2)), from_far_end(script.word(3)));
    script.go_on(4);
}

void read_black_crates(u32 some_rule, Reader& script) {
    constexpr s16 HIGH_UP = -4000;
    for (u32 i = 0; i < rule::black_crate_count(some_rule); i++, script.go_on(4)) {
        const u32 falls = rule::black_crate(some_rule, i);
        rule_drops::x.set(falls, across(script.word(0)));
        rule_drops::y.set(falls, HIGH_UP);
        rule_drops::z.set(falls, row_from_near_end(script.word(1)));
        rule_drops::pick.set(falls, (s16)script.half(3));
    }
}

void read_strengths(u32 some_rule, Reader& script) {
    constexpr u32 STEP_64THS = 6;
    for (u32 i = 0; i < rule::strength_count(some_rule); i++, script.go_on(2)) {
        rule::strength_sensors.set(some_rule, i, mem_read32(SENSORS) + script.half(0) * sensor::SIZE);
        rule::strength_values.set(some_rule, i, (s32)(script.word(1) << STEP_64THS));
    }
}

// Objects that a rule switches on are off until then
void begin_objects(CPU* c, u32 some_rule) {
    constexpr u32 MAP_THEY_LIE_DOWN = 45, MAP_THEY_WAIT = 29;
    const u32 mode = rule::mode(some_rule), map = setup::map(MATCH_SETUP);
    if (mode == rule::PAINT_OBJECTS) {
        call_game(c, ROUTINE_PAINT_FOR_NOBODY, some_rule);
    } else if (mode == rule::OBJECTS_ON) {
        if (setup::has(MATCH_SETUP, battle_trait::HELD_ZONES)) {
            if (map == MAP_THEY_LIE_DOWN) call_game(c, ROUTINE_TURN_OBJECTS, some_rule);
        } else if (map != MAP_THEY_WAIT) {
            rule::state.set(some_rule, rule::DONE);
        }
    }
}

// ---------------------------------------------------------------- the endings
void list_all_teams(u32 some_ending, u32 count) {
    for (u32 i = 0; i < count; i++) ending::teams.set(some_ending, i, (u16)i);
}

// Whether it is the last of the story's missions: all the others are won, with their bonus goal
bool is_last_mission(CPU* c) {
    constexpr u32 MISSIONS = 32;
    for (u32 map = 0; map < MISSIONS; map++) {
        if (map == setup::map(MATCH_SETUP)) continue;
        const u32 done = call_game(c, ROUTINE_PROGRESS);
        if (!(progress::won(done) >> map & 1) || !(progress::won_with_bonus(done) >> map & 1)) return false;
    }
    return true;
}

// An ending that every team loses when a condition holds. -> it
u32 new_lost_by_all(CPU* c) {
    const u32 one = call_game(c, ROUTINE_TAKE_ENDING);
    call_game(c, ROUTINE_CLEAR_ENDING, one);
    const u32 players = setup::players(MATCH_SETUP);
    ending::type.set(one, ending::LOSE);
    ending::team_count.set(one, (s16)players);
    list_all_teams(one, players);
    ending::condition_count.set(one, 1);
    return one;
}

}  // namespace

// ---------------------------------------------------------------- the sensors
// GAME 800EC1C4 (it, its record in the script) -> it
void mode_sensor_read(CPU* c) {
    const u32 some_sensor = c->r[4], file = c->r[5];
    read_sensor(some_sensor, file);
    c->r[2] = some_sensor;
}

// GAME 800EC638 (it, its record in the script): what it looks for
void mode_sensor_read_lists(CPU* c) {
    const u32 some_sensor = c->r[4], file = c->r[5];
    read_what_it_looks_for(c, some_sensor, file);
}

// GAME 800ED098 (one with zones, its record in the script) -> it
void mode_zone_sensor_read(CPU* c) {
    constexpr s32 IN_64THS = 64, STEPS_IN_A_SECOND = 25;
    const u32 some_sensor = c->r[4], file = c->r[5];
    read_sensor(some_sensor, file);
    sensor::routines.set(some_sensor, ZONE_SENSOR_ROUTINES);
    const u32 mode = sensor::mode(some_sensor);
    const s32 strength = (s32)sensor_in_file::strength(file);
    if (mode == sensor::HEALTH_ZONE) sensor::strength.set(some_sensor, (u32)(product(strength, IN_64THS) / STEPS_IN_A_SECOND));
    else if (mode == sensor::TEMPERATURE_ZONE) sensor::strength.set(some_sensor, (u32)strength);
    sensor::teams_in.set(some_sensor, 0);
    sensor::count.set(some_sensor, 0);
    c->r[2] = some_sensor;
}

// GAME 800ED204 (one with zones, its record in the script): what it looks for, and where
void mode_zone_sensor_read_lists(CPU* c) {
    constexpr s16 NO_TEAM = 0x7FFF;
    const u32 some_sensor = c->r[4], file = c->r[5];
    read_what_it_looks_for(c, some_sensor, file);
    Reader script(file + sensor_in_file::LISTS);
    script.go_on(sensor::types_listed(some_sensor) * WORDS_OF_A_LISTED);
    // as many as it kept: with a team left out the game reads the zones from the wrong place
    if (sensor::teams_listed(some_sensor) >= 0) script.go_on((u32)sensor::teams_listed(some_sensor) * WORDS_OF_A_LISTED);
    script.go_on(sensor_in_file::vehicles_listed(file) * WORDS_OF_A_LISTED + sensor_in_file::items_listed(file));
    sensor::middle_x.set(some_sensor, 0);
    sensor::middle_z.set(some_sensor, 0);
    read_zones(some_sensor, script);
    if (!setup::has(MATCH_SETUP, battle_trait::CAPTIVES) || sensor::mode(some_sensor) != sensor::GOAL) return;
    if ((u32)(s32)sensor::owner(some_sensor) < setup::teams(MATCH_SETUP)) return;
    sensor::owner.set(some_sensor, NO_TEAM);         // the pen of a team that does not play
    sensor::zone_count.set(some_sensor, 0);
}

// GAME 800ECEA0 () -> a new one that counts the units of all the players' teams
void mode_counter_new(CPU* c) {
    const u32 one = call_game(c, ROUTINE_TAKE_SENSOR);
    sensor::routines.set(one, SENSOR_ROUTINES);
    sensor::on.set(one, sensor::ALWAYS_ON);
    for (const auto& number : {sensor::zone_count, sensor::count, sensor::units_in, sensor::types_listed, sensor::vehicles_in})
        number.set(one, 0);
    sensor::teams_in.set(one, (u16)mem_read32(GROUP_COUNT));
    sensor::vehicles_listed.set(one, 0);
    sensor::items_listed.set(one, 0);
    sensor::mode.set(one, sensor::ON_MAP);
    sensor::who.set(one, sensor::EVERYBODY);
    const u16 players = setup::players(MATCH_SETUP);
    sensor::teams_listed.set(one, (s16)players);
    for (u32 i = 0; i < players; i++) sensor::teams.set(one, i, (u16)i);
    c->r[2] = one;
}

// GAME 800ECF50 () -> a new clock, which runs
void mode_clock_new(CPU* c) {
    const u32 one = call_game(c, ROUTINE_TAKE_SENSOR);
    sensor::routines.set(one, SENSOR_ROUTINES);
    sensor::on.set(one, sensor::ALWAYS_ON);
    for (const auto& number : {sensor::zone_count, sensor::units_in, sensor::types_listed, sensor::teams_in, sensor::vehicles_in,
                               sensor::count})
        number.set(one, 0);
    for (const auto& listed : {sensor::teams_listed, sensor::vehicles_listed, sensor::items_listed}) listed.set(one, 0);
    sensor::mode.set(one, sensor::CLOCK);
    sensor::flags.set(one, sensor::CLOCK_RUNS);
    c->r[2] = one;
}

// ---------------------------------------------------------------- the rules
// GAME 800EDD6C (it, its record in the script) -> it: its head, how many of each it has
void mode_rule_read(CPU* c) {
    const u32 one = c->r[4], file = c->r[5];
    call_game(c, ROUTINE_BEGIN_WATCHER, one);
    rule::routines.set(one, RULE_ROUTINES);
    rule::mode.set(one, rule_in_file::mode(file));
    rule::crate_zone_count.set(one, rule_in_file::crate_zone_count(file));
    rule::place_unit_count.set(one, rule_in_file::place_unit_count(file));
    rule::object_count.set(one, rule_in_file::object_count(file));
    rule::vehicle_count.set(one, rule_in_file::vehicle_count(file));
    rule::sent_vehicle_count.set(one, rule_in_file::sent_vehicle_count(file));
    rule::condition_count.set(one, rule_in_file::condition_count(file));
    rule::unit_count.set(one, rule_in_file::unit_count(file));
    rule::black_crate_count.set(one, rule_in_file::black_crate_count(file));
    rule::animation_count.set(one, rule_in_file::animation_count(file));
    rule::ready_count.set(one, rule_in_file::ready_count(file));
    rule::strength_count.set(one, rule_in_file::strength_count(file));
    rule::owner_points.set(one, (s16)rule_in_file::owner_points(file));
    rule::other_points.set(one, (s16)rule_in_file::other_points(file));
    rule::state.set(one, 0);
    rule::objects_off.set(one, 0);
    rule::points_owner.set(one, rule::NO_OWNER);
    rule::points_zone.set(one, 0);
    call_game(c, ROUTINE_JOIN_WATCHERS, one);
    c->r[2] = one;
}

// GAME 800EDE64 (it, its record in the script): its lists, which follow each other in this order
void mode_rule_read_lists(CPU* c) {
    const u32 one = c->r[4], file = c->r[5];
    Reader script(file + rule_in_file::LISTS);
    rule::shown_x.set(one, 0);
    rule::shown_z.set(one, 0);
    read_crate_zones(c, one, script);
    for (u32 i = 0; i < rule::unit_count(one); i++, script.go_on(2)) {
        rule::unit_types.set(one, i, script.half(0));
        rule::unit_counts.set(one, i, script.half(1));
    }
    for (u32 i = 0; i < rule::place_unit_count(one); i++) read_sent(c, rule::units_sent(one, i), script);
    for (u32 i = 0; i < rule::condition_count(one); i++, script.go_on(1))
        rule::conditions.set(one, i, mem_read32(CONDITIONS) + script.half(0) * condition::SIZE);
    read_objects(c, one, script);
    if (rule::object_count(one) && waits_for_zone(one)) slim_objects(c, one);
    read_vehicles(c, one, script);
    read_black_crates(one, script);
    for (u32 i = 0; i < rule::animation_count(one); i++, script.go_on(1))
        rule::animations.set(one, i, mem_read32(GROUND_ANIMATIONS) + script.half(0) * GROUND_ANIMATION_BYTES);
    for (u32 i = 0; i < rule::ready_count(one); i++, script.go_on(1)) rule::ready_as_in_script.set(one, i, script.word(0));
    read_strengths(one, script);
    for (u32 i = 0; i < rule::sent_vehicle_count(one); i++) read_sent(c, rule::vehicles_sent(one, i), script);
    begin_objects(c, one);
}

// ---------------------------------------------------------------- the endings
// GAME 800F06F0 (it, its record in the script) -> it
void mode_ending_read(CPU* c) {
    constexpr u32 LAST_MAP = 30;
    constexpr u8 TEXT_LAST_MAP_IS_LAST = 55, TEXT_ALL_IS_WON = 56;
    const u32 one = c->r[4], file = c->r[5];
    ending::type.set(one, ending_in_file::type(file));
    ending::condition_count.set(one, (u16)(s16)ending_in_file::condition_count(file));
    ending::team_count.set(one, ending_in_file::team_count(file));
    ending::unlock_count.set(one, (u16)(s16)ending_in_file::unlock_count(file));
    ending::unlock_options.set(one, ending::TEXT_WHEN_WON, ending_in_file::text_when_won(file));
    ending::unlock_options.set(one, ending::TEXT_OF_PRIZE, ending_in_file::text_of_prize(file));
    ending::unlock_options.set(one, ending::TEXT_WHEN_LOST, ending_in_file::text_when_lost(file));
    ending::mission_count.set(one, ending_in_file::mission_count(file));
    Reader script(file + ending_in_file::LISTS);
    for (u32 i = 0; i < ending::condition_count(one); i++, script.go_on(1))
        ending::conditions.set(one, i, mem_read32(CONDITIONS) + script.half(0) * condition::SIZE);
    if (ending::team_count(one) > 0)
        for (s32 i = 0; i < ending::team_count(one); i++, script.go_on(1)) ending::teams.set(one, (u32)i, script.half(0));
    else
        list_all_teams(one, mem_read32(TEAMS_THAT_SCORE));
    for (u32 i = 0; i < ending::unlock_count(one); i++, script.go_on(1)) ending::unlocks.set(one, i, script.half(0));
    for (u32 i = 0; i < ending::mission_count(one); i++, script.go_on(1)) ending::missions.set(one, i, (u8)script.word(0));
    const bool is_won = setup::has(MATCH_SETUP, battle_trait::IS_MISSION) && ending::type(one) == ending::WIN;
    if (is_won && is_last_mission(c)) {
        const bool on_last_map = setup::map(MATCH_SETUP) == LAST_MAP;
        ending::unlock_options.set(one, ending::TEXT_WHEN_WON, on_last_map ? TEXT_LAST_MAP_IS_LAST : TEXT_ALL_IS_WON);
    }
    c->r[2] = one;
}

// GAME 800F1838 (): one is lost by whoever has no units left, though the script says nothing of it
void mode_ending_no_units(CPU* c) {
    constexpr u8 TEXT_NO_UNITS = 52;
    const u32 one = new_lost_by_all(c);
    ending::conditions.set(one, 0, call_game(c, ROUTINE_NEW_CONDITION, condition::EQUALS, 0));
    if (setup::has(MATCH_SETUP, battle_trait::IS_MISSION)) ending::unlock_options.set(one, ending::TEXT_WHEN_LOST, TEXT_NO_UNITS);
}

// GAME 800F18F4 (the script's head, 0 or what goes to HALF_7F6): the time is up some day. In the story the script says when, else
// the players do, unless they chose no limit
void mode_ending_time(CPU* c) {
    constexpr u32 MILLISECONDS_IN_A_STEP = 40;
    const u32 script = c->r[4], other = c->r[5];
    const bool story = setup::story(MATCH_SETUP) != 0;
    u32 milliseconds;
    if (story || setup::time_limit(MATCH_SETUP) < 0) {
        milliseconds = script_head::milliseconds(script);
        if (story) setup::time_limit.set(MATCH_SETUP, (s16)(milliseconds / MILLISECONDS_IN_A_STEP));
    } else {
        milliseconds = (u32)setup::time_limit(MATCH_SETUP) * MILLISECONDS_IN_A_STEP;
    }
    const u32 is_up = call_game(c, ROUTINE_NEW_CLOCK, condition::ABOVE, milliseconds);
    mem_write32(LIMIT_CONDITION, is_up);
    if (setup::points_limit(MATCH_SETUP) < 0) {
        setup::steps_left.set(MATCH_SETUP, setup::time_limit(MATCH_SETUP));
    } else {                                         // points end it: the clock stands still
        const u32 clock = condition::sensor_a(is_up);
        sensor::flags.set(clock, sensor::flags(clock) & ~sensor::CLOCK_RUNS);
    }
    if (other) mem_write16(HALF_7F6, (u16)other);
    else ending::conditions.set(new_lost_by_all(c), 0, is_up);
}

// GAME 800F02C0 () -> 1: the time or the points are up
void mode_limit_reached(CPU* c) {
    const u32 limit = mem_read32(LIMIT_CONDITION);
    c->r[2] = limit && call_game(c, ROUTINE_CONDITION_HOLDS, limit);
}

// GAME 800F1A44 (it): a bonus goal that was reached
void mode_ending_spent(CPU* c) {
    const u32 one = c->r[4];
    ending::type.set(one, ending::SPENT);
}
