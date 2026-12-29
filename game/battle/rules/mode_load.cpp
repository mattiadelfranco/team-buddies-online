// mode_load.cpp - the rewrite's rules family: a level's mission script is loaded. Its head says how many records of each sort
// follow (script_head); then they come one after the other, each behind the number of its sort. What becomes of a sensor, a
// rule or an ending is in mode_script.cpp; the level editor's docs/FORMATS.md, "Mission script", describes the file.
#include "rules.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/memory/battle_storage.h"
#include "game/data/disc_files.h"
#include "game/battle/camera/view_camera.h"
#include "game/battle/crates/special_crates.h"
#include "game/battle/effects/effects.h"
#include "game/battle/map/ground.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/physics/physics.h"
#include "game/battle/memory/lists.h"
#include "game/battle/teams/teams.h"
#include "game/battle/vehicles/vehicles.h"
#include <algorithm>

namespace {

const u32 CONDITIONS = ra(0x8011A378u), SENSORS = ra(0x8011A37Cu);   // -> the first record

// ---------------------------------------------------------------- the record that is read
// Who reads one is given where it stands, behind the number of its sort, and answers where the next begins
constexpr u32 WORD = 4, HALF_TILE_SHIFT = 8;

// Places are in half-tiles from the left and from the far end or the near one
s16 across(u32 x) { return (s16)((x << HALF_TILE_SHIFT) - MAP_HX); }
s16 from_far_end(u32 z) { return (s16)(MAP_HZ - (z << HALF_TILE_SHIFT)); }
s16 row_from_near_end(u32 z) { return (s16)(((MAP_H * 2 - 1 - z) << HALF_TILE_SHIFT) - MAP_HZ); }

const u32 SCENERY = ra(0x800BB40Cu), SCENERY_COUNT = ra(0x800BE000u);     // -> the first (scenery); s16

// What of the scenery stands there, 0 nothing
u32 scenery_at(CPU* c, s16 x, s16 z) {
    constexpr u32 ALONG_THE_GROUND = 0x5, NOT_IN_A_LINE = 0;
    const StackRoom room(c, position::SIZE);
    const u32 place = room.address();
    position::x.set(place, x);
    position::z.set(place, z);
    position::y.set(place, (s16)view_ours::height_under(shots::vector_at(place)));
    for (s32 i = 0; i < (s16)mem_read16(SCENERY_COUNT); i++) {
        const u32 object = mem_read32(SCENERY) + (u32)i * scenery::SIZE;
        const u32 within = physics::what_holds(object + thing::BODY, place, true, NOT_IN_A_LINE);
        if ((within & ALONG_THE_GROUND) == ALONG_THE_GROUND) return object;
    }
    return 0;
}

// ---------------------------------------------------------------- how long the records are
u32 words_of_rule(u32 file) {
    using namespace rule_in_file;
    return 2 * crate_zone_count(file) + 2 * unit_count(file) + 4 * place_unit_count(file) + 2 * object_count(file) +
           condition_count(file) + 2 * rule_in_file::vehicle_count(file) + 4 * black_crate_count(file) + animation_count(file) +
           ready_count(file) + 2 * strength_count(file) + unknown_count(file) + 4 * sent_vehicles(file);
}

u32 words_of_sensor(u32 file) {
    using namespace sensor_in_file;
    constexpr u32 EVERY_TEAM = ~0u;
    const u32 teams = teams_listed(file) == EVERY_TEAM ? 0 : teams_listed(file);
    return 2 * types_listed(file) + 2 * teams + 2 * vehicles_listed(file) + items_listed(file) + 4 * zone_count(file);
}

u32 words_of_ending(u32 file) {
    using namespace ending_in_file;
    const s32 listed = ending_in_file::team_count(file), teams = listed == ending::EVERY_TEAM ? 0 : listed;
    return (u32)(condition_count(file) + teams + unlock_count(file)) + mission_count(file);
}

// ---------------------------------------------------------------- the conditions
u32 sensor_numbered(u32 number) {
    constexpr u32 NONE = ~0u;
    return number == NONE ? 0 : mem_read32(SENSORS) + (number & 0xFFFF) * sensor::SIZE;
}

// ENG 80072464
void read_condition(u32 one, u32 file) {
    const u32 operation = condition_in_file::operation(file);
    s32 value = condition_in_file::value(file);
    const bool switches = operation == condition::LOWER_SWITCH || operation == condition::RAISE_SWITCH;
    if (switches && value == 0) value = 1;
    condition::sensor_a.set(one, sensor_numbered(condition_in_file::sensor_a(file)));
    condition::sensor_b.set(one, sensor_numbered(condition_in_file::sensor_b(file)));
    condition::operation.set(one, operation);
    condition::value.set(one, value);
    condition::always_true.set(one, 0);
}

// A condition that no script has; the sensor it is about is still to come
u32 new_condition(u32 operation, u32 value) {
    const u32 one = rules::take_condition();
    condition::sensor_b.set(one, 0);
    condition::always_true.set(one, 0);
    condition::value.set(one, (s32)value);
    condition::operation.set(one, operation);
    return one;
}

// ---------------------------------------------------------------- the sorts of records
enum Sort : u32 {
    RULE = 1, TYPE_CHANGE, SENSOR, CONDITION, WON, LOST, BURNT_PLACES, TEAM_ORDER, VEHICLE_TURNED, GROUND_ANIMATION,
    SCENERY_CHANGE, STEAM, BONUS, MOST_POINTS, FEWEST_POINTS                // from WON on where the numbers are those of ending::Type
};

// ---------------------------------------------------------------- each sort of record
u32 load_rule(CPU* c, u32 file) {
    const u32 one = rules::take_rule();
    rules::read_rule(one, file);
    rules::read_rule_lists(c, one, file);
    return file + rule_in_file::LISTS + words_of_rule(file) * WORD;
}

// The units of a type are back sooner or later than usual after they died
u32 load_type_change(u32 file) {
    const u32 UNIT_TYPES = ra(0x80119B00u);          // -> each type (unit_type)
    if (setup::has(MATCH_SETUP, battle_trait::SENDS_UNITS)) {
        const u32 type = mem_read32(UNIT_TYPES + type_change_in_file::type(file) * WORD);
        unit_type::comes_back_after.set(type, type_change_in_file::comes_back_after(file));
    }
    return file + type_change_in_file::SIZE;
}

u32 load_sensor(u32 file) {
    const u32 mode = sensor_in_file::mode(file);
    const bool with_zones = (mode >= sensor::IN_ZONES && mode <= sensor::ZONE_TO_TAKE) || mode == sensor::GOAL;
    const u32 one = rules::take_sensor();
    if (with_zones) {
        rules::read_zone_sensor(one, file);
        rules::read_zone_sensor_lists(one, file);
    } else {
        rules::read_sensor(one, file);
        rules::read_sensor_lists(one, file);
    }
    return file + sensor_in_file::LISTS + words_of_sensor(file) * WORD;
}

u32 load_condition(u32 file) {
    read_condition(rules::take_condition(), file);
    return file + condition_in_file::SIZE;
}

// The number of its sort is a part of it, how the battle ends, and it stands there
u32 load_ending(u32 file) {
    rules::read_ending(rules::take_ending(), file);
    return file + ending_in_file::LISTS + words_of_ending(file) * WORD;
}

// A part of the ground whose picture changes
u32 load_ground_animation(u32 file) {
    constexpr u32 WORDS = 8;
    const u32 one = terrain::new_animation();
    terrain::empty_animation(one);
    terrain::read_animation(one, file);
    return file + WORDS * WORD;
}

// Something of the scenery has the colour of a team, or more life or less than others of its type. When nothing stands there the
// game changes the console's own memory instead; we change nothing
u32 load_scenery_change(CPU* c, u32 file) {
    const u32 object = scenery_at(c, across(scenery_change_in_file::x(file)), from_far_end(scenery_change_in_file::z(file)));
    const s32 colour = scenery_change_in_file::colour(file), life = scenery_change_in_file::life(file);
    if (object && colour >= 0) {
        scenery::own_colour.set(object, (s16)colour);
        scenery::shown_colour.set(object, (s16)colour);
        scenery::flags.set(object, scenery::flags(object) | scenery::SHOWS_COLOUR);
    }
    if (object && life >= 0) bodies::change_whole_life(object, life - thing::life(object));
    return file + scenery_change_in_file::SIZE;
}

// A line on the ground where steam comes out
u32 load_steam(CPU* c, u32 file) {
    const u32 line = file + steam_in_file::LINE;
    // its ends become places of the world where they stand in the file
    steam_in_file::one_x.set(line, across(steam_in_file::one_x(line)));
    steam_in_file::one_z.set(line, row_from_near_end(steam_in_file::one_z(line)));
    steam_in_file::other_x.set(line, across(steam_in_file::other_x(line)));
    steam_in_file::other_z.set(line, row_from_near_end(steam_in_file::other_z(line)));
    effects::read_source(c, effects::take_source(), line);
    return line + (2 * steam_in_file::pairs(file) + steam_in_file::words(file)) * WORD;
}

// in half tiles, as the file has them
shots::Vector place_on_ground(u32 x, u32 z) {
    shots::Vector place = {across(x), 0, from_far_end(z)};
    place.y = view_ours::height_under(place);
    return place;
}

// Places where the ground is burnt from the beginning, as by an explosion, but not dug out
u32 load_burnt_places(u32 file) {
    constexpr s32 DARKER_BY = 64, DARKEST = 4096, NOT_DUG_OUT = 0;
    u32 one = file + burnt_places_in_file::PLACES;
    for (s32 left = burnt_places_in_file::count(file); left > 0; left--) {
        const u16 reach = (u16)(burnt_place_in_file::reach(one) << HALF_TILE_SHIFT);
        const s32 dark = std::min(burnt_place_in_file::dark(one) * DARKER_BY, DARKEST);
        terrain::make_crater(place_on_ground(burnt_place_in_file::x(one), burnt_place_in_file::z(one)), reach, dark, NOT_DUG_OUT);
        one += burnt_place_in_file::SIZE;
    }
    return one;
}

// A vehicle of the level looks another way. When there is none the game changes the console's own memory instead; we change nothing
u32 load_vehicle_turned(CPU* c, u32 file) {
    constexpr u32 ANY = 0;
    const StackRoom room(c, position::SIZE);
    const u32 place = room.address();
    shots::write_vector(place, place_on_ground(vehicle_turned_in_file::x(file), vehicle_turned_in_file::z(file)));
    if (const u32 one = vehicles_ours::nearest(place, ANY)) vehicles_ours::face(one, vehicle_turned_in_file::facing(file));
    return file + vehicle_turned_in_file::SIZE;
}

// -> where the next record begins
u32 load_record(CPU* c, u32 record) {
    const u32 file = record + WORD;
    switch (mem_read32(record)) {
    case RULE: return load_rule(c, file);
    case TYPE_CHANGE: return load_type_change(file);
    case SENSOR: return load_sensor(file);
    case CONDITION: return load_condition(file);
    case WON: case LOST: case BONUS: case MOST_POINTS: case FEWEST_POINTS: return load_ending(record);
    case BURNT_PLACES: return load_burnt_places(file);
    case TEAM_ORDER: return teams::carry_out_order(c, file);
    case VEHICLE_TURNED: return load_vehicle_turned(c, file);
    case GROUND_ANIMATION: return load_ground_animation(file);
    case SCENERY_CHANGE: return load_scenery_change(c, file);
    case STEAM: return load_steam(c, file);
    default: return record;                          // left where it is, and with it all that follows
    }
}

// -> how many endings by points it has
u32 read_records(CPU* c, u32 head) {
    u32 record = script_head::start_actions(head) + std::max<s32>(script_head::start_action_count(head), 0) * WORD;
    u32 by_points = 0;
    for (s32 left = script_head::record_count(head); left > 0; left--) {
        const u32 sort = mem_read32(record);
        if (sort == MOST_POINTS || sort == FEWEST_POINTS) by_points++;
        record = load_record(c, record);
    }
    return by_points;
}

// ---------------------------------------------------------------- room for them

void make_room(void (*list)(u32), void (*make)(u32), u32 count) {
    list(count & 0xFFFF);
    if (count & 0xFFFF) make(count & 0xFFFF);
}

// A battle against people is lost by who has no units left, also when its script does not say so
bool needs_a_way_to_lose(u32 head) { return !script_head::lost_count(head) && setup::players(MATCH_SETUP); }

bool has_a_time_limit(u32 head) {
    if ((s32)script_head::milliseconds(head) > 0) return true;
    return setup::time_limit(MATCH_SETUP) > 0;
}

void add_one(const Field<u16>& count, u32 head) { count.set(head, (u16)(count(head) + 1)); }

void make_lists(CPU* c, u32 head) {
    constexpr u32 PLACES_OF_AN_ENDING = 3;           // itself, its condition and that one's sensor
    u32 endings = (u32)(script_head::won_count(head) + script_head::lost_count(head));
    u32 places = (u32)script_head::record_count(head);
    for (const bool one_more : {needs_a_way_to_lose(head), has_a_time_limit(head)}) {
        if (!one_more) continue;
        endings++;
        places += PLACES_OF_AN_ENDING;
        add_one(script_head::sensor_count, head);
        add_one(script_head::condition_count, head);
    }
    lists::begin_store(places);
    make_room(rules::list_sensors, rules::make_sensors, script_head::sensor_count(head));
    make_room(rules::list_conditions, rules::make_conditions, script_head::condition_count(head));
    make_room(rules::list_rules, rules::make_rules, script_head::rule_count(head));
    make_room(rules::list_endings, rules::make_endings, endings);
    make_room(terrain::lay_out_animations, terrain::make_room_for_animations, script_head::ground_animation_count(head));
    effects::lay_out_sources((u32)script_head::steam_count(head));
}

// ---------------------------------------------------------------- the endings that the script leaves to the game
void add_endings(u32 head, u32 by_points) {
    constexpr s16 NEVER = -1;
    setup::all_points.set(MATCH_SETUP, by_points != 0);
    if (!by_points && needs_a_way_to_lose(head)) rules::add_loss_without_units();
    if (has_a_time_limit(head)) {
        rules::add_end_of_time(head, by_points);
    } else {
        setup::steps_left.set(MATCH_SETUP, NEVER);
        setup::time_limit.set(MATCH_SETUP, NEVER);
    }
}

// ---------------------------------------------------------------- what is done as the battle begins
const u32 ROUTINE_WATCH_SENSOR = ra(0x80093C4Cu);    // (a panel, a sensor, view::picture)
constexpr u32 COUNTER_PANEL = 2;                     // which of the first view's panels shows how much a sensor counts

void do_start_actions(u32 head) {
    for (s32 i = 0; i < script_head::start_action_count(head); i++) {
        const u32 number = mem_read16(script_head::start_actions(head) + (u32)i * WORD);
        rules::do_action(mem_read32(CONDITIONS) + number * condition::SIZE);
    }
}

void show_counter(CPU* c, u32 head) {
    const s16 number = script_head::shown_sensor(head);
    if (number < 0) return;
    const u32 first_view = view_at(0), panel = first_view + view::PANELS + COUNTER_PANEL * view::PANEL_BYTES;
    call_game(c, ROUTINE_WATCH_SENSOR, panel, mem_read32(SENSORS) + (u32)number * sensor::SIZE, view::picture(first_view));
    view_panel::wanted.set(panel, script_head::shown_goal(head));
}

// ---------------------------------------------------------------- the file
constexpr u32 FIRST_SCRIPT_FILE = 559;

const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the battle is decided
const u32 POWERUPS_STOPPED = ra(0x800BC23Cu);        // not 0: none comes by itself (timed_powerups.cpp)
constexpr u32 MAP_OF_SPECIAL_CRATES = 4, MAP_OF_GIVEN_ZONES = 37;

}  // namespace

namespace rules {

// Of the counter it shows, the game has another way for the bells of the story's first mission (toy::BELL), which the story's own
// game plays
void load_script(CPU* c) {
    mem_write32(RULES_ARE_DONE, 0);
    const battle_storage::ForAWhile memory;
    const u32 file = load_disc_file(FIRST_SCRIPT_FILE + setup::mission(MATCH_SETUP), battle_storage::ABOVE);
    const u32 head = file + script_head::BEGINS;
    const u32 map = setup::map(MATCH_SETUP);
    if (setup::has(MATCH_SETUP, battle_trait::BALL) || map == MAP_OF_SPECIAL_CRATES) special_crates::wait_for_next();

    make_lists(c, head);
    const u32 by_points = read_records(c, head);
    teams::all_against_all();
    add_endings(head, by_points);
    script_loaded(head);
    do_start_actions(head);
    clocks_in_steps();
    show_counter(c, head);
    mem_write32(POWERUPS_STOPPED, script_head::powerups_come(head) == 0);
    if (map == MAP_OF_GIVEN_ZONES) give_first_zones(c);
}

// ---------------------------------------------------------------- conditions that no script has
u32 condition_on_counter(u32 operation, u32 value) {
    const u32 one = new_condition(operation, value);
    condition::sensor_a.set(one, new_counter());
    return one;
}

u32 condition_on_clock(u32 operation, u32 value) {
    const u32 one = new_condition(operation, value);
    condition::sensor_a.set(one, new_clock());
    return one;
}

}  // namespace rules

// ---------------------------------------------------------------- still called by their addresses (recomp/mode_rules.inc)
namespace {

// The game's loop over the records keeps in a word of the memory where it is
u32 file_at(u32 cursor) { return mem_read32(cursor) + WORD; }
void go_on_to(u32 cursor, u32 next) { mem_write32(cursor, next); }

}  // namespace

void mode_script_load(CPU* c) { rules::load_script(c); }                                      // ENG 8006FDA8
void mode_load_rule(CPU* c) { go_on_to(c->r[4], load_rule(c, file_at(c->r[4]))); }            // ENG 80071830
void mode_load_type_change(CPU* c) { go_on_to(c->r[4], load_type_change(file_at(c->r[4]))); } // ENG 80071920
void mode_load_sensor(CPU* c) { go_on_to(c->r[4], load_sensor(file_at(c->r[4]))); }           // ENG 80071984
void mode_load_condition(CPU* c) { go_on_to(c->r[4], load_condition(file_at(c->r[4]))); }     // ENG 80071A94
void mode_load_ending(CPU* c) { go_on_to(c->r[4], load_ending(mem_read32(c->r[4]))); }     // ENG 80071C04
void mode_load_burnt_places(CPU* c) { go_on_to(c->r[4], load_burnt_places(file_at(c->r[4]))); }              // ENG 80071AEC
void mode_load_vehicle_turned(CPU* c) { go_on_to(c->r[4], load_vehicle_turned(c, file_at(c->r[4]))); }       // ENG 80071EFC
void mode_load_ground_animation(CPU* c) { go_on_to(c->r[4], load_ground_animation(file_at(c->r[4]))); }   // ENG 8007206C
void mode_load_scenery_change(CPU* c) { go_on_to(c->r[4], load_scenery_change(c, file_at(c->r[4]))); }       // ENG 800720B8
void mode_load_steam(CPU* c) { go_on_to(c->r[4], load_steam(c, file_at(c->r[4]))); }          // ENG 800721EC
u32 mode_condition_on_counter(CPU* c) { return rules::condition_on_counter(c->r[4], c->r[5]); }   // ENG 800728F8
u32 mode_condition_on_clock(CPU* c) { return rules::condition_on_clock(c->r[4], c->r[5]); }   // ENG 80072954
