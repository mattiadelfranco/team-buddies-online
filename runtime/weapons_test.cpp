// weapons_test.cpp - test harness: the cases on which the routines of weapons_*.cpp are compared with the game's own
// (routine_test.h). They take the weapons that the units and the vehicles of the battle have, or make one up in the last
// place of the list, which a battle does not come to.
#include "region.h"
#include "routine_test.h"
#include "weapons.h"

namespace {

u32 made_up_weapon() { return mem_read32(ra(0x8011A520u)) + (guns_most() - 1) * weapon::SIZE; }

// one of those who walk in the battle, 0 when the ones tried are not there
u32 any_unit(RoutineCase& test) {
    constexpr u32 PLACES = 16, TRIES = 20;
    const u32 first = units_moved() ? units_at() : ra(0x80110058u);
    for (u32 i = 0; i < TRIES; i++) {
        const u32 one = first + test.random(PLACES) * unit::SIZE;
        if (unit::type(one) && unit::skeleton(one) && !(unit::state_flags(one) & unit::GONE)) return one;
    }
    return 0;
}

std::vector<u32> vehicles_on_map() {
    constexpr u32 SECTORS = 64, SECTOR_BYTES = 108;
    std::vector<u32> found;
    for (u32 i = 0; i < SECTORS; i++)
        for (u32 one = sector::first(ra(0x800B2A00u) + i * SECTOR_BYTES, KIND_VEHICLE); one; one = thing::next_in_sector(one))
            found.push_back(one);
    return found;
}

// a weapon that someone has: a unit's nearly always, for a battle may have no vehicle
u32 any_weapon(RoutineCase& test) {
    const std::vector<u32> vehicles = vehicles_on_map();
    if (!vehicles.empty() && test.chance(40)) {
        const u32 ride = test.pick(vehicles), second = vehicle::second_weapon(ride);
        const u32 its_weapon = second && test.chance(50) ? second : vehicle::weapon(ride);
        if (its_weapon) return its_weapon;
    }
    for (u32 tries = 0; tries < 20; tries++) {
        const u32 one = any_unit(test);
        if (one && unit::in_hand(one)) return unit::in_hand(one);
    }
    return 0;
}

// in: the weapon
u32 a_weapon_of_battle(RoutineCase& test) {
    const u32 one = any_weapon(test);
    if (!one) test.skip();
    test.argument(0, one);
    return one;
}
void a_weapon(RoutineCase& test) { a_weapon_of_battle(test); }

// what stands in a place before a weapon is made there: whatever the last one left
void any_place(RoutineCase& test) {
    const u32 record = made_up_weapon();
    for (u32 at = weapon::model.at(record); at < record + weapon::SIZE; at += 4) test.set32(at, test.random(65536));
    test.argument(0, record);
    test.argument(1, test.random(2));
}

// one the battle does not know of, so that nothing else points at it; with something drawn for it or without
void weapon_to_end(RoutineCase& test) {
    any_place(test);
    const u32 record = made_up_weapon(), other = any_weapon(test);
    test.set32(shot::thing.at(record), shot::UNKNOWN);   // all things begin alike
    test.set32(shot::square.at(record), 0);
    test.set16(weapon::place.at(record), test.random(guns_most()));
    test.set32(weapon::long_sound.at(record), 0);
    test.set32(weapon::model.at(record), other && test.chance(60) ? weapon::model(other) : 0);
    test.argument(1, test.random(4));
}

void weapon_and_owner(RoutineCase& test) {
    a_weapon_of_battle(test);
    test.argument(1, test.chance(70) ? any_unit(test) : 0);
}

// in: the weapon, the type, whether without ammunition
void weapon_that_becomes(RoutineCase& test) {
    const u32 one = a_weapon_of_battle(test), other = any_weapon(test);
    if (!one) return;
    const u32 type = weapon::type(other);
    if (test.chance(50)) test.set16(weapon::number.at(type), test.pick({37u, 40u, 86u, 87u, 85u, 82u}));
    if (test.chance(20)) test.set32(weapon::model.at(one), 0);
    test.set16(weapon_type::ammo.at(type), test.random(300));
    test.argument(1, test.chance(90) ? type : 0);
    test.argument(2, test.random(2));
}

// The parts of the model its barrels are looked for in get the names that matter, some of them
void weapon_with_parts(RoutineCase& test) {
    const u32 one = a_weapon_of_battle(test);
    if (!one) return;
    constexpr u32 FIRST_NAME = 0x800C7A08u, NAMES[] = {0, 8, 16, 24, 32, 40, 48, 56, 68}, NAME_BYTES = 12, MOST_NAMED = 4;
    const u32 owner = weapon::owner(one);
    if (test.chance(50)) test.set16(weapon::number.at(weapon::type(one)), test.pick({37u, 40u, 86u, 87u, 81u, 0u, 7u, 85u, 88u}));
    if (owner && test.chance(20)) test.set32(vehicle::number.at(owner), weapons::BOSS_VEHICLE);
    if (test.chance(5)) test.set32(weapon::model.at(one), 0);
    test.set16(weapon::barrel.at(one), test.random(4));
    for (const u32 drawn : {weapon::model(one), weapon::model(owner)}) {
        if (!drawn || !drawn_thing::mesh(drawn)) continue;
        const u32 its_mesh = model::mesh(drawn_thing::mesh(drawn)), parts = (u32)mesh::part_count(its_mesh);
        for (u32 i = 0; i < parts && i < MOST_NAMED; i++) {
            if (test.chance(30)) continue;
            const u32 name = ra(FIRST_NAME) + test.pick({NAMES[0], NAMES[1], NAMES[2], NAMES[3], NAMES[4], NAMES[5], NAMES[6], NAMES[7], NAMES[8]});
            const u32 at = mesh::parts(its_mesh) + (parts - 1 - i) * mesh_part::SIZE + mesh_part::NAME;
            for (u32 b = 0; b < NAME_BYTES; b += 2) test.set16(at + b, mem_read16(name + b));
            if (test.chance(30)) test.set16(at + 4, 0x5858);   // the first letters are right and the rest is not
        }
    }
}

void weapon_and_distance(RoutineCase& test) {
    const u32 one = a_weapon_of_battle(test);
    if (one) test.set32(weapon_type::lock_least.at(weapon::type(one)), test.random(600));
}

// in: the weapon, a unit or another thing
void weapon_that_holds(RoutineCase& test) {
    const u32 one = a_weapon_of_battle(test), first = any_unit(test), second = any_unit(test);
    if (!one || !first) return;
    const std::vector<u32> vehicles = vehicles_on_map();
    const u32 other = vehicles.empty() ? 0 : test.pick(vehicles);
    test.set32(weapon::held_unit.at(one), test.pick({0u, first, second}));
    test.set32(weapon::long_sound.at(one), 0);
    test.argument(1, test.pick({0u, first, first, second, other}));
}

void weapon_that_counts(RoutineCase& test) {
    const u32 one = a_weapon_of_battle(test);
    if (!one) return;
    if (test.chance(80)) test.set16(weapon::number.at(weapon::type(one)), weapons::ARMAGEDDON_BARREL);
    test.set16(weapon::countdown.at(one), test.chance(20) ? 0 : test.random(test.chance(50) ? 200 : 65536));
}

void nothing_to_prepare(RoutineCase&) {}

const RoutineTests tests(OURS_WEAPONS, {
    {"take_place", ra(0x80103084u), ANSWERS, nothing_to_prepare},
    {"take_place_too", ra(0x80105BE0u), ANSWERS, nothing_to_prepare},
    {"give_place_back", ra(0x8010319Cu), NO_ANSWER, a_weapon},
    {"give_place_back_too", ra(0x80105C00u), NO_ANSWER, a_weapon},
    {"make_unused", ra(0x801046ECu), ANSWERS, any_place},
    {"make", ra(0x8010474Cu), ANSWERS, any_place},
    {"end", ra(0x801047BCu), NO_ANSWER, weapon_to_end},
    {"leave_battle", ra(0x80105B84u), NO_ANSWER, a_weapon},
    {"set_owner", ra(0x80105C20u), NO_ANSWER, weapon_and_owner},
    {"number", ra(0x80105BA4u), ANSWERS, a_weapon},
    {"shot_speed", ra(0x80105C48u), ANSWERS, a_weapon},
    {"become", ra(0x80104A7Cu), ANSWERS, weapon_that_becomes},
    {"find_barrels", ra(0x80105DE4u), NO_ANSWER, weapon_with_parts},
    {"find_barrels_of_boss", ra(0x80105C88u), NO_ANSWER, weapon_with_parts},
    {"find_palms", ra(0x8010611Cu), NO_ANSWER, weapon_with_parts},
    {"safe_distance", ra(0x8010660Cu), ANSWERS, weapon_and_distance},
    {"forget", ra(0x8010663Cu), NO_ANSWER, weapon_that_holds},
    {"take_hold", ra(0x80106690u), NO_ANSWER, weapon_that_holds},
    {"seconds_left", ra(0x80106928u), ANSWERS, weapon_that_counts},
});

}
