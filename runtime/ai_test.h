// ai_test.h - test harness: what the files with the cases of the AI's routines share (ai_test.cpp, ai_goals_test.cpp):
// what is in the battle at hand, and how a case changes a field of it.
#pragma once
#include "ai.h"
#include "routine_test.h"

namespace ai_test {

inline constexpr u32 UNITS_OF_GAME = ra(0x80110058u), UNITS_BY_GAME = 16;
inline constexpr u32 VEHICLES_IN_USE = ra(0x8011736Cu), VEHICLES = ra(0x80117EF4u);   // a list; -> the vehicles
inline constexpr u32 TEAMS = ra(0x800BAC58u), TEAMS_BY_GAME = 4;

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}

// ------------------------------------------------------------------ what is in the battle
inline bool in_its_team(u32 buddy) {
    bool found = false;
    ai::each_member(unit::team(buddy), [&](u32 member) {
        found = member == buddy;
        return !found;
    });
    return found;
}

// A unit that is gone keeps its type and its team for a while, but its mind is no longer one: its team has let it go
inline std::vector<u32> units_in_battle() {
    const u32 first = units_moved() ? units_at() : UNITS_OF_GAME;
    const u32 places = units_moved() ? units_places() : UNITS_BY_GAME;
    std::vector<u32> units;
    for (u32 i = 0; i < places; i++) {
        const u32 buddy = first + i * unit::SIZE;
        if (unit::type(buddy) && unit::team(buddy) && in_its_team(buddy)) units.push_back(buddy);
    }
    return units;
}

inline std::vector<u32> vehicles_in_battle() {
    std::vector<u32> vehicles;
    for (u32 i = game_list::first(VEHICLES_IN_USE); i != game_list::END; i = game_list::next(VEHICLES_IN_USE, i))
        vehicles.push_back(mem_read32(VEHICLES) + i * vehicle::SIZE);
    return vehicles;
}

// One that is gone for good is still in its place, with the table of no thing in particular, which can't even tell its kind
inline std::vector<u32> crates_in_battle() {
    const u32 KIND_IN_TABLE = 8 * thing::KIND + 4;
    std::vector<u32> crates;
    for (u32 i = 0; i < crates_most(); i++) {
        const u32 place = crates_at() + i * crate::SIZE;
        const bool there = crate::sides(place) != crate::NO_CRATE;
        if (there && mem_read32(thing::routines(place) + KIND_IN_TABLE)) crates.push_back(place);
    }
    return crates;
}

inline std::vector<u32> pads_in_battle() {
    std::vector<u32> pads;
    for (u32 i = 0; i < TEAMS_BY_GAME; i++)
        if (team::pad(TEAMS + i * team::SIZE)) pads.push_back(team::pad(TEAMS + i * team::SIZE));
    return pads;
}

// the routes of the level's units, those with points
inline std::vector<u32> routes_in_battle() {
    const u32 ROUTES = ra(0x800BC130u), ROUTE_COUNT = 10, ROUTE_SIZE = 20;
    std::vector<u32> routes;
    for (u32 i = 0; i < ROUTE_COUNT; i++)
        if (route::count(ROUTES + i * ROUTE_SIZE)) routes.push_back(ROUTES + i * ROUTE_SIZE);
    return routes;
}

// The scenery of one part of the map, or of the next that has any
inline std::vector<u32> some_scenery(RoutineCase& test) {
    const u32 ALL_SECTORS = ra(0x800B2A00u), SECTORS = 64, SECTOR_BYTES = 108;   // of a map of the usual size
    std::vector<u32> things;
    for (u32 i = 0, from = test.random(SECTORS); i < SECTORS && things.empty(); i++)
        for (u32 one = sector::first(ALL_SECTORS + (from + i) % SECTORS * SECTOR_BYTES, KIND_SCENERY); one; one = thing::next_in_sector(one))
            things.push_back(one);
    return things;
}

// what stands at the teams' bases
inline std::vector<u32> base_things_in_battle() {
    std::vector<u32> things;
    for (const u32 its_pad : pads_in_battle())
        if (pad::base_thing(its_pad)) things.push_back(pad::base_thing(its_pad));
    return things;
}

// one of these things, now and then none
inline u32 one_or_none(RoutineCase& test, const std::vector<u32>& things) {
    return things.empty() || test.chance(10) ? 0 : test.pick(things);
}

// From how far the computer attacks with it, and how near is too near
inline void any_distances_of_weapon(RoutineCase& test, u32 held) {
    const u32 kind = weapon::type(held), FARTHEST = 60000;
    set(test, weapon_type::reach, kind, test.chance(20) ? 0 : test.random(FARTHEST));
    set(test, weapon_type::lock_least, kind, test.random(FARTHEST));
}

// Its routines become those of a ghost, which the computer takes for another sort of thing
inline void make_ghost(RoutineCase& test, u32 buddy) {
    const u32 ROUTINES_OF_GHOST = ra(0x800527F4u);
    set(test, unit::routines, buddy, ROUTINES_OF_GHOST);
}

// The crate of some missions that goes away after a time, which is the black one too, as if there were one here
inline u32 any_special_crate(RoutineCase& test) {
    const u32 SPECIAL_IN_USE = ra(0x8011957Cu), SPECIAL_CRATES = ra(0x80119590u), LONGEST = 3000;
    test.set32(SPECIAL_IN_USE, 0);
    set(test, special_crate::flags, SPECIAL_CRATES, test.random(2) * special_crate::TIMED);
    set(test, special_crate::steps_left, SPECIAL_CRATES, test.random(LONGEST));
    return SPECIAL_CRATES;
}

// On a map larger than the game's own, two places farther apart along z than 16 bits can say
inline void at_the_two_ends(RoutineCase& test, u32 one, u32 other) {
    if (!MAP_BIG) return;
    const s32 SOME_SQUARES = 4096;
    const s32 end = test.chance(50) ? (s32)MAP_HZ : -(s32)MAP_HZ, inwards = end > 0 ? -1 : 1;
    set(test, position::z, one, (u32)(end + inwards * (s32)test.random(SOME_SQUARES)));
    set(test, position::z, other, (u32)(-end - inwards * (s32)test.random(SOME_SQUARES)));
}

// ai_goals_test.cpp
u32 any_goal(RoutineCase& test);                                // in a0, its unit in any state; 0 when there is none
std::vector<u32> things_in_battle();
u32 something_there(RoutineCase& test);                         // one of those, or some scenery
u32 any_place(RoutineCase& test, u32 of_goal, s32 around);      // near something of the battle: the point its mind keeps

// Some sorts of goals are behind a word with their address. That is made for any goal here, in the free end of its memory:
// where such a word is there already it is the same one.
inline u32 goal_behind_a_word(RoutineCase& test) {
    const u32 FREE_END = 40;
    const u32 one = any_goal(test);
    if (test.skipped()) return 0;
    test.set32(one + FREE_END, one);
    test.argument(0, one + FREE_END);
    return one;
}

} // namespace ai_test
