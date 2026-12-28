// teams_test.cpp - test harness: the cases on which the routines of team_*.cpp are compared with the game's own
// (routine_test.h). Each takes a team of the battle and gives it members, enemies and allies drawn at random.
#include "routine_test.h"
#include "teams.h"
#include <algorithm>

namespace {

constexpr u32 PAD_COUNT = 4, BUDDIES_BY_GAME = 16;
const u32 BUDDIES = ra(0x80110058u);

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}

// Places for units, whether one is there or not: these routines only look at the numbers of its record that are set here
u32 any_buddy(RoutineCase& test) {
    return units_moved() ? units_at() + test.random(units_places()) * unit::SIZE : BUDDIES + test.random(BUDDIES_BY_GAME) * unit::SIZE;
}

u32 any_team(RoutineCase& test) {
    const u32 count = mem_read32(GROUP_COUNT);
    if (!count) test.skip();
    return team_at(count ? test.random(count) : 0);
}

// Some places of a list in use, in any order, each with something from `one_more`. -> what the list holds
template <class OneMore> std::vector<u32> fill(RoutineCase& test, u32 a_team, const TeamList& list, OneMore one_more) {
    const u32 record = a_team + list.places_in_use, count = game_list::places(record);
    if (!count || count > list.row.count || !game_list::next_row(record)) return {};
    std::vector<u32> places;
    for (u32 i = 0; i < count; i++) places.insert(places.begin() + test.random(i + 1), i);
    const u32 used = test.chance(15) ? count : test.chance(25) ? 1 : test.random(count + 1);
    std::vector<u32> held;
    const auto link = [&](const Field<u32>& row, u32 place, u32 value) { test.set16(row(record) + 2 * place, value); };
    for (u32 i = 0; i < used; i++) {
        link(game_list::previous_row, places[i], i ? places[i - 1] : game_list::END);
        link(game_list::next_row, places[i], i + 1 < used ? places[i + 1] : game_list::END);
        held.push_back(one_more());
        test.set32(list.row.at(a_team, places[i]), held.back());
    }
    for (u32 i = used; i < count; i++) link(game_list::free_row, i, places[i]);
    set(test, game_list::used, record, used);
    set(test, game_list::first, record, used ? places[0] : game_list::END);
    return held;
}

// Every team of the battle with members, enemies and allies; -> what one of them holds in each list
struct Lists { std::vector<u32> members, enemies, allies; };

Lists fill_all(RoutineCase& test, u32 wanted) {
    Lists its;
    for (u32 i = 0; i < mem_read32(GROUP_COUNT); i++) {
        const u32 one = team_at(i);
        const Lists lists = {fill(test, one, MEMBERS, [&] { return any_buddy(test); }), fill(test, one, ENEMIES, [&] { return any_team(test); }),
                             fill(test, one, ALLIES, [&] { return any_team(test); })};
        if (one == wanted) its = lists;
    }
    return its;
}

u32 one_of(RoutineCase& test, const std::vector<u32>& held, u32 otherwise) {
    return held.empty() || test.chance(25) ? otherwise : test.pick(held);
}

// ---------------------------------------------------------------- the cases

u32 team_with_lists(RoutineCase& test) {
    const u32 a_team = any_team(test);
    test.argument(0, a_team);
    fill_all(test, a_team);
    return a_team;
}

void team_alone(RoutineCase& test) { team_with_lists(test); }
void no_argument(RoutineCase& test) {
    for (u32 i = 0; i < mem_read32(GROUP_COUNT); i++)
        set(test, team::points, team_at(i), test.chance(10) ? 0x80000000u + test.random(2) : (u32)test.random_between(-3, 5));
}

void team_and_number(RoutineCase& test) {
    test.argument(0, any_team(test));
    test.argument(1, test.random(8) + (test.chance(20) ? 0x10000 : 0));
}

void who_is_made(RoutineCase& test) {
    test.argument(0, test.random(2));
    test.argument(1, test.chance(80) ? 0xFFFF : 0);
}

// A unit that is told to be of a team; the round its type goes may be any, or none
void unit_and_team_number(RoutineCase& test) {
    const u32 one = any_buddy(test), number = place_of_team(any_team(test));
    if (game_list::full(team::members.at(team_at(number)))) test.skip();
    test.argument(0, one);
    test.argument(1, number + (test.chance(20) ? 0x10000 : 0));
    set(test, unit_type::route_and_next, unit::type(one), test.random(4));
}

void team_and_pad_number(RoutineCase& test) {
    test.argument(0, any_team(test));
    test.argument(1, test.random(PAD_COUNT));
}

void team_and_pad(RoutineCase& test) {
    test.argument(0, any_team(test));
    test.argument(1, test.chance(20) ? 0 : pad_at(test.random(PAD_COUNT)));
}

void team_and_points(RoutineCase& test) {
    test.argument(0, any_team(test));
    test.argument(1, (u32)test.random_between(-100, 0x10000));
    test.argument(2, test.random(2));
    set(test, setup::all_points, MATCH_SETUP, test.random(2));
}

void team_and_free_build(RoutineCase& test) {
    const u32 a_team = team_at(test.random(TEAMS_BY_GAME));
    if (!team::pad(a_team)) {
        test.skip();
        return;
    }
    test.argument(0, a_team);
    test.argument(1, test.random(2));
    set(test, team::free_build, a_team, test.random(2));
    set(test, pad::off, team::pad(a_team), test.chance(30));
}

void team_and_unit(RoutineCase& test) {
    const u32 a_team = any_team(test);
    const std::vector<u32> members = fill_all(test, a_team).members;
    const u32 unit = one_of(test, members, any_buddy(test));
    test.argument(0, a_team);
    test.argument(1, unit);
    set(test, team::captain, a_team, test.chance(50) ? unit : any_buddy(test));
    set(test, team::lost, a_team, test.chance(30));
    set(test, team::steered, a_team, test.random(2));
    set(test, setup::battle_type, MATCH_SETUP, test.random(5));
    set(test, setup::map, MATCH_SETUP, test.chance(20) ? setup::MAP_EMPTY_TEAM_STAYS : test.random(40));
    for (const u32 member : members) {
        set(test, unit::control, member, test.random(3));
        set(test, unit::view, member, test.chance(30));
    }
}

void team_and_other_team(RoutineCase& test) {
    const u32 a_team = any_team(test);
    const Lists lists = fill_all(test, a_team);
    test.argument(0, a_team);
    test.argument(1, one_of(test, test.chance(50) ? lists.enemies : lists.allies, any_team(test)));
}

// The game itself does not look whether a list is full before it takes a place
void team_and_team_to_add(RoutineCase& test, const TeamList& list) {
    const u32 a_team = any_team(test);
    fill_all(test, a_team);
    test.argument(0, a_team);
    test.argument(1, any_team(test));
    const auto changes = test.changes();
    for (const auto& change : changes)
        if (change.address == a_team + list.places_in_use + game_list::used.offset && change.value >= list.row.count) test.skip();
}
void team_and_enemy_to_add(RoutineCase& test) { team_and_team_to_add(test, ENEMIES); }
void team_and_ally_to_add(RoutineCase& test) { team_and_team_to_add(test, ALLIES); }

void team_and_vehicle(RoutineCase& test) {
    const u32 record = any_buddy(test);              // only its driver counts
    const u32 a_team = team_with_lists(test);
    (void)a_team;
    test.argument(1, record);
    set(test, vehicle::driver, record, test.chance(20) ? 0 : any_buddy(test));
}

void team_and_base(RoutineCase& test) {
    team_with_lists(test);
    const u32 thing = any_buddy(test);               // only its flags count
    test.argument(1, thing);
    set(test, scenery::flags, thing, test.random(4));
    for (u32 i = 0; i < mem_read32(GROUP_COUNT); i++) {
        const u32 its_pad = pad_at(i % PAD_COUNT);
        set(test, team::pad, team_at(i), its_pad);
        set(test, pad::base_thing, its_pad, test.chance(35) ? thing : any_buddy(test));
    }
}

void team_and_place(RoutineCase& test) {
    const u32 a_team = any_team(test);
    const std::vector<u32> members = fill_all(test, a_team).members;
    const u32 target = any_buddy(test) + unit::BOUND_FOR;
    test.argument(0, a_team);
    test.argument(1, target);
    test.argument(2, one_of(test, members, 0));
    const auto place = [&](u32 at) {
        test.set32(at, test.random(2));
        test.set32(at + 4, test.random(2) + (test.random(2) << 16));
    };
    place(target);
    for (const u32 member : members) place(member + unit::BOUND_FOR);
}

void team_and_its_group(RoutineCase& test) {
    team_with_lists(test);
    test.argument(0, team_at(test.random(8)));
    test.set32(GROUP_COUNT, test.random(9));
}

// ---------------------------------------------------------------- who is in the battle

constexpr u32 SPARE = 0x8000E000u;                   // memory that no one uses: for what a routine is given to read
const u32 VIEW_COUNT = ra(0x800BD148u), PAD_AMOUNT = ra(0x8011669Cu), LEVEL = ra(0x800C04F8u), LEVEL_UNITS = 24;
const u32 VEHICLES_IN_USE = ra(0x8011736Cu), VEHICLES = ra(0x80117EF4u);     // a list; -> the vehicles
const u32 UNIT_TYPES = ra(0x80119B00u), TOYS_OF_PILES = ra(0x8011A328u), LIST_OF_CRATES = ra(0x8011603Cu);
constexpr u32 FIRST_PLACED_TYPE = 7, UNIT_TYPE_COUNT = 58, TEAM_BUDDY_TYPES = 55;

// The Buddies that are really there: what these routines do goes deep into a unit
std::vector<u32> buddies_in_battle() {
    std::vector<u32> found;
    for (u32 i = 0; i < TEAMS_BY_GAME; i++)
        for (u32 place = 0; place < team::UNIT_PLACES; place++)
            if (const u32 one = team::units(team_at(i), place)) found.push_back(one);
    return found;
}

void set_match(RoutineCase& test) {
    set(test, setup::battle_type, MATCH_SETUP, test.random(5));
    set(test, setup::players, MATCH_SETUP, test.random(3));
    set(test, setup::views, MATCH_SETUP, test.random(3));
    set(test, setup::word_12, MATCH_SETUP, test.chance(70) ? setup::NONE : 1);
    set(test, setup::story, MATCH_SETUP, test.chance(30));
    if (test.chance(30)) set(test, setup::map, MATCH_SETUP, test.pick({14, 22, 28, 30, 31, 32}));
}

void any_views(RoutineCase& test) {
    const std::vector<u32> buddies = buddies_in_battle();
    if (buddies.empty()) {
        test.skip();
        return;
    }
    set_match(test);
    test.set16(VIEW_COUNT, 1 + test.random(3));
    for (u32 i = 0; i < TEAMS_BY_GAME; i++) {
        const u32 a_view = view_at(i);
        if (!view::camera(a_view)) test.set32(view::camera.at(a_view), view::camera(view_at(0)));
        set(test, view::unit, a_view, test.chance(20) ? 0 : test.pick(buddies));
        set(test, view::wants_next, a_view, test.chance(60));
        set(test, view::wait_steps, a_view, test.chance(30) ? test.random(4) : 0);
    }
    for (const u32 one : buddies) {
        if (test.chance(40)) set(test, unit::state_flags, one, unit::state_flags(one) ^ test.pick({0x100u, 0x200u}));
        if (test.chance(20)) set(test, unit::team, one, team_at(test.random(TEAMS_BY_GAME)));
    }
    test.argument(0, test.pick(buddies));
}

// One team loses all its members but one, so that a view of it finds no other
void any_views_of_small_teams(RoutineCase& test) {
    any_views(test);
    for (u32 i = 0; i < TEAMS_BY_GAME; i++) {
        const u32 list = team::members.at(team_at(i)), first = game_list::first(list);
        if (first == game_list::END || !test.chance(60)) continue;
        test.set16(game_list::next_row(list) + 2 * first, game_list::END);
        set(test, game_list::used, list, 1);
        if (test.chance(60)) test.argument(0, team::units(team_at(i), first));
    }
}

bool toys_are_there() {
    for (const u32 pile : {0, 2, 6, 9, 13})
        if (!mem_read32(TOYS_OF_PILES + 4 * pile)) return false;
    return true;
}

void team_to_fill(RoutineCase& test) {
    const u32 number = test.random(TEAMS_BY_GAME), a_team = team_at(number);
    set_match(test);
    test.argument(0, a_team);
    test.argument(1, test.random(4));
    test.argument(2, test.random(2));
    test.argument(3, number == 0 && test.chance(50));
    if (test.chance(50)) set(test, team::steered, a_team, 0);
    if (test.chance(70)) {
        const u32 list = team::members.at(a_team), first = game_list::first(list);
        if (first == game_list::END || test.chance(50)) {
            set(test, game_list::used, list, 0);
            set(test, game_list::first, list, game_list::END);
        } else {
            set(test, game_list::used, list, 1);
            test.set16(game_list::next_row(list) + 2 * first, game_list::END);
        }
    }
    if (!toys_are_there()) test.skip();
}

u32 any_type(RoutineCase& test, u32 from, u32 to) {
    std::vector<u32> types;
    for (u32 type = from; type < to; type++)
        if (mem_read32(UNIT_TYPES + 4 * type)) types.push_back(type);
    if (types.empty()) test.skip();
    return types.empty() ? 0 : test.pick(types);
}

void first_unit_of_team(RoutineCase& test) {
    set_match(test);
    const u32 number = test.random(TEAMS_BY_GAME), buddy_toy = mem_read32(TOYS_OF_PILES + 4 * 2);
    test.argument(0, SPARE);
    test.argument(1, number);
    test.argument(2, test.chance(50) ? 0 : test.random(5));
    test.set16(SPARE, any_type(test, 0, TEAM_BUDDY_TYPES));
    test.set32(first_unit::weapon.at(SPARE), test.chance(50) ? first_unit::NONE : test.pick({toy::number(mem_read32(TOYS_OF_PILES))}));
    const u32 vehicles = game_list::used(VEHICLES_IN_USE) ? mem_read32(VEHICLES) : 0;   // only its kind is sure to be loaded
    test.set32(first_unit::vehicle.at(SPARE), vehicles && test.chance(30) ? vehicle::number(vehicles) : first_unit::NONE);
    test.set32(first_unit::has_crate.at(SPARE), test.random(2));
    if (test.chance(20)) set(test, game_list::used, LIST_OF_CRATES, 40);
    if (!buddy_toy || !mem_read32(TOYS_OF_PILES)) test.skip();
    if (test.chance(50)) {
        const u32 type = mem_read32(UNIT_TYPES + 4 * toy::number(buddy_toy));
        set(test, unit_type::flags_68, type, unit_type::flags_68(type) ^ unit_type::GREETS);
    }
    // The type that the enemies have on four maps of the story is not loaded in a battle: a Buddy's stands in for it
    constexpr u32 STORY_ENEMY = UNIT_TYPES + 4 * 52;
    if (!mem_read32(STORY_ENEMY)) test.set32(STORY_ENEMY, mem_read32(UNIT_TYPES + 4 * toy::number(buddy_toy)));
    if (test.chance(30)) {
        set(test, setup::story, MATCH_SETUP, 1);
        set(test, setup::map, MATCH_SETUP, 26 + test.random(8));
        set(test, setup::word_12, MATCH_SETUP, setup::NONE);
        set(test, setup::players, MATCH_SETUP, 1);
    }
}

void teams_without_pads(RoutineCase& test) {
    set_match(test);
    if (test.chance(50)) test.set32(PAD_AMOUNT, 2), test.set32(TEAM_COUNT, 2);
    for (u32 i = 0; i < PAD_COUNT; i++)                     // a map with fewer bases: a unit stands in for what is not there
        for (const auto& field : {pad::base_thing, pad::base_sign})
            if (!field(pad_at(i))) set(test, field, pad_at(i), any_buddy(test));
}

void teams_and_lists(RoutineCase& test) {
    fill_all(test, 0);
    for (u32 i = 0; i < mem_read32(TEAM_COUNT); i++)
        for (const u32 list : {team::ENEMY_LIST, team::ALLY_LIST})
            if (test.chance(60)) set(test, game_list::used, team_at(i) + list, 0), set(test, game_list::first, team_at(i) + list, game_list::END);
}

// The order lies beyond the word that says where the script is read
void order_of_script(RoutineCase& test) {
    const u32 script = SPARE, order = SPARE + 16 + 4;
    const u32 enemies = test.random(4), allies = test.random(4);
    test.argument(0, script);
    test.set32(script, order - 4);
    set(test, team_order::enemies, order, enemies);
    set(test, team_order::allies, order, allies);
    set(test, team_order::number, order, test.random(mem_read32(GROUP_COUNT)));
    set(test, team_order::angle, order, test.pick({360u, (u32)-360, 0u, 1u, 512u, 2049u, 0u - 700u}));
    set(test, team_order::build_item, order, test.chance(50) ? 0 : test.random(8));
    set(test, team_order::recipe, order, test.chance(50) ? 0 : 1 + test.random(18));
    for (u32 i = 0; i < enemies + allies; i++) test.set32(order + team_order::SIZE + 4 * i, test.random(mem_read32(GROUP_COUNT)));
    if (test.chance(30)) test.set32(TEAM_COUNT, 2);
    for (u32 i = 0; i < mem_read32(GROUP_COUNT); i++)       // room for all of them
        for (const u32 list : {team::ENEMY_LIST, team::ALLY_LIST}) {
            const u32 used = game_list::used(team_at(i) + list);
            if (used > team::ALLY_PLACES - 3) test.skip();
        }
}

void units_of_level(RoutineCase& test) {
    const u32 placed = SPARE + 64, units = test.random(5), groups = test.random(3);
    set_match(test);
    test.set32(LEVEL, SPARE);
    test.set32(SPARE + LEVEL_UNITS, placed - SPARE);
    set(test, placed_units::units, placed, units);
    set(test, placed_units::groups, placed, groups);
    for (u32 i = 0; i < units; i++) {
        const u32 row = placed + placed_units::FIRST + i * placed_unit::SIZE;
        const u32 type = any_type(test, FIRST_PLACED_TYPE, UNIT_TYPE_COUNT), numbers = mem_read32(UNIT_TYPES + 4 * type);
        set(test, placed_unit::type, row, type);
        test.set16(row + placed_unit::group.offset, test.random(groups ? groups : 1));    // and no route
        set(test, placed_unit::x, row, (u32)test.random_between(-8000, 8000));
        set(test, placed_unit::z, row, (u32)test.random_between(-8000, 8000));
        if (test.chance(30)) set(test, unit_type::placed, numbers, 6 + test.random(4));
        if (test.chance(30)) set(test, unit_type::group_count, numbers, test.random(4));
    }
    for (u32 i = TEAMS_BY_GAME; i < team::ALLY_PLACES; i++) {    // the records of the groups: like the first team's, but empty
        for (u32 at = 0; at < team::SIZE; at += 4) test.set32(team_at(i) + at, mem_read32(team_at(0) + at));
        for (const u32 list : {team::members.offset, team::ENEMY_LIST, team::ALLY_LIST}) {
            set(test, game_list::used, team_at(i) + list, 0);
            set(test, game_list::first, team_at(i) + list, game_list::END);
        }
    }
}

// ---------------------------------------------------------------- what is counted

void any_counts(RoutineCase& test, u32 most) {
    for (u32 i = 0; i < TEAMS_BY_GAME; i++)
        for (u32 at = 0; at < team_count::SIZE; at += 2)
            test.set16(counts_of(i) + at, test.chance(30) ? 0 : test.random(most));
}

void death(RoutineCase& test) {
    const u32 dead = any_buddy(test);
    any_counts(test, 0x10000);
    test.argument(0, test.chance(5) ? 0 : dead);
    test.argument(1, test.chance(20) ? 0 : any_team(test));
    // It answers what sort it is with a routine of its own: a unit's, a ghost's or an animal's
    const u32 sorts[] = {ra(0x8005F428u), ra(0x8006776Cu), ra(0x80069E58u)};
    test.set32(own_routine::SORT.at(SPARE), sorts[test.random(3)]);
    test.set32(own_routine::SORT.at(SPARE) - 4, 0);
    set(test, thing::routines, dead, SPARE);
}

void wreck(RoutineCase& test) {
    any_counts(test, 0x10000);
    test.argument(0, test.chance(10) ? 0 : any_team(test));
    test.argument(1, SPARE);
    test.set32(scenery::flags.at(SPARE), test.random(256));
}

void thing_to_count(RoutineCase& test) {
    any_counts(test, 0x10000);
    test.argument(0, test.chance(10) ? 0 : any_team(test));
    test.argument(1, test.random(team_count::COUNTED_THINGS));
    test.argument(2, test.random(0x10000));
}

void order_to_count(RoutineCase& test) {
    any_counts(test, 0x10000);
    test.argument(0, any_team(test));
    test.argument(1, test.chance(20) ? 573 : 255 + test.random(20));
}

void counts_for_awards(RoutineCase& test) {
    any_counts(test, test.pick({3, 20, 200, 0x10000}));
    set(test, setup::battle_type, MATCH_SETUP, test.random(5));
    test.argument(0, test.random(TEAMS_BY_GAME + 1));
}

void counts_to_clear(RoutineCase& test) { any_counts(test, 0x10000); }

// ---------------------------------------------------------------- the end of a battle

constexpr u32 ENDING = SPARE + 0x200, WINNERS = SPARE + 0x300, OPENED = SPARE + 0x340;
const u32 ENDINGS = ra(0x801197F0u), ENDING_LIST = ra(0x801197D8u), BATTLE_END = ra(0x800C0468u), LAST_PLACE = ra(0x800B5804u);
const u32 UNITS_IN_USE = ra(0x8010C230u), LEVEL_PLACES = 4;

// The end as it was so far: whom it shows as winners, whether it is over
void any_end(RoutineCase& test) {
    set_match(test);
    set(test, setup::map, MATCH_SETUP, test.random(32));
    set(test, setup::all_points, MATCH_SETUP, test.chance(30));
    const u32 shown = test.chance(40) ? 0 : 1 + test.random(6);
    for (u32 i = 0; i < 4; i++) test.set16(shown_winner_place(BATTLE_END, 2 * i), test.random(TEAMS_BY_GAME));
    for (u32 i = 4; i < 7; i++) test.set16(shown_winner_place(BATTLE_END, 2 * i), test.random(TEAMS_BY_GAME));
    set(test, battle_end::state, BATTLE_END, shown | (test.chance(30) ? battle_end::OVER : 0) | (test.chance(10) ? battle_end::PLAYER_LOST : 0));
    for (u32 i = 0; i < TEAMS_BY_GAME; i++) {
        if (test.chance(30)) set(test, team::lost, team_at(i), 1);
        if (test.chance(40)) {
            const u32 list = team::members.at(team_at(i));
            set(test, game_list::used, list, 0);
        }
        if (test.chance(30)) set(test, game_list::used, team_at(i) + team::ENEMY_LIST, 0);
    }
}

void fill_ending(RoutineCase& test, u32 some_ending, u32 type) {
    for (u32 at = 0; at < ending::SIZE; at += 4) test.set32(some_ending + at, 0);
    set(test, ending::type, some_ending, type);
    const u32 named = test.random(5);
    test.set16(ending::team_count.at(some_ending), test.chance(40) ? 0xFFFF : named);
    for (u32 i = 0; i < 4; i++) test.set16(ending::teams.at(some_ending, i), (i + test.random(2)) % TEAMS_BY_GAME);
    test.set16(ending::unlock_count.at(some_ending), test.random(5));
    for (u32 i = 0; i < 4; i++) test.set16(ending::unlocks.at(some_ending, i), test.random(64));
    const auto text = [&] { return test.chance(40) ? (u32)ending::NO_OPTION : test.random(30); };
    test.set32(ending::unlock_count.at(some_ending), test.random(5) | text() << 16 | text() << 24);
    test.set32(ending::unlock_options.at(some_ending, 2), text() | test.random(40) << 8 | test.random(32) << 16 | test.random(32) << 24);
    set(test, ending::mission_count, some_ending, test.chance(50) ? 0 : test.random(4));
}

void won_or_lost(RoutineCase& test) {
    any_end(test);
    fill_ending(test, ENDING, test.chance(50) ? ending::WIN : ending::LOSE);
    test.argument(0, ENDING);
}

void winners_to_show(RoutineCase& test) {
    won_or_lost(test);
    const u32 count = test.random(7);
    for (u32 i = 0; i < 7; i++) test.set32(winner_place(WINNERS, 4 * i), test.random(TEAMS_BY_GAME));
    test.argument(1, WINNERS);
    test.argument(2, count);
}

void team_that_lost(RoutineCase& test) {
    won_or_lost(test);
    test.argument(1, test.random(TEAMS_BY_GAME));
}

void losers_to_show(RoutineCase& test) {
    won_or_lost(test);
    test.argument(1, test.random(64));
    if (test.chance(30)) set(test, setup::map, MATCH_SETUP, 4);
    if (test.chance(30)) set(test, game_list::used, team::members.at(team_at(1)), 1);
}

void units_to_gather(RoutineCase& test) {
    any_end(test);
    if (test.chance(20)) set(test, game_list::used, UNITS_IN_USE, 0);
    else if (test.chance(20)) set(test, game_list::used, UNITS_IN_USE, 1);
    const u32 places = mem_read32(mem_read32(LEVEL) + LEVEL_PLACES) + mem_read32(LEVEL);
    if (!mem_read32(places)) test.skip();
    test.set16(LAST_PLACE, test.random(mem_read32(places) ? mem_read32(places) : 1));
    for (const u32 one : buddies_in_battle()) {
        if (test.chance(20)) set(test, unit::state_flags, one, unit::state_flags(one) ^ unit::DYING);
        if (test.chance(70)) continue;
        set(test, unit::x, one, (u32)test.random_between(-16000, 16000));
        set(test, unit::z, one, (u32)test.random_between(-16000, 16000));
    }
}

// The level's own endings, made into bonus goals and spent ones
void endings_of_level(RoutineCase& test) {
    won_or_lost(test);
    u32 place = game_list::first(ENDING_LIST);
    for (u32 left = game_list::used(ENDING_LIST); left && place != game_list::END; left--) {
        const u32 other = mem_read32(ENDINGS) + place * ending::SIZE;
        const u32 next = game_list::next(ENDING_LIST, place);
        if (test.chance(60)) fill_ending(test, other, test.chance(50) ? ending::BONUS : ending::SPENT);
        place = next;
    }
}

void ending_reached(RoutineCase& test) {
    won_or_lost(test);
    if (test.chance(50)) set(test, ending::type, ENDING, ending::SPENT);
    test.argument(1, OPENED + 64);
    test.argument(2, OPENED);
}

void result_to_keep(RoutineCase& test) {
    any_end(test);
    any_counts(test, test.chance(50) ? 40 : 0x10000);
}

const RoutineTests tests(OURS_TEAMS, {
    {"team_make", ra(0x80078BB8u), ANSWERS, team_alone},
    {"team_make_all", ra(0x800A722Cu), NO_ANSWER, who_is_made},
    {"team_give_unit", ra(0x800E31FCu), NO_ANSWER, unit_and_team_number},
    {"team_begin", ra(0x80078A7Cu), NO_ANSWER, team_and_number},
    {"team_take_pad", ra(0x80078AF8u), NO_ANSWER, team_and_pad_number},
    {"team_set_pad", ra(0x80078B4Cu), NO_ANSWER, team_and_pad},
    {"team_add_points", ra(0x80078B84u), NO_ANSWER, team_and_points},
    {"team_set_free_build", ra(0x80079CC0u), NO_ANSWER, team_and_free_build},
    {"team_add_member", ra(0x80078D34u), ANSWERS, team_and_unit},
    {"team_remove_member", ra(0x80078D8Cu), ANSWERS, team_and_unit},
    {"team_add_enemy", ra(0x80078F20u), ANSWERS, team_and_enemy_to_add},
    {"team_remove_enemy", ra(0x80078F7Cu), ANSWERS, team_and_other_team},
    {"team_add_ally", ra(0x80079004u), ANSWERS, team_and_ally_to_add},
    {"team_first_member", ra(0x800790E4u), ANSWERS, team_alone},
    {"team_next_member", ra(0x8007910Cu), ANSWERS, team_and_unit},
    {"team_member_place", ra(0x800791FCu), ANSWERS, team_and_unit},
    {"team_has_unit", ra(0x80079B0Cu), ANSWERS, team_and_unit},
    {"team_unit_is_enemy", ra(0x80079874u), ANSWERS, team_and_unit},
    {"team_unit_is_ally", ra(0x800799C0u), ANSWERS, team_and_unit},
    {"team_has_vehicle", ra(0x80079B6Cu), ANSWERS, team_and_vehicle},
    {"team_vehicle_is_enemy", ra(0x8007990Cu), ANSWERS, team_and_vehicle},
    {"team_vehicle_is_ally", ra(0x80079A58u), ANSWERS, team_and_vehicle},
    {"team_has_base", ra(0x80079B9Cu), ANSWERS, team_and_base},
    {"team_base_is_enemy", ra(0x8007993Cu), ANSWERS, team_and_base},
    {"team_base_is_ally", ra(0x80079A88u), ANSWERS, team_and_base},
    {"team_member_of_computer", ra(0x80079D78u), ANSWERS, team_and_unit},
    {"team_member_of_player", ra(0x80079DECu), ANSWERS, team_and_unit},
    {"team_member_in_view", ra(0x80079E54u), ANSWERS, team_and_unit},
    {"team_member_bound_for", ra(0x80079EB8u), ANSWERS, team_and_place},
    {"team_first_of_its_group", ra(0x8007A74Cu), ANSWERS, team_and_its_group},
    {"team_place_level_units", ra(0x8006F5E4u), NO_ANSWER, units_of_level},
    {"team_add_first_unit", ra(0x80070970u), NO_ANSWER, first_unit_of_team},
    {"team_take_pads", ra(0x80071078u), NO_ANSWER, teams_without_pads},
    {"team_all_against_all", ra(0x800712A4u), NO_ANSWER, teams_and_lists},
    {"team_carry_out_order", ra(0x80071C8Cu), NO_ANSWER, order_of_script},
    {"team_fill", ra(0x80079F40u), NO_ANSWER, team_to_fill},
    {"team_count_death", ra(0x8007A8C4u), NO_ANSWER, death},
    {"team_count_wreck", ra(0x8007AA14u), NO_ANSWER, wreck},
    {"team_count_up", ra(0x8007AA5Cu), NO_ANSWER, thing_to_count},
    {"team_count_order", ra(0x8007AB04u), NO_ANSWER, order_to_count},
    {"team_give_awards", ra(0x8007AB94u), NO_ANSWER, counts_for_awards},
    {"team_counts_begin", ra(0x8007B2A0u), NO_ANSWER, counts_to_clear},
    {"team_views_leave", ra(0x800A0130u), NO_ANSWER, any_views_of_small_teams},
    {"team_views_step", ra(0x800A0454u), NO_ANSWER, any_views},
    {"team_look_at_bonus_goals", ra(0x800F0114u), NO_ANSWER, endings_of_level},
    {"team_gather_units", ra(0x800F02FCu), NO_ANSWER, units_to_gather},
    {"team_end_battle", ra(0x800F0BA4u), NO_ANSWER, won_or_lost},
    {"team_show_winners", ra(0x800F0F40u), NO_ANSWER, winners_to_show},
    {"team_show_lost", ra(0x800F1148u), NO_ANSWER, team_that_lost},
    {"team_play_end_music", ra(0x800F1460u), NO_ANSWER, losers_to_show},
    {"team_see_the_winner", ra(0x800F1524u), NO_ANSWER, losers_to_show},
    {"team_keep_progress", ra(0x800F1A50u), NO_ANSWER, endings_of_level},
    {"team_open", ra(0x800F1C48u), NO_ANSWER, ending_reached},
    {"team_keep_result", ra(0x800F2090u), NO_ANSWER, result_to_keep},
    {"team_no_player_left", ra(0x800F2280u), ANSWERS, won_or_lost},
    {"team_in_the_lead", ra(0x800A6C58u), ANSWERS, no_argument},
});

// ---------------------------------------------------------------- the battle family (battle_steps.cpp)

void order_to_draw(RoutineCase& test) {
    const u32 row = ra(0x800489B4u), count = 1 + test.random(8);   // the units' phrases, and one byte more
    for (u32 word = 0; word < 8; word += 4) test.set32(row + word, test.random(8) | test.random(8) << 8 | test.random(8) << 16 | test.random(8) << 24);
    test.argument(0, row);
    test.argument(1, count);
}

void someone_may_speak(RoutineCase& test) {
    const Lists lists = fill_all(test, team_at(0));
    if (test.chance(10)) test.set32(ra(0x801197F8u), 1);
    test.set16(ra(0x8004A65Cu), test.random(0x10000));   // the second it is, and that of the last word
    test.set16(ra(0x8004A668u), test.chance(80) ? 0 : test.random(0x10000));
    test.set16(ra(0x8004A660u), test.random(7));
    const bool known = !lists.members.empty() && test.chance(70);
    test.set16(ra(0x8004A63Cu), known ? unit_type::number(unit::type(test.pick(lists.members))) : test.random(60));
}

// What a step does each second falls on this one more often than not
void a_step(RoutineCase& test) {
    const u32 clock = ra(0x800C048Cu);
    test.set32(clock, mem_read32(clock) / 25 * 25 + (test.chance(60) ? 24 : test.random(25)));
    if (test.chance(10)) test.set32(ra(0x800C0460u), 1);
    if (test.chance(10)) set(test, setup::tutorial, MATCH_SETUP, 1);
    if (test.chance(60)) set(test, setup::battle_type, MATCH_SETUP, test.random(5));
    for (u32 i = 0; i < teams_in_battle(); i++)
        if (test.chance(30)) set(test, team::alive, team_at(i), 0);
}

void last_meeting(RoutineCase& test) {
    const u32 hero = team::units(team_at(0), 0);
    const std::vector<u32> buddies = buddies_in_battle();
    if (!hero || buddies.size() < 2) return test.skip();
    u32 met = test.pick(buddies);
    while (met == hero) met = test.pick(buddies);        // the one a mission is about is never of player 1's team
    test.argument(0, met);
}

const RoutineTests battle_tests(OURS_BATTLE, {
    {"battle_shuffle", ra(0x8004054Cu), NO_ANSWER, order_to_draw},
    {"battle_chatter", ra(0x800406ACu), NO_ANSWER, someone_may_speak},
    {"battle_step", ra(0x800A6A8Cu), NO_ANSWER, a_step},
    {"battle_last_meeting", ra(0x800722A4u), NO_ANSWER, last_meeting},
});

}  // namespace
