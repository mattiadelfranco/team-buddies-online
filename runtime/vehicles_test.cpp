// vehicles_test.cpp - test harness: the cases on which the routines of vehicles_*.cpp are compared with the game's own
// (routine_test.h). They take the vehicles and turrets of the battle, or make one in the last place of the list, which a
// battle does not come to.
#include "ai_test.h"
#include "region.h"
#include "routine_test.h"
#include "vehicles.h"
#include <algorithm>

namespace {
using ai_test::set;

u32 last_place() { return vehicles_ours::record_of(vehicles_most() - 1); }

u32 any_vehicle(RoutineCase& test) {
    const std::vector<u32> all = ai_test::vehicles_in_battle();
    if (all.empty()) {
        test.skip();
        return 0;
    }
    return test.pick(all);
}
u32 any_unit(RoutineCase& test) {
    const std::vector<u32> units = ai_test::units_in_battle();
    return units.empty() ? 0 : test.pick(units);
}
u32 any_crate(RoutineCase& test) {
    const std::vector<u32> crates = ai_test::crates_in_battle();
    return crates.empty() ? 0 : test.pick(crates);
}

// in: the vehicle
u32 a_vehicle_of_battle(RoutineCase& test) {
    const u32 one = any_vehicle(test);
    test.argument(0, one);
    return one;
}
void a_vehicle(RoutineCase& test) { a_vehicle_of_battle(test); }

// a place somewhere on the map, written where nothing of the battle is
u32 somewhere(RoutineCase& test) {
    const u32 at = last_place() + vehicle::SIZE - 8;
    test.set16(at, (u32)test.random_between(-(s32)MAP_HX, (s32)MAP_HX - 1));
    test.set16(at + 2, (u32)test.random_between(-2000, 500));
    test.set16(at + 4, (u32)test.random_between(-(s32)MAP_HZ, (s32)MAP_HZ - 1));
    test.set16(at + 6, 0);
    return at;
}

// A number with something of its own gets the type of a vehicle that the battle has
u32 any_number(RoutineCase& test) {
    const u32 TYPES = ra(0x8011A3C0u);
    const u32 like = any_vehicle(test);
    if (!like) return 0;
    if (test.chance(40)) return vehicle::number(like);
    const u32 number = test.pick({13u, 14u, 16u, 22u});
    test.set32(TYPES + 4 * number, vehicle::type(like));
    return number;
}
void any_weapons_of_type(RoutineCase& test, u32 type) {
    const std::vector<u32> units = ai_test::units_in_battle();
    std::vector<u32> known;                            // the weapons whose types this battle has
    for (const u32 one : units)
        if (unit::in_hand(one)) known.push_back(weapon::number(weapon::type(unit::in_hand(one))));
    const u32 own = (u16)vehicle_type::weapon(type);
    if (own < 0x8000) known.push_back(own);
    const auto some = [&] { return known.empty() || test.chance(30) ? 0xFFFFu : test.pick(known); };
    set(test, vehicle_type::weapon, type, some());
    set(test, vehicle_type::second_weapon, type, some());
}
void no_room_for_weapons(RoutineCase& test) {
    const u32 WEAPONS = ra(0x801198D8u);
    test.set32(game_list::used.at(WEAPONS), game_list::places(WEAPONS));
}

// ---- how a vehicle begins
void vehicle_to_make(RoutineCase& test) {
    const u32 number = any_number(test);
    if (!number) return;
    const u32 type = mem_read32(ra(0x8011A3C0u) + 4 * number), like = any_vehicle(test);
    for (u32 at = last_place() + vehicle::POSITION; at < last_place() + 600; at += 4) test.set32(at, test.random(65536));
    any_weapons_of_type(test, number == vehicle::number(like) ? vehicle::type(like) : type ? type : vehicle::type(like));
    if (test.chance(30)) set(test, vehicle_type::engine_sound, vehicle::type(like), 0xFFFF);
    if (test.chance(10)) no_room_for_weapons(test);
    test.argument(0, last_place());
    test.argument(1, number);
    test.argument(2, somewhere(test));
}
void vehicle_to_create(RoutineCase& test) {
    const u32 like = any_vehicle(test);
    if (!like) return;
    if (test.chance(50)) set(test, vehicle_type::species, vehicle::type(like), 1 + test.random(13));
    test.argument(0, test.chance(80) ? vehicle::number(like) : test.random(84));
    test.argument(1, somewhere(test));
}
void any_count(RoutineCase& test) {
    if (test.chance(30)) test.set32(game_list::used.at(vehicles_ours::LIST), vehicles_most() - test.random(2));
}

// ---- how it ends
void vehicle_to_end(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test);
    if (!one) return;
    test.argument(1, test.random(4));
    if (test.chance(20)) set(test, vehicle::model, one, 0);
    if (test.chance(30)) set(test, vehicle::engine_sound, one, 0);
    const u32 walker = any_unit(test);
    if (test.chance(30)) set(test, vehicle::number, one, test.pick({vehicles_ours::BOMBER, vehicles_ours::BOSS}));
    if (walker && test.chance(30)) test.set32(vehicles_ours::BOSS_WEAPON_AT, unit::in_hand(walker));
    if (walker && test.chance(20)) {
        set(test, vehicle::second_weapon, one, unit::in_hand(walker));
        if (vehicle::model(one)) set(test, drawn_thing::figure, vehicle::model(one), drawn_thing::figure(unit::skeleton(walker)));
    }
    if (vehicle::engine_sound(one) && test.chance(20)) set(test, vehicle::turning_sound, one, vehicle::engine_sound(one));
}
// some of its seats taken
void any_riders(RoutineCase& test, u32 one) {
    for (u32 seat = 0; seat < vehicle::MOST_SEATS; seat++) {
        const u32 rider = any_unit(test);
        if (rider && test.chance(40)) test.set32(vehicle::seats.at(one, seat), rider);
    }
    if (test.chance(50)) set(test, vehicle_type::seats, vehicle::type(one), test.random(10));
}
void vehicle_and_unit(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test), who = any_unit(test);
    if (!one) return;
    any_riders(test, one);
    if (test.chance(50)) set(test, vehicle::driver, one, who);
    if (test.chance(50)) set(test, vehicle::gunner, one, who);
    if (test.chance(30)) test.set32(unit::touched.at(one), who);
    test.argument(1, test.chance(90) ? who : any_crate(test));
}

// ---- what the game asks
void place_and_vehicle(RoutineCase& test) {
    const u32 one = any_vehicle(test);
    for (const u32 other : ai_test::vehicles_in_battle()) {
        test.set16(thing::x.at(other), (u32)test.random_between(-(s32)MAP_HX, (s32)MAP_HX - 1));
        test.set16(thing::z.at(other), (u32)test.random_between(-(s32)MAP_HZ, (s32)MAP_HZ - 1));
        if (test.chance(20)) set(test, vehicle::riders, other, 1);
        if (test.chance(50)) set(test, vehicle::species, other, 1 + test.random(12));
        if (test.chance(30)) set(test, vehicle::word_564, other, 1);
    }
    test.argument(0, somewhere(test));
    test.argument(1, test.chance(50) ? one : 0);
}
void place_and_species(RoutineCase& test) {
    place_and_vehicle(test);
    test.argument(1, test.chance(50) ? 0x1FFE : test.random(0x2000));
    test.argument(2, test.chance(50) ? any_vehicle(test) : 0);
    test.argument(3, test.random(2));
}
void a_number(RoutineCase& test) {
    const u32 one = any_vehicle(test);
    test.argument(0, one && test.chance(50) ? vehicle::number(one) : test.random(84));
}
void vehicle_and_crate(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test);
    if (!one) return;
    const u32 crates = test.random(6);
    set(test, vehicle::crates, one, crates);
    for (u32 i = 0; i < crates; i++) test.set32(vehicle::crate_at.at(one, i), any_crate(test));
    test.argument(1, any_crate(test));
}
void vehicle_with_seats(RoutineCase& test) {
    if (const u32 one = a_vehicle_of_battle(test)) any_riders(test, one);
}
void vehicle_and_who_looks(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test), who = any_unit(test);
    if (!one || !who) return;
    if (test.chance(20)) set(test, unit::vehicle, who, one);
    if (test.chance(50)) set(test, vehicle::driver, one, any_unit(test));
    if (test.chance(30)) set(test, vehicle::crates, one, 1);
    if (test.chance(80)) set(test, vehicle::effect_flags, one, unit::OUT_OF_SIGHT);
    set(test, vehicle::unseen_steps, one, test.random(200));
    test.argument(1, test.chance(90) ? who : 0);
    test.argument(2, test.random(2));
}

const RoutineTests tests(OURS_VEHICLES, {
    {"create", ra(0x800F23F4u), ANSWERS, vehicle_to_create},
    {"take_place", ra(0x800F2768u), ANSWERS, any_count},
    {"make", ra(0x800F2B34u), ANSWERS, vehicle_to_make},
    {"give_place_back", ra(0x800F2740u), NO_ANSWER, a_vehicle},
    {"end", ra(0x800F2F80u), NO_ANSWER, vehicle_to_end},
    {"leave_battle", ra(0x800F31A8u), NO_ANSWER, a_vehicle},
    {"forget", ra(0x800F30F8u), NO_ANSWER, vehicle_and_unit},
    {"step_all", ra(0x800F25ECu), NO_ANSWER, any_count},
    {"nearest", ra(0x800F27D0u), ANSWERS, place_and_vehicle},
    {"nearest_of_species", ra(0x800F28A8u), ANSWERS, place_and_species},
    {"is_there_one", ra(0x800F29ECu), ANSWERS, a_number},
    {"which_seat", ra(0x800F3170u), ANSWERS, vehicle_and_unit},
    {"which_crate", ra(0x800F57C4u), ANSWERS, vehicle_and_crate},
    {"taken_seats", ra(0x800F5A38u), ANSWERS, vehicle_with_seats},
    {"empty_seats", ra(0x800F5B70u), ANSWERS, vehicle_with_seats},
    {"hidden_from", ra(0x800F5A84u), ANSWERS, vehicle_and_who_looks},
    {"friction", ra(0x800F5B5Cu), ANSWERS, a_vehicle},
});

}
