// mode_rules.cpp - the engine of a match's rules, in the port's own code (rec.h, "the rewrite": OURS_RULES).
//
// A level's mission script says how a match goes: SENSORS count things (units in a zone, animals left, time), CONDITIONS
// compare them, a RULE whose conditions all hold brings crates or units and gives points, an ENDING whose conditions all
// hold ends the match. Missions and battles alike are made of these. The records are in game_records.h.
//
// Every routine here does what the game's own at the address above it does and leaves the same RAM, its slips included
// (but for the units a sensor counts after its twelfth: counted_unit_place).
// The game's own code still reads the script, and still does what a rule asks of the rest of the game: units, crates
// and objects that come or go, the points on the screen, the end screen. Only whole numbers, only the game's RAM and
// once per step of the rules: every player's game works out the same.
#include "game_records.h"
#include "psx.h"
#include "rec.h"
#include "region.h"

namespace {
// ---------------------------------------------------------------- where the game keeps things

const u32 SETUP = ra(0x8004B394u);                 // how the match was set up in the menus (game_records.h, setup)
const u32 TEAMS = ra(0x800BAC58u);
const u32 TEAM_COUNT = ra(0x800BDFBCu);            // the teams that play
const u32 GROUP_COUNT = ra(0x800C04B8u);           // the same and the groups of animals, which come after them
const u32 SCORE_TEAM_COUNT = ra(0x800BE814u);      // the teams that have points
const u32 NOBODY = 0xFFFFFFFFu;

const u32 SENSOR_LIST = ra(0x801197A4u), SENSORS = ra(0x8011A37Cu), SENSOR_COUNT = ra(0x801197BCu);
const u32 RULE_LIST = ra(0x801197C0u), RULES = ra(0x8011A384u), RULE_COUNT = ra(0x8011A380u);
const u32 ENDING_LIST = ra(0x801197D8u), ENDINGS = ra(0x801197F0u), ENDING_COUNT = ra(0x801197F4u);
const u32 MATCH_IS_OVER = ra(0x80117364u);
const u32 LIMIT_CONDITION = ra(0x801197FCu);       // the condition that holds when a battle's time or points are up

const u32 VEHICLE_LIST = ra(0x8011736Cu), VEHICLES = ra(0x80117EF4u), VEHICLE_SIZE = ra(0x8011A38Cu);
const u32 ITEM_LIST = ra(0x800B5874u);             // the items themselves: items_at()

const u32 PLAYER = ra(0x800BD878u);                // the player whose view is worked on ...
const u32 PLAYER_OF_SIX = 0x8000B008u;             // ... which a match of 5 or 6 keeps here (recomp/region_pal.inc, k_move_imm)
const Field<u16> player_number{206};               // what SET_PLAYER_NUMBER writes
const u32 TEXTS = ra(0x80046B14u);                 // the level's texts
const u32 MISSION_TEXTS = 892;                     // in there: the addresses of the mission's
const u32 MESSAGE = ra(0x800C049Cu);               // the text on the screen

const u32 TYPE_NEVER_COUNTED = 0x22, TYPE_THAT_STOPS = 0x35;     // two types of unit that sensors treat apart

// the game's own routines called from here
const u32 ADD_POINTS = ra(0x80078B84u);            // team, points, 1: shown on the screen
const u32 START_ANIMATION = ra(0x800969E8u);
const u32 SWITCH_CRATE_ZONES = ra(0x800EEA04u);    // the rule, for these six
const u32 SEND_UNITS_IN = ra(0x800EEB08u);
const u32 BRING_VEHICLES_IN = ra(0x800EEEC0u);
const u32 SWITCH_OBJECTS = ra(0x800EF4F8u);
const u32 DROP_BLACK_CRATES = ra(0x800EF270u);
const u32 TAKE_UNIT_AWAY = ra(0x800EF110u);        // and the unit; returns 0 while it is still leaving
const u32 NO_HUMAN_TEAM_LEFT = ra(0x800F2280u);
const u32 LIMIT_REACHED = ra(0x800F02C0u);         // does LIMIT_CONDITION hold?
const u32 END_MATCH = ra(0x800F0BA4u);             // the ending, for these three
const u32 SHOW_RESULT = ra(0x800F1A50u);
const u32 LET_GO_OF_ENDING = ra(0x800F06C8u);

// Calls a routine of the game as its own code does. A MIPS routine may keep its arguments in the caller's stack, so it
// gets a few words there.
u32 call_game(CPU* c, u32 routine, u32 a0 = 0, u32 a1 = 0, u32 a2 = 0) {
    const u32 ROOM = 32;
    c->r[4] = a0;
    c->r[5] = a1;
    c->r[6] = a2;
    c->r[29] -= ROOM;
    rt_call(c, routine);
    c->r[29] += ROOM;
    return c->r[2];
}

const u32 SENSOR_STEP = 16, IS_WHAT = 32;          // places in the tables of routines of sensors and units

// A routine from the table of a sensor or a unit. An entry says how far into the object the part starts that the routine
// works on (s16), then, 4 bytes on, where the routine is.
u32 call_method(CPU* c, u32 object, u32 table, u32 which) {
    const u32 entry = table + which;
    return call_game(c, mem_read32(entry + 4), object + (s16)mem_read16(entry));
}

void add(const Field<u16>& field, u32 record, u32 more) { field.set(record, (u16)(field(record) + more)); }
void add(const Field<s16>& field, u32 record, u32 more) { field.set(record, (s16)(field(record) + more)); }

u32 team_at(u32 number) { return TEAMS + number * team::SIZE; }
u32 rule_at(u32 place) { return mem_read32(RULES) + place * rule::SIZE; }

// ---------------------------------------------------------------- parts
// A record whose lists are too long for it goes on in others of its kind (rec.h, PART_AFTER). What it counts, whether it
// runs or is done, whose a zone is: all that is the first one's; from the others only their lists are read.

enum Kind : u32 { A_RULE, A_SENSOR, AN_ENDING };   // as split_script numbers them

u32 records_of(Kind kind) { return mem_read32(kind == A_RULE ? RULES : kind == A_SENSOR ? SENSORS : ENDINGS); }
u32 size_of(Kind kind) { return kind == A_RULE ? rule::SIZE : kind == A_SENSOR ? sensor::SIZE : ending::SIZE; }
u32 part_after_place(u32 kind, u32 number) { return PART_AFTER + (kind * SCRIPT_RECORDS_MOST + number) * 2; }

// the record it goes on in, 0 none
u32 part_after(Kind kind, u32 record) {
    if (!mem_read32(SCRIPT_HAS_PARTS)) return 0;
    const u32 number = (record - records_of(kind)) / size_of(kind);
    if (number >= SCRIPT_RECORDS_MOST) return 0;   // an ending made on the stack (end_by_points)
    const u32 after = mem_read16(part_after_place(kind, number));
    return after ? records_of(kind) + (after - 1) * size_of(kind) : 0;
}

// is it a part of another record, that has no life of its own?
bool is_part(Kind kind, u32 record) {
    if (!mem_read32(SCRIPT_HAS_PARTS)) return false;
    const u32 number = (record - records_of(kind)) / size_of(kind);
    return number - mem_read32(FIRST_PART + kind * 4) < mem_read32(PART_COUNT + kind * 4);
}

// visit(part) for the record and each of its parts, for as long as it answers true; false when one did not
template <class Visit> bool each_part(Kind kind, u32 record, Visit visit) {
    for (u32 part = record; part; part = part_after(kind, part))
        if (!visit(part)) return false;
    return true;
}

// the same for the conditions of a rule or an ending, those of its parts included
template <class Visit> bool each_condition_of_rule(u32 some_rule, Visit visit) {
    return each_part(A_RULE, some_rule, [&](u32 part) {
        for (u32 i = 0; i < rule::condition_count(part); i++)
            if (!visit(rule::conditions(part, i))) return false;
        return true;
    });
}
template <class Visit> bool each_condition_of_ending(u32 some_ending, Visit visit) {
    return each_part(AN_ENDING, some_ending, [&](u32 part) {
        for (u32 i = 0; i < ending::condition_count(part); i++)
            if (!visit(ending::conditions(part, i))) return false;
        return true;
    });
}

// is `wanted` in this list of the sensor, or of a part of it?
template <class Count> bool is_listed(u32 some_sensor, const Field<Count>& count, const Fields<u16>& list, u32 wanted) {
    return !each_part(A_SENSOR, some_sensor, [&](u32 part) {
        for (s32 i = 0; i < (s32)count(part); i++)
            if (list(part, (u32)i) == wanted) return false;
        return true;
    });
}

// everything a sensor has counted, in the 16 bits the game works it out in
s32 total(u32 some_sensor) {
    return (u16)(sensor::count(some_sensor) + sensor::teams_in(some_sensor) + sensor::vehicles_in(some_sensor));
}

// ---------------------------------------------------------------- conditions and actions

// ENG 80072528: does the condition hold? One that is an action always does. A sensor that is off makes every
// comparison fail.
bool condition_holds(u32 some_condition) {
    using namespace condition;
    if (is_new_operation(some_condition)) return new_operation_holds(some_condition);
    if (always_true(some_condition)) return true;
    const u32 a = sensor_a(some_condition);
    const u32 b = sensor_b(some_condition);
    const u32 what = operation(some_condition);
    const s32 number = value(some_condition);
    if (!sensor::on(a) && what != RAISE_SWITCH && what != SHOW_MESSAGE) return false;
    switch (what) {
    case EQUALS: return total(a) == number;
    case BELOW: return total(a) < number;
    case ABOVE: return total(a) > number;
    case EQUALS_SENSOR: return total(a) == total(b);
    case BELOW_SENSOR: return total(a) < total(b);
    case ABOVE_SENSOR: return total(a) > total(b);
    case EQUALS_SWITCH: return total(a) == sensor::on(b);
    case BELOW_SWITCH: return total(a) < sensor::on(b);
    case ABOVE_SWITCH: return total(a) > sensor::on(b);
    case ZONE_JUST_TAKEN: return sensor::taken(a) != sensor::taken_before(a) && (s32)sensor::taken(a) == number;
    case ZONE_BELONGS_TO: return sensor::owner(a) == number;
    default: return what < OPERATIONS;
    }
}

// ENG 80072788: does what the condition's record asks for, if it is an action. A sensor that is off can only be
// switched on.
void do_action(u32 some_condition) {
    using namespace condition;
    if (is_new_operation(some_condition)) return new_operation_act(some_condition);
    const u32 a = sensor_a(some_condition);
    const u32 what = operation(some_condition);
    const s32 number = value(some_condition);
    if (a && !sensor::on(a) && what != RAISE_SWITCH) return;
    switch (what) {
    case TAKE_FROM_COUNT: {
        const s32 left = sensor::count(a);
        sensor::count.set(a, number < left ? left - number : 0);
        break;
    }
    case ADD_TO_COUNT:
        add(sensor::count, a, number);
        break;
    case LOWER_SWITCH:
        if (sensor::on(a) > 0) add(sensor::on, a, 0u - number);
        break;
    case RAISE_SWITCH:
        add(sensor::on, a, number);
        break;
    case START_CLOCK:
    case START_CLOCK_2:
        sensor::flags.set(a, sensor::flags(a) | sensor::CLOCK_RUNS);
        sensor::count.set(a, 0);
        break;
    case STOP_CLOCK:
    case STOP_CLOCK_2:
        sensor::flags.set(a, sensor::flags(a) & ~sensor::CLOCK_RUNS);
        break;
    case SET_PLAYER_NUMBER:
        player_number.set(mem_read32(g_six ? PLAYER_OF_SIX : PLAYER), number);
        break;
    case SHOW_MESSAGE:
        mem_write32(MESSAGE, mem_read32(mem_read32(TEXTS) + MISSION_TEXTS + number * 4));
        break;
    }
}

// ---------------------------------------------------------------- sensors: what they count

// GAME 800ECDF0: what being counted does to a unit: a zone heals it (or hurts it); one type of unit stands still
void mark_counted(u32 some_sensor, u32 some_unit) {
    if (sensor::mode(some_sensor) == sensor::HEALTH_ZONE) {
        add(unit::life_to_come, some_unit, sensor::strength(some_sensor));
        return;
    }
    if (mem_read32(unit::type(some_unit)) != TYPE_THAT_STOPS) return;
    unit::speed_x.set(some_unit, 0);
    unit::speed_z.set(some_unit, 0);
    unit::thrown_x.set(some_unit, 0);
    unit::thrown_z.set(some_unit, 0);
}

// a unit counted for its team: each team counts once
void count_for_team(u32 some_sensor, u32 some_unit, u32 team_number) {
    const u32 bit = 1u << (team_number & 31);
    if (!(sensor::teams_met(some_sensor) & bit)) {
        add(sensor::teams_in, some_sensor, 1);
        sensor::teams_met.set(some_sensor, sensor::teams_met(some_sensor) | bit);
    }
    mark_counted(some_sensor, some_unit);
}

// units a sensor does not look at, whatever it counts
bool is_left_out(u32 some_sensor, u32 some_unit) {
    if (sensor::mode(some_sensor) == sensor::GOAL) {
        const bool animal = team::number(unit::team(some_unit)) >= mem_read32(TEAM_COUNT);
        const bool on_its_way = (unit::body_flags(some_unit) & (unit::IN_AIR | unit::JUMPED)) || unit::held_by(some_unit);
        if (!animal || on_its_way) return true;
    }
    if (sensor::who(some_sensor) == sensor::PLAYED_BY_HAND && unit::control(some_unit) != unit::BY_PLAYER) return true;
    return mem_read32(unit::type(some_unit)) == TYPE_NEVER_COUNTED;
}

bool count_by_type(u32 some_sensor, u32 some_unit) {
    const u32 type = mem_read16(unit::type(some_unit));
    if (!is_listed(some_sensor, sensor::types_listed, sensor::types, type)) return false;
    add(sensor::count, some_sensor, 1);
    mark_counted(some_sensor, some_unit);
    return true;
}

// any team will do: is the unit one of those the sensor is about, the teams' Buddies or the animals?
bool is_wanted(CPU* c, u32 some_sensor, u32 some_unit) {
    const u32 A_BUDDY = 1;
    const u32 who = sensor::who(some_sensor);
    const bool buddy = call_method(c, some_unit, unit::routines(some_unit), IS_WHAT) == A_BUDDY;
    return who == sensor::EVERYBODY || who == (buddy ? sensor::TEAMS : sensor::ANIMALS);
}

// true: a team was counted that was not yet
bool count_by_team(CPU* c, u32 some_sensor, u32 some_unit) {
    const u32 before = sensor::teams_in(some_sensor);
    const s32 listed = sensor::teams_listed(some_sensor);
    u32 team_number = team::number(unit::team(some_unit));
    if (g_six) team_number = six_zone_team(team_number);
    if (listed == -1) {
        if (is_wanted(c, some_sensor, some_unit)) count_for_team(some_sensor, some_unit, team_number);
    } else if (is_listed(some_sensor, sensor::teams_listed, sensor::teams, team_number)) {
        count_for_team(some_sensor, some_unit, team_number);
    }
    return sensor::teams_in(some_sensor) != before;
}

// the unit a sensor counted `index` others before
u32 counted_unit(u32 some_sensor, u32 index) { return mem_read32(counted_unit_place(some_sensor, index * 4)); }

void keep_unit(u32 some_sensor, u32 some_unit) {
    const u32 index = sensor::units_in(some_sensor);
    sensor::units_in.set(some_sensor, index + 1);
    mem_write32(counted_unit_place(some_sensor, index * 4), some_unit);
}

// GAME 800EC964: counts the unit if it is one the sensor looks for, by its type or else by its team
void count_unit(CPU* c, u32 some_sensor, u32 some_unit) {
    if (is_left_out(some_sensor, some_unit)) return;
    const u32 mode = sensor::mode(some_sensor);
    if (count_by_type(some_sensor, some_unit)) {
        if (mode == sensor::IN_ZONES || mode == sensor::GOAL) keep_unit(some_sensor, some_unit);
        return;
    }
    if (!count_by_team(c, some_sensor, some_unit)) return;
    if (mode == sensor::IN_ZONES || mode == sensor::HEALTH_ZONE || mode == sensor::TEMPERATURE_ZONE || mode == sensor::GOAL)
        keep_unit(some_sensor, some_unit);
}

// GAME 800ECC2C
void count_vehicle(u32 some_sensor, u32 some_vehicle) {
    const u32 type = (u16)vehicle_type::number(vehicle::type(some_vehicle));
    if (!is_listed(some_sensor, sensor::vehicles_listed, sensor::vehicles, type)) return;
    const bool by_health = sensor::mode(some_sensor) == sensor::VEHICLE_HEALTH;
    add(sensor::vehicles_in, some_sensor, by_health ? vehicle::riders(some_vehicle) : 1);
}

// GAME 800EC4F4
void count_vehicles(u32 some_sensor) {
    sensor::vehicles_in.set(some_sensor, 0);
    for (u32 place = game_list::first(VEHICLE_LIST); place != game_list::END; place = game_list::next(VEHICLE_LIST, place))
        count_vehicle(some_sensor, mem_read32(VEHICLES) + place * mem_read32(VEHICLE_SIZE));
}

// GAME 800ECCAC
void count_item(u32 some_sensor, u32 some_item) {
    const u32 type = mem_read16(item::type(some_item));
    if (is_listed(some_sensor, sensor::items_listed, sensor::items, type)) add(sensor::count, some_sensor, 1);
}

// GAME 800EC59C
void count_items(u32 some_sensor) {
    sensor::count.set(some_sensor, 0);
    for (u32 place = game_list::first(ITEM_LIST); place != game_list::END; place = game_list::next(ITEM_LIST, place))
        count_item(some_sensor, items_at() + place * item::SIZE);
}

// ---------------------------------------------------------------- sensors: their step

// ENG 8007910C: the unit after this one in its team's list, which goes round
u32 unit_after(u32 some_team, u32 some_unit) {
    const u32 units = team::members.at(some_team);
    u32 place = game_list::first(units);
    while (place != game_list::END && team::units(some_team, place) != some_unit) place = game_list::next(units, place);
    if (place == game_list::END) return some_unit;
    place = game_list::next(units, place);
    if (place == game_list::END) place = game_list::first(units);
    return team::units(some_team, place);
}

// does a sensor of the whole map look at this team? One that lists none looks at them all
bool looks_at_team(u32 some_sensor, u32 team_number) {
    return sensor::teams_listed(some_sensor) <= 0 || is_listed(some_sensor, sensor::teams_listed, sensor::teams, team_number);
}

void count_team_units(CPU* c, u32 some_sensor, u32 some_team) {
    if (!team::alive(some_team)) return;
    const u32 first = team::units(some_team, game_list::first(team::members.at(some_team)));
    u32 some_unit = first;
    do {
        count_unit(c, some_sensor, some_unit);
        some_unit = unit_after(some_team, some_unit);
    } while (some_unit != first);
}

void count_units_on_map(CPU* c, u32 some_sensor) {
    sensor::count.set(some_sensor, 0);
    sensor::teams_met.set(some_sensor, 0);
    sensor::teams_in.set(some_sensor, 0);
    const u32 teams = mem_read16(TEAM_COUNT);
    const u32 who = sensor::who(some_sensor);
    const bool no_animals = who == sensor::TEAMS || who == sensor::PLAYED_BY_HAND;
    const u32 end = no_animals ? teams : mem_read16(GROUP_COUNT);
    for (u32 number = who == sensor::ANIMALS ? teams : 0; number < end; number++)
        if (looks_at_team(some_sensor, number)) count_team_units(c, some_sensor, team_at(number));
}

// GAME 800EC2E0: a step of a sensor without a zone, which counts what there is on the whole map
void step_map_sensor(CPU* c, u32 some_sensor) {
    switch (sensor::mode(some_sensor)) {
    case sensor::NOTHING:
        break;
    case sensor::ITEMS:
        count_items(some_sensor);
        break;
    case sensor::CLOCK:
        if (sensor::flags(some_sensor) & sensor::CLOCK_RUNS) add(sensor::count, some_sensor, 1);
        break;
    default:
        if (sensor::vehicles_listed(some_sensor) > 0) count_vehicles(some_sensor);
        count_units_on_map(c, some_sensor);
    }
}

// the number of the only bit set, or nobody
u32 only_team_met(u32 teams_met) {
    u32 number = 0;
    while (!(teams_met >> number & 1)) number++;
    return teams_met >> number == 1 ? number : NOBODY;
}

// GAME 800ECFB8: the team that has the zone to itself, or nobody
u32 team_alone_in_zone(u32 some_sensor) {
    if (!sensor::mode(some_sensor)) return NOBODY;
    if (const u32 teams_met = sensor::teams_met(some_sensor)) return only_team_met(teams_met);
    const u32 units = sensor::units_in(some_sensor);
    if (!units) return NOBODY;
    const u32 number = team::number(unit::team(counted_unit(some_sensor, units - 1)));
    for (u32 i = 0; i + 1 < units; i++)
        if (team::number(unit::team(counted_unit(some_sensor, i))) != number) return NOBODY;
    return number;
}

// GAME 800ED134: a step of a sensor with zones. The units inside have already counted themselves in, each in its own
// step (ENG 80055600); here the zone gets its owner, and the counts start again.
void step_zone_sensor(u32 some_sensor) {
    const u32 alone = team_alone_in_zone(some_sensor);
    if (alone != NOBODY && sensor::mode(some_sensor) != sensor::GOAL) sensor::owner.set(some_sensor, alone);

    const u32 inside = total(some_sensor);
    sensor::taken_before.set(some_sensor, sensor::taken(some_sensor));
    sensor::taken.set(some_sensor, inside && inside == sensor::total_before(some_sensor));
    sensor::total_before.set(some_sensor, inside);

    if (!sensor::any_units_listed(some_sensor) && !sensor::vehicles_listed(some_sensor)) return;
    sensor::count.set(some_sensor, 0);
    sensor::teams_in.set(some_sensor, 0);
    sensor::teams_met.set(some_sensor, 0);
    sensor::units_in.set(some_sensor, 0);
    sensor::vehicles_in.set(some_sensor, 0);
}

// ---------------------------------------------------------------- points

// GAME 800EFC50: the rule's first condition with this operation, 0 none
u32 condition_with(u32 some_rule, u32 operation) {
    u32 found = 0;
    each_condition_of_rule(some_rule, [&](u32 some_condition) {
        if (condition::operation(some_condition) == operation) found = some_condition;
        return !found;
    });
    return found;
}

// GAME 800EFC04
bool uses_sensor(u32 some_rule, u32 some_sensor) {
    return !each_condition_of_rule(some_rule, [&](u32 some_condition) { return condition::sensor_a(some_condition) != some_sensor; });
}

u32 clock_of(u32 some_rule) {
    u32 clock = 0;
    each_condition_of_rule(some_rule, [&](u32 some_condition) {
        const u32 some_sensor = condition::sensor_a(some_condition);
        if (sensor::mode(some_sensor) == sensor::CLOCK) clock = some_sensor;
        return !clock;
    });
    return clock;
}

// GAME 800ED448 and 800ED494: the rules one after the other, round and round
u32 first_rule() {
    const u32 place = game_list::first(RULE_LIST);
    return !mem_read16(RULE_COUNT) || place == game_list::END ? 0 : rule_at(place);
}
u32 rule_after(u32 some_rule) {
    const u32 place = some_rule ? game_list::next(RULE_LIST, (u32)(s32)rule::place(some_rule)) : game_list::END;
    return place == game_list::END ? first_rule() : rule_at(place);
}

// The zone whose owner gets the rule's points. A rule about the zone itself names it. One that gives points as time goes
// by only names a clock: then it is the zone of the rule that starts that clock, the other one that uses it.
u32 find_points_zone(u32 some_rule) {
    const bool capture = setup::has(SETUP, battle_trait::CAPTIVES);
    u32 about_zone = condition_with(some_rule, capture ? condition::EQUALS : condition::ZONE_JUST_TAKEN);
    if (!about_zone) {
        const u32 clock = clock_of(some_rule);
        const u32 first = first_rule();
        u32 other = first;
        do {
            about_zone = is_part(A_RULE, other) ? 0 : condition_with(other, condition::ZONE_JUST_TAKEN);
            if (about_zone && other != some_rule && uses_sensor(other, clock)) break;
            other = rule_after(other);
        } while (other != first);
    }
    return condition::sensor_a(about_zone);
}

// GAME 800EFA10: a rule that is done gives its points
void give_points(CPU* c, u32 some_rule) {
    if (!rule::any_points(some_rule)) return;
    if (!rule::points_zone(some_rule)) rule::points_zone.set(some_rule, find_points_zone(some_rule));
    const s32 owner = sensor::owner(rule::points_zone(some_rule));
    rule::points_owner.set(some_rule, owner);
    if (owner < 0) return;
    for (s32 number = 0; number < (s32)mem_read32(SCORE_TEAM_COUNT); number++) {
        const s32 points = number == owner ? rule::owner_points(some_rule) : rule::other_points(some_rule);
        call_game(c, ADD_POINTS, team_at((u32)number), (u32)points, 1);
    }
}

// ---------------------------------------------------------------- rules

bool keeps_units(u32 some_sensor) {
    const u32 mode = sensor::mode(some_sensor);
    return mode == sensor::IN_ZONES || mode == sensor::TEMPERATURE_ZONE || mode == sensor::GOAL;
}

// asks every unit the sensor counted to leave; false while one is still there. A slip of the game's: the unit asked
// next is one behind the count, so the first is asked twice and the last not until the others are gone.
bool take_counted_units_away(CPU* c, u32 some_rule, u32 some_sensor) {
    bool all_gone = true;
    u32 some_unit = sensor::units_in(some_sensor) ? counted_unit(some_sensor, 0) : 0;
    for (u32 asked = 0; some_unit && asked < (u32)total(some_sensor); asked = (asked + 1) & 0xFFFF) {
        if (!call_game(c, TAKE_UNIT_AWAY, some_rule, some_unit)) all_gone = false;
        some_unit = asked < sensor::units_in(some_sensor) ? counted_unit(some_sensor, asked) : 0;
    }
    return all_gone;
}

// GAME 800EEFA0
void take_units_away(CPU* c, u32 some_rule) {
    bool all_gone = true;
    each_condition_of_rule(some_rule, [&](u32 some_condition) {
        const u32 some_sensor = condition::sensor_a(some_condition);
        if (keeps_units(some_sensor) && !take_counted_units_away(c, some_rule, some_sensor)) all_gone = false;
        return true;
    });
    if (all_gone) rule::state.set(some_rule, (rule::state(some_rule) & ~rule::RUNNING) | rule::DONE);
}

// Has the game do what a rule asks, with the lists of the rule and then with those of its parts. The game looks at the
// state of the record it is given.
void call_for_parts(CPU* c, u32 routine, u32 some_rule) {
    each_part(A_RULE, some_rule, [&](u32 part) {
        if (part != some_rule) rule::state.set(part, rule::state(some_rule));
        call_game(c, routine, part);
        return true;
    });
}

// what the rule is for: it starts it at one step and is done at the next, or once the units have left
void do_main_effect(CPU* c, u32 some_rule) {
    const u32 state = rule::state(some_rule);
    const bool running = (state & rule::RUNNING) != 0;
    switch (rule::mode(some_rule)) {
    case rule::START_CRATE_ZONE:
    case rule::STOP_CRATE_ZONE:
        rule::state.set(some_rule, running ? rule::DONE : rule::RUNNING);
        if (!running) call_for_parts(c, SWITCH_CRATE_ZONES, some_rule);
        break;
    case rule::OBJECTS_ON:
    case rule::OBJECTS_OFF:
    case rule::PAINT_OBJECTS:
        rule::state.set(some_rule, running ? rule::DONE : rule::RUNNING);
        if (!running) call_for_parts(c, SWITCH_OBJECTS, some_rule);
        break;
    case rule::SEND_UNITS:
    case rule::BRING_VEHICLES:
        if (running) {
            const bool done_already = (state & rule::DONE) != 0;
            rule::state.set(some_rule, done_already ? (u32)rule::DONE : (state | rule::DONE) & ~rule::RUNNING);
            break;
        }
        rule::state.set(some_rule, state | rule::RUNNING);
        call_for_parts(c, rule::mode(some_rule) == rule::BRING_VEHICLES ? BRING_VEHICLES_IN : SEND_UNITS_IN, some_rule);
        break;
    case rule::TAKE_UNITS_AWAY:
        if (running) take_units_away(c, some_rule);
        else rule::state.set(some_rule, rule::RUNNING);
        break;
    default:
        rule::state.set(some_rule, rule::DONE);
    }
}

// GAME 800EF3F8
void start_animations(CPU* c, u32 some_rule) {
    if (rule::state(some_rule) != rule::DONE) return;
    each_part(A_RULE, some_rule, [&](u32 part) {
        for (u32 i = 0; i < rule::animation_count(part); i++) call_game(c, START_ANIMATION, rule::animations(part, i));
        return true;
    });
}

// GAME 800EF990: sensors get their strength. The script says how much a zone heals in a second; it does so at each step
void set_strengths(u32 some_rule) {
    const s32 STEPS_A_SECOND = 25;
    each_part(A_RULE, some_rule, [&](u32 part) {
        for (u32 i = 0; i < rule::strength_count(part); i++) {
            const u32 some_sensor = rule::strength_sensors(part, i);
            const s32 value = rule::strength_values(part, i);
            const bool heals = sensor::mode(some_sensor) == sensor::HEALTH_ZONE;
            sensor::strength.set(some_sensor, (u32)(heals ? value / STEPS_A_SECOND : value));
        }
        return true;
    });
}

// GAME 800EF478: the rules this one lets start again
void make_rules_ready(u32 some_rule) {
    if (rule::state(some_rule) != rule::DONE) return;
    each_part(A_RULE, some_rule, [&](u32 part) {
        for (u32 i = 0; i < rule::ready_count(part); i++) {
            const u32 other = rule_at(rule::rules_to_ready(part, i));
            rule::state.set(other, rule::state(other) | rule::READY_AGAIN);
        }
        return true;
    });
}

bool is_done(u32 some_rule) { return (rule::state(some_rule) & rule::DONE) != 0; }

// GAME 800EE834: a rule whose conditions hold, or that goes on from the step before
void run_rule(CPU* c, u32 some_rule) {
    do_main_effect(c, some_rule);
    if (is_done(some_rule))
        each_condition_of_rule(some_rule, [&](u32 some_condition) {
            do_action(some_condition);
            return true;
        });
    call_for_parts(c, DROP_BLACK_CRATES, some_rule);
    start_animations(c, some_rule);
    set_strengths(some_rule);
    if (!is_done(some_rule)) return;
    give_points(c, some_rule);
    make_rules_ready(some_rule);
}

bool objects_are_gone(u32 some_rule) {
    return each_part(A_RULE, some_rule, [&](u32 part) {
        for (u32 i = 0; i < rule::object_count(part); i++)
            if (rule::objects(part, i)) return false;
        return true;
    });
}
bool vehicles_are_gone(u32 some_rule) {
    return each_part(A_RULE, some_rule, [&](u32 part) {
        for (u32 i = 0; i < rule::vehicle_count(part); i++)
            if (rule::vehicles(part, i)) return false;
        return true;
    });
}

// may the rule start? The objects it names must be destroyed first, unless it is they it switches; its vehicles always
bool can_start(u32 some_rule) {
    const u32 mode = rule::mode(some_rule);
    const bool switches_objects = mode == rule::OBJECTS_ON || mode == rule::OBJECTS_OFF || mode == rule::PAINT_OBJECTS;
    return (switches_objects || objects_are_gone(some_rule)) && vehicles_are_gone(some_rule) &&
           each_condition_of_rule(some_rule, condition_holds);
}

// GAME 800EE6D8
void step_rule(CPU* c, u32 some_rule) {
    if (is_done(some_rule)) {
        if (!(rule::state(some_rule) & rule::READY_AGAIN)) return;
        rule::state.set(some_rule, 0);
    }
    const bool running = (rule::state(some_rule) & rule::RUNNING) != 0;
    if (running || can_start(some_rule)) run_rule(c, some_rule);
}

// ---------------------------------------------------------------- endings

bool a_team_has_points(s32 limit) {
    for (u32 number = 0; number < mem_read32(TEAM_COUNT); number++)
        if (team::points(team_at(number)) >= limit) return true;
    return false;
}

void clear_if_clock(u32 some_sensor) {
    if (sensor::mode(some_sensor) == sensor::CLOCK) sensor::count.set(some_sensor, 0);
}

// GAME 800F01BC: a battle played to a number of points. Time and points share one condition: as soon as a team has the
// points it is made to hold, and until then its clock is put back a step, so that time never ends the battle.
void check_points_limit() {
    const s32 limit = setup::points_limit(SETUP);
    if (setup::has(SETUP, battle_trait::IS_MISSION) || limit < 0) return;
    const u32 some_condition = mem_read32(LIMIT_CONDITION);
    const u32 clock = condition::sensor_a(some_condition);
    if (!a_team_has_points(limit)) {
        const u32 steps = sensor::count(clock);
        sensor::count.set(clock, steps > 1 ? steps - 1 : 0);
        return;
    }
    condition::always_true.set(some_condition, 1);
    clear_if_clock(clock);
    clear_if_clock(condition::sensor_b(some_condition));
}

// the teams of an ending that is decided by points
u32 listed_team(u32 some_ending, u32 index) { return team_at(ending::teams(some_ending, index)); }

s32 best_points(u32 some_ending, u32 teams, bool most) {
    s32 best = most ? (s32)0x80000000u : 0x7FFFFFFF;
    for (u32 i = 0; i < teams; i++) {
        const s32 points = team::points(listed_team(some_ending, i));
        if (most ? points > best : points < best) best = points;
    }
    return best;
}

// an ending with nothing in it yet (GAME 800F0698)
void clear_ending(u32 some_ending) {
    ending::condition_count.set(some_ending, 0);
    ending::team_count.set(some_ending, 0);
    ending::unlock_count.set(some_ending, 0);
    ending::mission_count.set(some_ending, 0);
    for (u32 i = 0; i < 3; i++) ending::unlock_options.set(some_ending, i, ending::NO_OPTION);
}

void copy_unlocks(u32 from, u32 to) {
    ending::unlock_count.set(to, ending::unlock_count(from));
    ending::unlock_options.set(to, 0, ending::unlock_options(from, 0));
    ending::unlock_options.set(to, 1, ending::unlock_options(from, 1));
    for (u32 i = 0; i < ending::unlock_count(from); i++) ending::unlocks.set(to, i, ending::unlocks(from, i));
    ending::mission_count.set(to, ending::mission_count(from));
    for (u32 i = 0; i < ending::mission_count(from); i++) ending::missions.set(to, i, ending::missions(from, i));
}

// GAME 800F1E00: the time or the points are up. Who has the most points wins (or the fewest, loses): the game is given
// an ending made up for that, with those teams alone. It stands on the game's stack, where the game's own made it.
void end_by_points(CPU* c, u32 some_ending) {
    const u32 STACK = 112, MADE_AT = 16;
    c->r[29] -= STACK;
    const u32 made = c->r[29] + MADE_AT;
    const bool most = ending::type(some_ending) == ending::MOST_POINTS;
    const bool all = ending::team_count(some_ending) == -1;
    const u32 teams = all ? mem_read16(SCORE_TEAM_COUNT) : (u16)ending::team_count(some_ending);
    const s32 best = best_points(some_ending, teams, most);

    clear_ending(made);
    ending::type.set(made, most ? ending::WIN : ending::LOSE);
    u32 chosen = 0;
    for (u32 i = 0; i < teams; i++) {
        const u32 some_team = listed_team(some_ending, i);
        const bool in_play = (s32)team::alive(some_team) > 0 && !team::lost(some_team);
        if (team::points(some_team) != best || !in_play) continue;
        ending::team_count.set(made, chosen + 1);
        ending::teams.set(made, chosen++, i);      // a slip of the game's: its place in the list, not its number
    }
    if (chosen) {
        copy_unlocks(some_ending, made);
        call_game(c, END_MATCH, made);
        call_game(c, SHOW_RESULT, made);
    }
    const u32 NOT_IN_THE_LIST = 2;                 // an odd number would give its place in the list of endings back
    call_game(c, LET_GO_OF_ENDING, made, NOT_IN_THE_LIST);
    c->r[29] += STACK;
}

bool ending_holds(CPU* c, u32 some_ending) {
    // a Death Match ends at once when only computers are left
    if (setup::has(SETUP, battle_trait::ENDS_WITHOUT_PLAYERS) && call_game(c, NO_HUMAN_TEAM_LEFT, some_ending)) return true;
    return each_condition_of_ending(some_ending, condition_holds);
}

// has a team of the ending units left? (added up in 16 bits, as in the game)
bool someone_is_alive(u32 some_ending) {
    const bool all = ending::team_count(some_ending) == -1;
    const u32 teams = all ? mem_read16(TEAM_COUNT) : (u16)ending::team_count(some_ending);
    u32 alive = 0;
    for (u32 i = 0; i < teams; i++) {
        const u32 some_team = listed_team(some_ending, i);
        if (!team::lost(some_team)) alive += team::alive(some_team);
    }
    return (u16)alive != 0;
}

// GAME 800F09E0
void step_ending(CPU* c, u32 some_ending) {
    if (ending::type(some_ending) == ending::SPENT || !ending_holds(c, some_ending)) return;
    const u32 type = ending::type(some_ending);
    const bool for_the_beaten = type == ending::LOSE || type == ending::FEWEST_POINTS;   // dead teams can lose, not win
    if (!for_the_beaten && !someone_is_alive(some_ending)) return;
    switch (type) {
    case ending::WIN:
    case ending::LOSE:
        call_game(c, END_MATCH, some_ending);
        call_game(c, SHOW_RESULT, some_ending);
        break;
    case ending::BONUS:
        ending::type.set(some_ending, ending::SPENT);
        break;
    case ending::MOST_POINTS:
    case ending::FEWEST_POINTS:
        if (call_game(c, LIMIT_REACHED)) end_by_points(c, some_ending);
        break;
    }
}

// ---------------------------------------------------------------- zones

bool is_in_a_zone(u32 some_sensor, s32 x, s32 z) {
    return !each_part(A_SENSOR, some_sensor, [&](u32 part) {
        for (u32 i = 0; i < sensor::zone_count(part); i++) {
            const bool across = sensor::zone_left(part, i) <= x && x <= sensor::zone_right(part, i);
            const bool along = sensor::zone_top(part, i) <= z && z <= sensor::zone_bottom(part, i);
            if (across && along) return false;
        }
        return true;
    });
}

// the half-tile, counted from the map's corner, of a place counted from its middle
s32 half_tile(s32 place) { return (place + 16384) / 256; }

// GAME 800EC824: lists the sensors with a zone that this place is in; how many. Only for a level with parts: the game's
// own would list a part as well.
u32 list_zones_at(u32 place, u32 list) {
    const s32 x = half_tile((s16)mem_read16(place));
    const s32 z = half_tile((s16)mem_read16(place + 4));
    u32 found = 0;
    for (u32 i = 0; i < mem_read16(SENSOR_COUNT); i++) {
        const u32 some_sensor = mem_read32(SENSORS) + i * sensor::SIZE;
        if (!sensor::mode(some_sensor) || !sensor::on(some_sensor) || is_part(A_SENSOR, some_sensor)) continue;
        if (is_in_a_zone(some_sensor, x, z)) mem_write32(zone_here_place(list, found++ * 4), some_sensor);
    }
    return found;
}
}  // namespace

// ---------------------------------------------------------------- in the place of the game's routines (recomp/mode_rules.inc)
// The arguments are where the game's code leaves them: a0 in r[4], a1 in r[5]; what is returned goes in r[2].

// A sensor's record has room for 12 of the units it counted. The others have theirs here, a row for each sensor; the sensors
// after the last row share it, so that one of them with more than 12 units may take one for another, and does no harm.
u32 counted_unit_place(u32 some_sensor, u32 offset) {
    const u32 MORE_COUNTED_UNITS = PORT_RAM + 0xEA000, ROWS = 200;
    const u32 UNITS_MOST = MORE_UNIT_PLACES + NPC_PLACES + ANIMAL_PLACES;      // all there can be in a battle
    const u32 in_record = sensor::UNIT_PLACES * 4, row_size = UNITS_MOST * 4 - in_record;
    if (offset < in_record) return sensor::units.at(some_sensor, 0) + offset;
    const u32 row = std::min((some_sensor - mem_read32(SENSORS)) / sensor::SIZE, ROWS - 1);
    return MORE_COUNTED_UNITS + row * row_size + std::min(offset - in_record, row_size - 4);
}

// A level's script was read into records: which of them go on in which (split_script says it behind the script itself, in the
// level's file). Returns its argument, as the game's line it stands in needs it.
u32 script_loaded(u32 level_header) {
    const u32 HEADER_AT = 16, PARTS_AT = 12, ENTRY_BYTES = 12;
    const u32 file = level_header - HEADER_AT;
    const u32 behind = mem_read32(file + PARTS_AT);
    if (mem_read32(SCRIPT_HAS_PARTS))              // of the level before
        for (u32 at = PART_AFTER; at < PART_COUNT + 3 * 4; at += 4) mem_write32(at, 0);
    if (!behind) return level_header;
    const u32 count = mem_read32(file + behind);
    for (u32 i = 0; i < count; i++) {
        const u32 entry = file + behind + 4 + i * ENTRY_BYTES;
        const u32 kind = mem_read32(entry), before = mem_read32(entry + 4), part = mem_read32(entry + 8);
        mem_write16(part_after_place(kind, before), (u16)(part + 1));
        const u32 parts = PART_COUNT + kind * 4;
        if (!mem_read32(parts)) mem_write32(FIRST_PART + kind * 4, part);
        mem_write32(parts, mem_read32(parts) + 1);
    }
    mem_write32(SCRIPT_HAS_PARTS, count);
    return level_header;
}

void mode_zones_at(CPU* c) {               // GAME 800EC824: a0 a place, a1 where to list the zones it is in; how many
    const u32 place = c->r[4], list = c->r[5];
    c->r[2] = list_zones_at(place, list);
}
void mode_team_alone(CPU* c) {             // GAME 800ECFB8: a0 a sensor with zones; the team alone in it, or -1
    const u32 some_sensor = c->r[4];
    c->r[2] = team_alone_in_zone(some_sensor);
}
void mode_condition(CPU* c) {              // ENG 80072528: a0 a condition; 1 if it holds
    const u32 some_condition = c->r[4];
    c->r[2] = condition_holds(some_condition);
}
void mode_action(CPU* c) {                 // ENG 80072788: a0 a condition
    const u32 some_condition = c->r[4];
    do_action(some_condition);
}
void mode_count_unit(CPU* c) {             // GAME 800EC964: a0 a sensor, a1 a unit
    const u32 some_sensor = c->r[4], some_unit = c->r[5];
    count_unit(c, some_sensor, some_unit);
}
void mode_count_vehicles(CPU* c) {         // GAME 800EC4F4: a0 a sensor
    const u32 some_sensor = c->r[4];
    count_vehicles(some_sensor);
}
void mode_count_vehicle(CPU* c) {          // GAME 800ECC2C: a0 a sensor, a1 a vehicle
    const u32 some_sensor = c->r[4], some_vehicle = c->r[5];
    count_vehicle(some_sensor, some_vehicle);
}
void mode_count_items(CPU* c) {            // GAME 800EC59C: a0 a sensor
    const u32 some_sensor = c->r[4];
    count_items(some_sensor);
}
void mode_count_item(CPU* c) {             // GAME 800ECCAC: a0 a sensor, a1 an item
    const u32 some_sensor = c->r[4], some_item = c->r[5];
    count_item(some_sensor, some_item);
}
void mode_map_sensor(CPU* c) {             // GAME 800EC2E0: a0 a sensor without a zone
    const u32 some_sensor = c->r[4];
    step_map_sensor(c, some_sensor);
}
void mode_zone_sensor(CPU* c) {            // GAME 800ED134: a0 a sensor with zones
    const u32 some_sensor = c->r[4];
    step_zone_sensor(some_sensor);
}
void mode_run_rule(CPU* c) {               // GAME 800EE834: a0 a rule
    const u32 some_rule = c->r[4];
    if (!is_part(A_RULE, some_rule)) run_rule(c, some_rule);
}
void mode_ending(CPU* c) {                 // GAME 800F09E0: a0 an ending
    const u32 some_ending = c->r[4];
    if (!is_part(AN_ENDING, some_ending)) step_ending(c, some_ending);
}

// The three below run once per step of the match (ENG 800A6A8C): first the endings, then the rules, then the sensors.
// The place after is read before the record is worked on, for it may leave the list.

void mode_sensors(CPU* c) {                // GAME 800EBEB0
    if (!mem_read16(SENSOR_COUNT)) return;
    u32 place = game_list::first(SENSOR_LIST);
    while (place != game_list::END) {
        const u32 some_sensor = mem_read32(SENSORS) + place * sensor::SIZE;
        place = game_list::next(SENSOR_LIST, place);
        if (is_part(A_SENSOR, some_sensor)) continue;
        call_method(c, some_sensor, sensor::routines(some_sensor), SENSOR_STEP);
    }
}

void mode_rules(CPU* c) {                  // GAME 800ED5D8
    if (!mem_read16(RULE_COUNT) || mem_read32(MATCH_IS_OVER)) return;
    u32 place = game_list::first(RULE_LIST);
    while (place != game_list::END) {
        const u32 some_rule = rule_at(place);
        place = game_list::next(RULE_LIST, place);
        if (!is_part(A_RULE, some_rule)) step_rule(c, some_rule);
    }
}

void mode_endings(CPU* c) {                // GAME 800F0038
    if (!mem_read16(ENDING_COUNT) || mem_read32(MATCH_IS_OVER)) return;
    check_points_limit();
    u32 place = game_list::first(ENDING_LIST);
    while (place != game_list::END && !mem_read32(MATCH_IS_OVER)) {
        const u32 some_ending = mem_read32(ENDINGS) + place * ending::SIZE;
        place = game_list::next(ENDING_LIST, place);
        if (is_part(AN_ENDING, some_ending)) continue;
        c->r[4] = some_ending;             // six_not_over reads it there: with 5 or 6 teams the port decides a Death Match's end
        if (g_six && six_not_over(c)) continue;
        step_ending(c, some_ending);
    }
}
