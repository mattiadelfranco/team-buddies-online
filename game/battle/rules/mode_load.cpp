// mode_load.cpp - the rewrite's rules family: a level's mission script is loaded. Its head says how many records of each sort
// follow (script_head); then they come one after the other, each behind the number of its sort. What becomes of a sensor, a
// rule or an ending is in mode_script.cpp; the level editor's docs/FORMATS.md, "Mission script", describes the file.
#include "game/battle/map/level_parts.h"
#include "game/battle/teams/teams.h"
#include <algorithm>

namespace {

const u32 CONDITIONS = ra(0x8011A378u), SENSORS = ra(0x8011A37Cu);   // -> the first record

// ---------------------------------------------------------------- the record that is read
// Who reads one is given where the game keeps its place in the script, and leaves it behind the record
constexpr u32 WORD = 4, HALF_TILE_SHIFT = 8;

u32 record_at(CPU* c) { return mem_read32(c->r[4]) + WORD; }         // behind the number of its sort
void go_on_to(u32 cursor, u32 next) { mem_write32(cursor, next); }

// Places are in half-tiles from the left and from the far end or the near one
s16 across(u32 x) { return (s16)((x << HALF_TILE_SHIFT) - MAP_HX); }
s16 from_far_end(u32 z) { return (s16)(MAP_HZ - (z << HALF_TILE_SHIFT)); }
s16 row_from_near_end(u32 z) { return (s16)(((MAP_H * 2 - 1 - z) << HALF_TILE_SHIFT) - MAP_HZ); }

const u32 SCENERY = ra(0x800BB40Cu), SCENERY_COUNT = ra(0x800BE000u);     // -> the first (scenery); s16
const u32 ROUTINE_PLACE_IN_BODY = ra(0x800808ACu);   // (a body, -> a place, 1) -> a bit for each axis along which it is within

// What of the scenery stands there, 0 nothing
u32 scenery_at(CPU* c, s16 x, s16 z) {
    constexpr u32 ALONG_THE_GROUND = 0x5;
    const StackRoom room(c, position::SIZE);
    const u32 place = room.address();
    position::x.set(place, x);
    position::z.set(place, z);
    position::y.set(place, (s16)ground_height(c, place));
    for (s32 i = 0; i < (s16)mem_read16(SCENERY_COUNT); i++) {
        const u32 object = mem_read32(SCENERY) + (u32)i * scenery::SIZE;
        c->r[6] = 1;
        const u32 within = call_game(c, ROUTINE_PLACE_IN_BODY, object + thing::BODY, place);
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

const u32 ROUTINE_TAKE_CONDITION = ra(0x800EB8C0u);  // () -> it

// A condition that no script has, about a sensor that `new_sensor` makes for it. -> it
u32 new_condition(CPU* c, u32 new_sensor) {
    const u32 operation = c->r[4], value = c->r[5];
    const u32 one = call_game(c, ROUTINE_TAKE_CONDITION);
    condition::sensor_a.set(one, 0);
    condition::sensor_b.set(one, 0);
    condition::always_true.set(one, 0);
    condition::value.set(one, (s32)value);
    condition::operation.set(one, operation);
    condition::sensor_a.set(one, call_game(c, new_sensor));
    return one;
}

// ---------------------------------------------------------------- the sorts of records
enum Sort : u32 {
    RULE = 1, TYPE_CHANGE, SENSOR, CONDITION, WON, LOST, SORT_7, TEAM_ORDER, VEHICLE_TURNED, GROUND_ANIMATION,
    SCENERY_CHANGE, STEAM, BONUS, MOST_POINTS, FEWEST_POINTS                // from WON on where the numbers are those of ending::Type
};

u32 reader_of(u32 sort) {
    switch (sort) {
    case RULE: return ra(0x80071830u);               // the routines below
    case TYPE_CHANGE: return ra(0x80071920u);
    case SENSOR: return ra(0x80071984u);
    case CONDITION: return ra(0x80071A94u);
    case WON: case LOST: case BONUS: case MOST_POINTS: case FEWEST_POINTS: return ra(0x80071C04u);
    case SORT_7: return ra(0x80071AECu);             // only the story's missions have these: the game's own code
    case TEAM_ORDER: return ra(0x80071C8Cu);         // team_orders.cpp
    case VEHICLE_TURNED: return ra(0x80071EFCu);     // and these
    case GROUND_ANIMATION: return ra(0x8007206Cu);
    case SCENERY_CHANGE: return ra(0x800720B8u);
    case STEAM: return ra(0x800721ECu);
    default: return 0;                               // left where it is, and with it all that follows
    }
}

// -> how many endings by points it has
u32 read_records(CPU* c, u32 head) {
    const StackRoom room(c, 8);
    const u32 cursor = room.address();
    mem_write32(cursor, script_head::start_actions(head) + std::max<s32>(script_head::start_action_count(head), 0) * WORD);
    u32 by_points = 0;
    for (s32 left = script_head::record_count(head); left > 0; left--) {
        const u32 sort = mem_read32(mem_read32(cursor));
        if (sort == MOST_POINTS || sort == FEWEST_POINTS) by_points++;
        if (const u32 reader = reader_of(sort)) call_game(c, reader, cursor);
    }
    return by_points;
}

// ---------------------------------------------------------------- room for them
const u32 ROUTINE_BEGIN_STORE = ra(0x80074870u);     // (how many): the store the places of every list come from
const u32 LIST_SENSORS = ra(0x800EBE88u), MAKE_SENSORS = ra(0x800EBDE8u);         // (how many): their list, their memory
const u32 LIST_CONDITIONS = ra(0x800EBA50u), MAKE_CONDITIONS = ra(0x800EB9C8u);
const u32 LIST_RULES = ra(0x800ED5A0u), MAKE_RULES = ra(0x800ED500u);
const u32 LIST_ENDINGS = ra(0x800F0000u), MAKE_ENDINGS = ra(0x800EFF40u);
const u32 LIST_GROUND_ANIMATIONS = ra(0x80096C94u), MAKE_GROUND_ANIMATIONS = ra(0x80096BE8u);
const u32 MAKE_STEAM_SOURCES = ra(0x800842B8u);      // (how many): both

void make_room(CPU* c, u32 list, u32 make, u32 count) {
    call_game(c, list, count & 0xFFFF);
    if (count & 0xFFFF) call_game(c, make, count & 0xFFFF);
}

// A battle against people is lost by who has no units left, also when its script does not say so
bool needs_a_way_to_lose(u32 head) { return !script_head::lost_count(head) && setup::players(MATCH_SETUP); }

bool has_a_time_limit(u32 head) {
    if ((s32)script_head::milliseconds(head) > 0) return true;
    return !setup::story(MATCH_SETUP) && setup::time_limit(MATCH_SETUP) > 0;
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
    call_game(c, ROUTINE_BEGIN_STORE, places);
    make_room(c, LIST_SENSORS, MAKE_SENSORS, script_head::sensor_count(head));
    make_room(c, LIST_CONDITIONS, MAKE_CONDITIONS, script_head::condition_count(head));
    make_room(c, LIST_RULES, MAKE_RULES, script_head::rule_count(head));
    make_room(c, LIST_ENDINGS, MAKE_ENDINGS, endings);
    make_room(c, LIST_GROUND_ANIMATIONS, MAKE_GROUND_ANIMATIONS, script_head::ground_animation_count(head));
    call_game(c, MAKE_STEAM_SOURCES, (u32)script_head::steam_count(head));
}

// ---------------------------------------------------------------- the endings that the script leaves to the game
const u32 ROUTINE_LOSE_WITHOUT_UNITS = ra(0x800F1838u);      // (): an ending more
const u32 ROUTINE_END_BY_TIME = ra(0x800F18F4u);     // (script_head, how many endings by points): the same

void add_endings(CPU* c, u32 head, u32 by_points) {
    constexpr s16 NEVER = -1;
    setup::all_points.set(MATCH_SETUP, by_points != 0);
    if (!by_points && needs_a_way_to_lose(head)) call_game(c, ROUTINE_LOSE_WITHOUT_UNITS);
    if (has_a_time_limit(head)) {
        call_game(c, ROUTINE_END_BY_TIME, head, by_points);
    } else {
        setup::steps_left.set(MATCH_SETUP, NEVER);
        setup::time_limit.set(MATCH_SETUP, NEVER);
    }
}

// ---------------------------------------------------------------- what is done as the battle begins
const u32 ROUTINE_DO_ACTION = ra(0x80072788u);       // (a condition that is an action)
const u32 ROUTINE_WATCH_SENSOR = ra(0x80093C4Cu);    // (a panel, a sensor, view::picture)
constexpr u32 COUNTER_PANEL = 2;                     // which of the first view's panels shows how much a sensor counts

void do_start_actions(CPU* c, u32 head) {
    for (s32 i = 0; i < script_head::start_action_count(head); i++) {
        const u32 number = mem_read16(script_head::start_actions(head) + (u32)i * WORD);
        call_game(c, ROUTINE_DO_ACTION, mem_read32(CONDITIONS) + number * condition::SIZE);
    }
}

void show_counter(CPU* c, u32 head) {
    const s16 number = script_head::shown_sensor(head);
    if (number < 0) return;
    const u32 first_view = view_at(0), panel = first_view + view::PANELS + COUNTER_PANEL * view::PANEL_BYTES;
    c->r[6] = view::picture(first_view);
    call_game(c, ROUTINE_WATCH_SENSOR, panel, mem_read32(SENSORS) + (u32)number * sensor::SIZE);
    view_panel::wanted.set(panel, script_head::shown_goal(head));
}

// ---------------------------------------------------------------- the file
const u32 ROUTINE_KEEP_MEMORY = ra(0x8003D754u);     // (which end of it): what is taken there from now on ...
const u32 ROUTINE_GIVE_MEMORY = ra(0x8003D7B4u);     // (which end of it): ... is free again
const u32 ROUTINE_READ_FILE = ra(0x8003D234u);       // (which of the disc's files, at which end of the memory) -> where it is
const u32 ROUTINE_END_LOADING = ra(0x8003D084u);     // (): waits until it is there
constexpr u32 LAST_END = 1, FIRST_SCRIPT_FILE = 559;

const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the battle is decided. No one wins or loses the tutorial
const u32 POWERUPS_STOPPED = ra(0x800BC23Cu);        // not 0: none comes by itself (timed_powerups.cpp)
const u32 ROUTINE_SPECIAL_CRATES_WAIT = ra(0x800EA898u);     // ()
const u32 ROUTINE_ALL_AGAINST_ALL = ra(0x800712A4u); // (): every team not told otherwise is the others' enemy
const u32 ROUTINE_CLOCKS_IN_STEPS = ra(0x800EBA78u); // ()
const u32 ROUTINE_GIVE_FIRST_ZONES = ra(0x800EDB50u);    // (): each team begins with a zone to take of its own
constexpr u32 MAP_OF_SPECIAL_CRATES = 4, MAP_OF_GIVEN_ZONES = 37;

}  // namespace

// ENG 8006FDA8 (): the script of the battle's map. Of the counter it shows, the game has another way for the bells of the story's
// first mission (toy::BELL), which the story's own game plays
void mode_script_load(CPU* c) {
    mem_write32(RULES_ARE_DONE, setup::tutorial(MATCH_SETUP));
    call_game(c, ROUTINE_KEEP_MEMORY, LAST_END);
    const u32 file = call_game(c, ROUTINE_READ_FILE, (u32)(s16)(FIRST_SCRIPT_FILE + setup::mission(MATCH_SETUP)), LAST_END);
    const u32 head = file + script_head::BEGINS;
    call_game(c, ROUTINE_END_LOADING);
    const u32 map = setup::map(MATCH_SETUP);
    if (setup::has(MATCH_SETUP, battle_trait::BALL) || map == MAP_OF_SPECIAL_CRATES) call_game(c, ROUTINE_SPECIAL_CRATES_WAIT);

    make_lists(c, head);
    const u32 by_points = read_records(c, head);
    call_game(c, ROUTINE_ALL_AGAINST_ALL);
    add_endings(c, head, by_points);
    script_loaded(head);
    do_start_actions(c, head);
    call_game(c, ROUTINE_CLOCKS_IN_STEPS);
    call_game(c, ROUTINE_GIVE_MEMORY, LAST_END);
    show_counter(c, head);
    mem_write32(POWERUPS_STOPPED, script_head::powerups_come(head) == 0);
    if (map == MAP_OF_GIVEN_ZONES) call_game(c, ROUTINE_GIVE_FIRST_ZONES);
}

// ---------------------------------------------------------------- each sort of record
// ENG 80071830 (-> where in the script)
void mode_load_rule(CPU* c) {
    const u32 ROUTINE_TAKE = ra(0x800ED3D0u), ROUTINE_READ = ra(0x800EDD6Cu), ROUTINE_READ_LISTS = ra(0x800EDE64u);
    const u32 cursor = c->r[4], file = record_at(c);
    const u32 one = call_game(c, ROUTINE_READ, call_game(c, ROUTINE_TAKE), file);
    call_game(c, ROUTINE_READ_LISTS, one, file);
    go_on_to(cursor, file + rule_in_file::LISTS + words_of_rule(file) * WORD);
}

// ENG 80071920 (-> where in the script): the units of a type are back sooner or later than usual after they died
void mode_load_type_change(CPU* c) {
    const u32 UNIT_TYPES = ra(0x80119B00u);          // -> each type (unit_type)
    const u32 cursor = c->r[4], file = record_at(c);
    if (setup::has(MATCH_SETUP, battle_trait::SENDS_UNITS)) {
        const u32 type = mem_read32(UNIT_TYPES + type_change_in_file::type(file) * WORD);
        unit_type::comes_back_after.set(type, type_change_in_file::comes_back_after(file));
    }
    go_on_to(cursor, file + type_change_in_file::SIZE);
}

// ENG 80071984 (-> where in the script)
void mode_load_sensor(CPU* c) {
    const u32 ROUTINE_TAKE = ra(0x800EBBC0u);
    const u32 READ_PLAIN = ra(0x800EC1C4u), READ_PLAIN_LISTS = ra(0x800EC638u);
    const u32 READ_WITH_ZONES = ra(0x800ED098u), READ_ZONE_LISTS = ra(0x800ED204u);
    const u32 cursor = c->r[4], file = record_at(c), mode = sensor_in_file::mode(file);
    const bool with_zones = (mode >= sensor::IN_ZONES && mode <= sensor::ZONE_TO_TAKE) || mode == sensor::GOAL;
    const u32 one = call_game(c, with_zones ? READ_WITH_ZONES : READ_PLAIN, call_game(c, ROUTINE_TAKE), file);
    call_game(c, with_zones ? READ_ZONE_LISTS : READ_PLAIN_LISTS, one, file);
    go_on_to(cursor, file + sensor_in_file::LISTS + words_of_sensor(file) * WORD);
}

// ENG 80071A94 (-> where in the script)
void mode_load_condition(CPU* c) {
    const u32 cursor = c->r[4], file = record_at(c);
    read_condition(call_game(c, ROUTINE_TAKE_CONDITION), file);
    go_on_to(cursor, file + condition_in_file::SIZE);
}

// ENG 80071C04 (-> where in the script). The number of its sort is a part of it: how the battle ends
void mode_load_ending(CPU* c) {
    const u32 ROUTINE_TAKE = ra(0x800EFE20u), ROUTINE_READ = ra(0x800F06F0u);
    const u32 cursor = c->r[4], file = mem_read32(cursor);
    call_game(c, ROUTINE_READ, call_game(c, ROUTINE_TAKE), file);
    go_on_to(cursor, file + ending_in_file::LISTS + words_of_ending(file) * WORD);
}

// ENG 8007206C (-> where in the script): a part of the ground whose picture changes
void mode_load_ground_animation(CPU* c) {
    const u32 ROUTINE_TAKE = ra(0x80096AC8u), ROUTINE_CLEAR = ra(0x8009679Cu), ROUTINE_READ = ra(0x800967D4u);
    constexpr u32 WORDS = 8;
    const u32 cursor = c->r[4], file = record_at(c);
    call_game(c, ROUTINE_READ, call_game(c, ROUTINE_CLEAR, call_game(c, ROUTINE_TAKE)), file);
    go_on_to(cursor, file + WORDS * WORD);
}

// ENG 800720B8 (-> where in the script): something of the scenery has the colour of a team, or more life or less than others
// of its type. When nothing stands there the game changes the console's own memory instead; we change nothing
void mode_load_scenery_change(CPU* c) {
    const u32 ROUTINE_ADD_LIFE = ra(0x80075FF4u);    // (a thing, how much more it has when unhurt)
    const u32 cursor = c->r[4], file = record_at(c);
    const u32 object = scenery_at(c, across(scenery_change_in_file::x(file)), from_far_end(scenery_change_in_file::z(file)));
    const s32 colour = scenery_change_in_file::colour(file), life = scenery_change_in_file::life(file);
    if (object && colour >= 0) {
        scenery::own_colour.set(object, (s16)colour);
        scenery::shown_colour.set(object, (s16)colour);
        scenery::flags.set(object, scenery::flags(object) | scenery::SHOWS_COLOUR);
    }
    if (object && life >= 0) call_game(c, ROUTINE_ADD_LIFE, object, (u32)(life - thing::life(object)));
    go_on_to(cursor, file + scenery_change_in_file::SIZE);
}

// ENG 800721EC (-> where in the script): a line on the ground where steam comes out
void mode_load_steam(CPU* c) {
    const u32 ROUTINE_NEW_SOURCE = ra(0x8008437Cu), ROUTINE_READ = ra(0x80083D5Cu);
    const u32 cursor = c->r[4], file = record_at(c), line = file + steam_in_file::LINE;
    // its ends become places of the world where they stand in the file
    steam_in_file::one_x.set(line, across(steam_in_file::one_x(line)));
    steam_in_file::one_z.set(line, row_from_near_end(steam_in_file::one_z(line)));
    steam_in_file::other_x.set(line, across(steam_in_file::other_x(line)));
    steam_in_file::other_z.set(line, row_from_near_end(steam_in_file::other_z(line)));
    call_game(c, ROUTINE_READ, call_game(c, ROUTINE_NEW_SOURCE), line);
    go_on_to(cursor, line + (2 * steam_in_file::pairs(file) + steam_in_file::words(file)) * WORD);
}

// ---------------------------------------------------------------- conditions that no script has
// ENG 800728F8 (an operation, a value) -> it, about a new counter of the players' units
void mode_condition_on_counter(CPU* c) { c->r[2] = new_condition(c, ra(0x800ECEA0u)); }

// ENG 80072954 (an operation, a value) -> it, about a new clock
void mode_condition_on_clock(CPU* c) { c->r[2] = new_condition(c, ra(0x800ECF50u)); }
