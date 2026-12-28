// teams_test.cpp - test harness: the cases on which the routines of team_*.cpp are compared with the game's own
// (routine_test.h). Each takes a team of the battle and gives it members, enemies and allies drawn at random.
#include "routine_test.h"
#include "teams.h"
#include <algorithm>

namespace {

constexpr u32 PAD_COUNT = 4, BUDDIES_BY_GAME = 16, TEAMS_BY_GAME = 4;
const u32 PADS = ra(0x801166A0u), BUDDIES = ra(0x80110058u);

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

void team_and_pad_number(RoutineCase& test) {
    test.argument(0, any_team(test));
    test.argument(1, test.random(PAD_COUNT));
}

void team_and_pad(RoutineCase& test) {
    test.argument(0, any_team(test));
    test.argument(1, test.chance(20) ? 0 : PADS + test.random(PAD_COUNT) * pad::SIZE);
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
        const u32 its_pad = PADS + (i % PAD_COUNT) * pad::SIZE;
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

const RoutineTests tests(OURS_TEAMS, {
    {"team_make", ra(0x80078BB8u), ANSWERS, team_alone},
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
    {"team_in_the_lead", ra(0x800A6C58u), ANSWERS, no_argument},
});

}  // namespace
