// ai_test.h - test harness: what the files with the cases of the AI's routines share (ai_test.cpp, ai_goals_test.cpp):
// what is in the battle at hand, and how a case changes a field of it.
#pragma once
#include "ai.h"
#include "routine_test.h"

namespace ai_test {

inline constexpr u32 UNITS_OF_GAME = ra(0x80110058u), UNITS_BY_GAME = 16;
inline constexpr u32 VEHICLES_IN_USE = ra(0x8011736Cu), VEHICLES = ra(0x80117EF4u);   // a list; -> the vehicles
inline constexpr u32 TEAMS = ra(0x800BAC58u), TEAMS_BY_GAME = 4;

// What s3 holds while a mind carries out an order: an address, any one (TooNear, ai.h)
inline constexpr u32 NOT_IN_A_VOTE = 0x80000000u;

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
        vehicles.push_back(mem_read32(VEHICLES) + i * vehicle_size());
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

// One that sneaks can't be seen after a while, when it carries nothing
inline void hide(RoutineCase& test, u32 buddy) {
    const u32 LONG = 199;
    set(test, unit::effect_flags, buddy, unit::effect_flags(buddy) | unit::OUT_OF_SIGHT);
    set(test, unit::unseen_steps, buddy, LONG);
    set(test, unit::carries, buddy, 0);
}

// The crate of some missions that goes away after a time, which is the black one too, as if there were one here
inline u32 any_special_crate(RoutineCase& test) {
    const u32 SPECIAL_IN_USE = ra(0x8011957Cu), SPECIAL_CRATES = ra(0x80119590u), LONGEST = 3000;
    test.set32(SPECIAL_IN_USE, 0);
    set(test, special_crate::flags, SPECIAL_CRATES, test.random(2) * special_crate::TIMED);
    set(test, special_crate::steps_left, SPECIAL_CRATES, test.random(LONGEST));
    return SPECIAL_CRATES;
}

// A unit the team has to bring home, 0 none: ENG 8007A74C finds that among the groups of animals, which come after the teams
inline u32 any_treasure(RoutineCase& test, u32 of_team, const std::vector<u32>& units) {
    const u32 GROUP_COUNT = ra(0x800C04B8u), GROUPS_BY_GAME = 8, FIRST_PLACE = 0;
    if (team::number(of_team) >= TEAMS_BY_GAME) return 0;
    const u32 group = TEAMS + team::SIZE * (TEAMS_BY_GAME + team::number(of_team)), treasured = test.pick(units);
    const u32 its_members = team::members.at(group);
    if (!game_list::next_row(its_members)) return 0;
    test.set32(GROUP_COUNT, GROUPS_BY_GAME);
    set(test, game_list::first, its_members, FIRST_PLACE);
    test.set16(game_list::next_row(its_members) + 2 * FIRST_PLACE, game_list::END);
    test.set32(team::units.at(group, FIRST_PLACE), treasured);
    return treasured;
}

// On a map larger than the game's own, two places farther apart along z than 16 bits can say
inline void at_the_two_ends(RoutineCase& test, u32 one, u32 other) {
    if (!MAP_BIG) return;
    const s32 SOME_SQUARES = 4096;
    const s32 end = test.chance(50) ? (s32)MAP_HZ : -(s32)MAP_HZ, inwards = end > 0 ? -1 : 1;
    set(test, position::z, one, (u32)(end + inwards * (s32)test.random(SOME_SQUARES)));
    set(test, position::z, other, (u32)(-end - inwards * (s32)test.random(SOME_SQUARES)));
}

// ------------------------------------------------------------------ a mind with an order
inline void put_near(RoutineCase& test, u32 place, u32 other, s32 around) {
    set(test, position::x, place, (u32)(position::x(other) + test.random_between(-around, around)));
    set(test, position::y, place, (u32)(position::y(other) + test.random_between(-around, around)));
    set(test, position::z, place, (u32)(position::z(other) + test.random_between(-around, around)));
}

inline void now_and_then_flip(RoutineCase& test, const Field<u32>& field, u32 record, std::initializer_list<u32> bits) {
    u32 value = field(record);
    for (const u32 bit : bits)
        if (test.chance(20)) value ^= bit;
    set(test, field, record, value);
}

// How the unit moves, and what it has and is near
inline void any_unit(RoutineCase& test, u32 of_mind) {
    const s32 FASTEST = 3000;
    const u32 buddy = mind::unit(of_mind);
    const std::vector<u32> units = units_in_battle(), vehicles = vehicles_in_battle(), crates = crates_in_battle();
    const u32 its_vehicle = one_or_none(test, vehicles);
    set(test, unit::vehicle, buddy, test.chance(30) ? its_vehicle : 0);
    set(test, unit::carries, buddy, test.chance(30) ? one_or_none(test, crates) : 0);
    set(test, unit::grabbed, buddy, test.chance(20) ? one_or_none(test, units) : 0);
    set(test, unit::stands_on, buddy, test.chance(20) ? one_or_none(test, crates) : 0);
    set(test, unit::speed_x, buddy, (u32)test.random_between(-FASTEST, FASTEST));
    set(test, unit::speed_y, buddy, (u32)test.random_between(-FASTEST, FASTEST));
    set(test, unit::speed_z, buddy, (u32)test.random_between(-FASTEST, FASTEST));
    set(test, unit::pace, buddy, (u32)test.random_between(-20, 200));
    set(test, unit::walk_x, buddy, (u32)test.pick({-127, 0, 127}));
    set(test, unit::walk_z, buddy, (u32)test.pick({-127, 0, 127}));
    set(test, unit::ground, buddy, test.random(9));
    if (test.chance(50)) put_near(test, buddy + unit::LAST_PLACE, buddy + unit::POSITION, 60);
    now_and_then_flip(test, unit::body_flags, buddy, {unit::IN_AIR, unit::JUMPED});
    now_and_then_flip(test, unit::effect_flags, buddy, {unit::IN_AREA, unit::TELEPORTS});
    if (test.chance(5)) set(test, unit::effect_flags, buddy, unit::effect_flags(buddy) | unit::JUST_SENT);
    if (its_vehicle) set(test, vehicle::crates, its_vehicle, test.random(3));
}

// Everything the orders may be about, each now and then not there; the game's memory has it only when the case runs
struct Aims {
    u32 enemy, friend_unit, crate;
    bool all_there() const { return enemy && friend_unit && crate; }
};
inline Aims any_aims(RoutineCase& test, u32 of_mind) {
    const std::vector<u32> units = units_in_battle(), vehicles = vehicles_in_battle(), crates = crates_in_battle();
    const Aims aims = {one_or_none(test, units), one_or_none(test, units), one_or_none(test, crates)};
    set(test, mind::enemy, of_mind, aims.enemy);
    set(test, mind::friend_unit, of_mind, aims.friend_unit);
    set(test, mind::vehicle, of_mind, one_or_none(test, vehicles));
    set(test, mind::crate, of_mind, aims.crate);
    set(test, mind::other_crate, of_mind, one_or_none(test, crates));
    const u32 SQUARES_OF_PAD = 9, NO_SQUARE = ~0u;
    set(test, mind::pad_square, of_mind, test.chance(20) ? NO_SQUARE : test.random(SQUARES_OF_PAD));
    set(test, mind::pad_place, of_mind, test.random(pad::SQUARES));
    return aims;
}

inline void set_number(RoutineCase& test, u32 one, const std::vector<u32>& numbers) {
    if (!goal::order_row(one)) return test.skip();
    set(test, order_row::number, goal::order_row(one), test.pick(numbers));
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
