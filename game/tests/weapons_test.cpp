// weapons_test.cpp - test harness: the cases on which the routines of weapons_*.cpp are compared with the game's own
// (routine_test.h). They take the weapons that the units and the vehicles of the battle have, or make one up in the last
// place of the list, which a battle does not come to.
#include "game/battle/weapons/weapon_routines.h"
#include "ai_test.h"
#include "game/recompiled/region.h"
#include "routine_test.h"
#include "game/battle/weapons/weapons.h"
#include <algorithm>

namespace {

u32 made_up_weapon() { return mem_read32(ra(0x8011A520u)) + (guns_most() - 1) * weapon::SIZE; }

// one of those who walk in the battle, 0 when there is none
u32 any_unit(RoutineCase& test) {
    const std::vector<u32> units = ai_test::units_in_battle();
    return units.empty() ? 0 : test.pick(units);
}

bool is_vehicle(u32 one) {
    const std::vector<u32> vehicles = ai_test::vehicles_in_battle();
    return std::find(vehicles.begin(), vehicles.end(), one) != vehicles.end();
}

// a weapon that someone has: a unit's nearly always, for a battle may have no vehicle
u32 any_weapon(RoutineCase& test) {
    const std::vector<u32> vehicles = ai_test::vehicles_in_battle();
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
    const u32 walker = any_unit(test);   // what is drawn for a unit has a figure that moves
    test.set32(weapon::model.at(record), test.pick({0u, other ? weapon::model(other) : 0, walker ? weapon::model(walker) : 0}));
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
    test.set16(weapon_type::ammunition.at(type), test.random(300));
    test.argument(1, test.chance(90) ? type : 0);
    test.argument(2, test.random(2));
}

// The parts of the model its barrels are looked for in get the names that matter, some of them
void weapon_with_parts(RoutineCase& test) {
    const u32 one = a_weapon_of_battle(test);
    if (!one) return;
    const u32 FIRST_NAME = ra(0x800C7A08u);
    constexpr u32 NAMES[] = {0, 8, 16, 24, 32, 40, 48, 56, 68}, NAME_BYTES = 12, MOST_NAMED = 4;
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
            const u32 name = FIRST_NAME + test.pick({NAMES[0], NAMES[1], NAMES[2], NAMES[3], NAMES[4], NAMES[5], NAMES[6], NAMES[7], NAMES[8]});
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
    const std::vector<u32> vehicles = ai_test::vehicles_in_battle();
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

// It goes on with a sound or not. The sound's record is made up, in the place no weapon has
void any_long_sound(RoutineCase& test, u32 one) {
    constexpr u32 CHANNEL = 5;
    const u32 sound = made_up_weapon();
    test.set16(sound, CHANNEL);
    test.set16(played_sound::loudness.at(sound), test.random(300));
    test.set32(weapon::long_sound.at(one), test.chance(60) ? sound : 0);
    test.set32(weapon::sound_ends.at(one), test.random(2));
}

// ---- aim
void turn_by_chance(RoutineCase& test, const Fields<s16>& matrix, u32 record) {
    for (u32 i = 0; i < 9; i++) test.set16(matrix.at(record, i), (u32)test.random_between(-4096, 4096));
}

void weapon_that_aims(RoutineCase& test) {
    const u32 one = a_weapon_of_battle(test);
    if (!one) return;
    const u32 owner = weapon::owner(one);
    if (test.chance(3)) test.set32(weapon::owner.at(one), 0);
    test.set16(weapon::barrel.at(one), test.random(std::max<u32>(weapon::barrel_count(one), 1)));
    if (!owner) return;
    for (const Fields<s16>& matrix : {unit::aim_tilt, unit::body_turn, unit::turned}) turn_by_chance(test, matrix, owner);
    if (!is_vehicle(owner)) return;
    for (u32 i = 0; i < 3; i++) test.set16(vehicle::mount.at(owner, i), test.random(65536));
    test.set32(vehicle_type::weapon_turns.at(vehicle::type(owner)), test.random(2));
    test.set32(vehicle_type::second_weapon_turns.at(vehicle::type(owner)), test.random(2));
    test.set32(vehicle::second_weapon.at(owner), test.pick({0u, one}));
    if (test.chance(30)) test.set32(vehicle::weapon.at(owner), 0);
}

// in: the weapon; what it holds is near its muzzle or not
void weapon_that_pulls(RoutineCase& test) {
    const u32 one = a_weapon_of_battle(test), held = any_unit(test);
    if (!one || !held) return;
    if (test.chance(50)) test.set16(weapon::number.at(weapon::type(one)), weapons::BOSS_WEAPON);
    if (weapon::owner(one)) turn_by_chance(test, unit::turned, weapon::owner(one));
    any_long_sound(test, one);
    test.set32(weapon::held_unit.at(one), test.chance(85) ? held : 0);
    test.set32(weapon::held_since.at(one), mem_read32(weapons::BATTLE_CLOCK) - test.random(100));
    const s32 away = test.chance(50) ? 200 : 3000;
    for (u32 i = 0; i < 3; i++)
        test.set16(weapon::muzzle.at(one, i), (u32)((s16)mem_read16(held + unit::POSITION + 2 * i) + test.random_between(-away, away)));
}

// ---- its step and its shots: the weapon, who has it and its type as they may be in any battle
constexpr u32 SOME_WEAPONS[] = {2, 5, 11, 11, 7, 51, 76, 81};

void any_type(RoutineCase& test, u32 type) {
    if (test.chance(60)) test.set16(weapon::number.at(type), SOME_WEAPONS[test.random((u32)std::size(SOME_WEAPONS))]);
    const u32 burst = 1 + test.random(3);
    test.set16(weapon_type::burst.at(type), burst);
    test.set16(weapon_type::between_bursts.at(type), test.random(20));
    test.set16(weapon_type::between_shots.at(type), test.random(4));
    test.set16(weapon_type::ammo_a_shot.at(type), test.random(4));
    test.set16(weapon_type::shots_at_once.at(type), test.chance(5) ? 0 : 1 + test.random(3));
    test.set16(weapon_type::spread.at(type), test.random(1000));
    test.set16(weapon_type::recoil.at(type), test.random(512));
    test.set16(weapon_type::flags.at(type), test.random(64));
    test.set32(weapon_type::tilt.at(type), test.random(900));
    test.set16(weapon_type::shot_speed.at(type), test.random(600));
}

void any_owner(RoutineCase& test, u32 owner, u32 type) {
    test.set16(unit::ammo.at(owner), test.chance(30) ? test.random(4) : 100);
    if (test.chance(20)) test.set32(unit::body_flags.at(owner), unit::body_flags(owner) ^ unit::IN_ICE);
    if (is_vehicle(owner)) {
        if (test.chance(20)) test.set32(vehicle::number.at(owner), 79);
        if (test.chance(20)) test.set32(vehicle::species.at(owner), 11);
        if (test.chance(50)) test.set32(vehicle::gunner.at(owner), any_unit(test));
        return;
    }
    test.set16(unit::powerup.at(owner), test.pick({0xFFFFu, 65u, 79u, 64u}));
    test.set32(unit::carries.at(owner), test.chance(10) ? 1 : 0);
    test.set16(unit::frame.at(owner, unit::UPPER), (u32)(weapon_type::shot_frame(type) + test.random_between(-1, 1)));
    if (test.chance(20)) test.set32(unit::busy_next.at(owner, unit::UPPER), activity::SHOOT);
    if (test.chance(10)) test.set32(unit::clip.at(owner, unit::UPPER), 0);
    const u32 other = any_unit(test);
    test.set32(unit::target.at(owner), other != owner && test.chance(70) ? other : 0);
    if (other && other != owner)
        for (const u32 side : {0u, 1u, 2u})
            test.set16(other + unit::POSITION + 2 * side,
                       (u32)((s16)mem_read16(owner + unit::POSITION + 2 * side) + test.random_between(-4000, 4000)));
    const std::vector<u32> vehicles = ai_test::vehicles_in_battle();
    if (!vehicles.empty() && test.chance(10)) test.set32(unit::vehicle.at(owner), test.pick(vehicles));
    turn_by_chance(test, unit::turned, owner);
}

// in: the weapon
void weapon_that_shoots(RoutineCase& test) {
    const u32 one = a_weapon_of_battle(test);
    if (!one) return;
    const u32 type = weapon::type(one), owner = weapon::owner(one);
    any_type(test, type);
    if (owner) any_owner(test, owner, type);
    if (test.chance(4)) test.set32(ra(0x80117364u), 1);           // the match is over
    if (test.chance(4)) test.set16(weapon::muzzle.at(one, 0), 32000);   // off the map
    const u32 burst = weapon_type::burst(type);
    test.set16(weapon::countdown.at(one), test.chance(60) ? 0 : test.random(3));
    test.set16(weapon::pause.at(one), test.chance(60) ? 0 : test.random(3));
    test.set16(weapon::waits.at(one), test.chance(80) ? 0 : 1);
    test.set16(weapon::shots_of_burst.at(one), test.random(burst + 2));
    test.set32(weapon::fires.at(one), test.random(2));
    any_long_sound(test, one);
    test.set32(weapon::held_unit.at(one), 0);
}

void nothing_to_prepare(RoutineCase&) {}

const RoutineTests tests("weapons", {
    {"take_place", ra(0x80103084u), weapons::take_place, ANSWERS, nothing_to_prepare},
    {"take_place_too", ra(0x80105BE0u), weapons::take_place, ANSWERS, nothing_to_prepare},
    {"give_place_back", ra(0x8010319Cu), weapons::give_place_back, NO_ANSWER, a_weapon},
    {"give_place_back_too", ra(0x80105C00u), weapons::give_place_back, NO_ANSWER, a_weapon},
    {"make_unused", ra(0x801046ECu), weapons::make_unused, ANSWERS, any_place},
    {"make", ra(0x8010474Cu), weapons::make, ANSWERS, any_place},
    {"end", ra(0x801047BCu), weapons::end, NO_ANSWER, weapon_to_end},
    {"leave_battle", ra(0x80105B84u), weapons::leave_battle, NO_ANSWER, a_weapon},
    {"set_owner", ra(0x80105C20u), weapons::set_owner, NO_ANSWER, weapon_and_owner},
    {"number", ra(0x80105BA4u), weapons::number, ANSWERS, a_weapon},
    {"shot_speed", ra(0x80105C48u), weapons::shot_speed, ANSWERS, a_weapon},
    {"tell_kind", ra(0x80105C78u), weapons::tell_kind, ANSWERS, a_weapon},
    {"become", ra(0x80104A7Cu), weapons::become, ANSWERS, weapon_that_becomes},
    {"find_barrels", ra(0x80105DE4u), weapons::find_barrels, NO_ANSWER, weapon_with_parts},
    {"find_barrels_of_boss", ra(0x80105C88u), weapons::find_barrels_of_boss, NO_ANSWER, weapon_with_parts},
    {"find_palms", ra(0x8010611Cu), weapons::find_palms, NO_ANSWER, weapon_with_parts},
    {"safe_distance", ra(0x8010660Cu), weapons::safe_distance, ANSWERS, weapon_and_distance},
    {"forget", ra(0x8010663Cu), weapons::forget, NO_ANSWER, weapon_that_holds},
    {"take_hold", ra(0x80106690u), weapons::take_hold, NO_ANSWER, weapon_that_holds},
    {"seconds_left", ra(0x80106928u), weapons::seconds_left, ANSWERS, weapon_that_counts},
    {"place_muzzle", ra(0x80106218u), weapons::place_muzzle, NO_ANSWER, weapon_that_aims},
    {"pull_in", ra(0x80106758u), weapons::pull_in, NO_ANSWER, weapon_that_pulls},
    {"show_sucked_in", ra(0x80106984u), weapons::show_sucked_in, NO_ANSWER, weapon_that_aims},
    {"show_ready", ra(0x80106B44u), weapons::show_ready, NO_ANSWER, weapon_that_aims},
    {"step_all", ra(0x801030CCu), weapons::step_all, NO_ANSWER, weapon_that_shoots},
    {"step", ra(0x80105518u), weapons::step, ANSWERS, weapon_that_shoots},
    {"fire", ra(0x80104C8Cu), weapons::fire, ANSWERS, weapon_that_shoots},
    {"may_fire", ra(0x80105A04u), weapons::may_fire, ANSWERS, weapon_that_shoots},
});

}
