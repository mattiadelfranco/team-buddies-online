// types_test.cpp - test harness: the cases on which the routines of types_*.cpp are compared with the game's own
// (routine_test.h). They run as a battle is loaded and what they read is gone by the time a case is tried: a case makes up
// the files of the disc, and the toys, the types and the placed vehicles, in the memory of the vehicles, which none of these
// routines looks at.
#include "game/battle/models/type_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "routine_test.h"
#include "game/battle/models/types.h"
#include <cstring>

namespace {

const u32 MATCH_SETUP = ra(0x8004B394u), TOYS_OF_BATTLE = ra(0x80117E94u), VEHICLE_RECORDS_AT = ra(0x80117EF4u);
const u32 PLACED_VEHICLES = ra(0x800BB408u), PLACED_VEHICLES_AT = ra(0x800BB410u), UNIT_TYPES = ra(0x80119B00u);
constexpr u32 GAME_TOYS = 18, UNIT_TYPE_COUNT = 62;

// Memory to make things up in, taken piece by piece
class MadeUp {
public:
    MadeUp() : next_(mem_read32(VEHICLE_RECORDS_AT)) {}
    u32 take(u32 bytes) {
        const u32 here = next_;
        next_ += (bytes + 3) & ~3u;
        return here;
    }

private:
    u32 next_;
};

u32 any_number(RoutineCase& test) {
    if (test.chance(15)) return test.random(2);
    return test.chance(20) ? test.random(600000) : test.random(5000);
}

void fill_row(RoutineCase& test, u32 row, u32 bytes) {
    for (u32 at = row; at < row + bytes; at += 4) test.set32(at, any_number(test));
}
void vehicle_file_row(RoutineCase& test, u32 row) {
    constexpr u32 LEAST_GAIN = 64, MOST_SPECIES = 12;
    fill_row(test, row, vehicle_row::SIZE);
    test.set32(vehicle_row::species.at(row), test.random(MOST_SPECIES + 2));
    test.set32(vehicle_row::acceleration.at(row), LEAST_GAIN + test.random(300000));   // a plane's speed is divided by it
    test.set32(vehicle_row::braking.at(row), (u32)-(s32)test.random(300000));
}
void shot_file_row(RoutineCase& test, u32 row) {
    fill_row(test, row, shot_row::SIZE);
    if (test.chance(40)) test.set32(shot_row::fuse.at(row), (u32)-30);
    if (test.chance(30)) test.set32(shot_row::temperature.at(row), (u32)test.random_between(-300, 300));
    test.set16(shot_row::child.at(row), test.chance(70) ? ~0u : test.random(types::SHOTS));
    test.set16(shot_row::children.at(row), test.random(9));
}

// ---------------------------------------------------------------- a type from its row
void any_vehicle_row(RoutineCase& test) {
    MadeUp memory;
    const u32 number = test.chance(50) ? test.random(VEHICLES_DISC) : test.pick({1u, 6u, 8u, 10u, 12u, 13u, 14u, 22u, 29u, 60u, 73u, 74u, 76u, 80u});
    const u32 row = memory.take(vehicle_row::SIZE);
    vehicle_file_row(test, row);
    test.set32(types::VEHICLE_TABLE + 4 * number, memory.take(vehicle_type::SIZE));
    test.argument(0, number);
    test.argument(1, row);
}

void any_weapon_row(RoutineCase& test) {
    MadeUp memory;
    const u32 number = test.random(types::WEAPONS), row = memory.take(weapon_row::SIZE);
    fill_row(test, row, weapon_row::SIZE);
    test.set32(types::WEAPON_TABLE + 4 * number, memory.take(weapon_type::SIZE));
    test.argument(0, number);
    test.argument(1, row);
}

void any_shot_row(RoutineCase& test) {
    MadeUp memory;
    const u32 number = test.random(types::SHOTS), row = memory.take(shot_row::SIZE), kind = memory.take(4);
    shot_file_row(test, row);
    test.set32(kind, 1 + test.random(7));
    test.set32(types::SHOT_TABLE + 4 * number, memory.take(shot_type::SIZE));
    test.argument(0, number);
    test.argument(1, row);
    test.argument(2, kind);
}

// ---------------------------------------------------------------- what a battle needs
// So few that the game's lists on its stack have room for them all: with more, the port keeps those in memory of its own.
// -> the units that they give
std::vector<u32> any_toys(RoutineCase& test, MadeUp& memory) {
    constexpr u32 MOST_VEHICLES = 5, MOST_WEAPONS = 9;
    u32 vehicles = 0, weapons = 0;
    std::vector<u32> units;
    for (u32 place = 0; place < GAME_TOYS; place++) {
        const u32 one = memory.take(toy::SIZE), kind = test.random(toy::BUDDY + 1);
        u32 number = toy::FIRST_POWERUP;
        if (kind == toy::VEHICLE) number = test.random(VEHICLES_DISC);
        if (kind == toy::WEAPON) number = test.random(types::WEAPONS);
        if (kind == toy::BUDDY) number = test.random(UNIT_TYPE_COUNT);
        const bool too_many = (kind == toy::VEHICLE && ++vehicles > MOST_VEHICLES) || (kind == toy::WEAPON && ++weapons > MOST_WEAPONS);
        test.set32(toy::kind.at(one), kind);
        test.set32(toy::number.at(one), number);
        const bool in_battle = !too_many && !test.chance(20);
        test.set32(TOYS_OF_BATTLE + 4 * place, in_battle ? one : 0);
        if (in_battle && kind == toy::BUDDY) units.push_back(number);
    }
    constexpr u32 MOST_PLACED = 3;
    const u32 placed = memory.take(MOST_PLACED * placed_vehicle_row::SIZE);
    for (u32 i = 0; i < MOST_PLACED; i++) test.set16(placed_vehicle_row::number.at(placed + i * placed_vehicle_row::SIZE), test.random(VEHICLES_DISC));
    test.set32(PLACED_VEHICLES_AT, placed);
    test.set16(PLACED_VEHICLES, test.random(MOST_PLACED + 1));
    test.set16(setup::battle_type.at(MATCH_SETUP), test.random(setup::BOMB_BALL + 1));
    return units;
}

// A file of rows: how many there are, then the rows
template <class Fill> u32 file_of(RoutineCase& test, MadeUp& memory, u32 rows, u32 row_bytes, Fill fill) {
    const u32 file = memory.take(4 + rows * row_bytes);
    test.set32(file, rows);
    for (u32 i = 0; i < rows; i++) fill(test, file + 4 + i * row_bytes);
    return file;
}

void vehicles_to_list(RoutineCase& test) {
    MadeUp memory;
    any_toys(test, memory);
    test.argument(0, file_of(test, memory, VEHICLES_DISC, vehicle_row::SIZE, vehicle_file_row));
}

void weapons_to_list(RoutineCase& test) {
    MadeUp memory;
    const std::vector<u32> units = any_toys(test, memory);
    constexpr u32 KINDS = 6;                       // each vehicle is of one of these made up types
    u32 types_of_vehicles[KINDS], types_of_units[KINDS];
    const auto any_gun = [&] { return test.chance(40) ? ~0u : test.random(types::WEAPONS); };
    for (u32& type : types_of_vehicles) {
        type = memory.take(vehicle_type::SIZE);
        for (const auto* gun : {&vehicle_type::weapon, &vehicle_type::second_weapon, &vehicle_type::third_weapon}) test.set16(gun->at(type), any_gun());
    }
    for (u32& type : types_of_units) {
        type = memory.take(unit_type::own_weapon.offset + 4);
        test.set16(unit_type::own_weapon.at(type), any_gun());
        test.set16(unit_type::own_vehicle.at(type), ~0u);
    }
    for (u32 number = 0; number < VEHICLES_DISC; number++) test.set32(types::VEHICLE_TABLE + 4 * number, types_of_vehicles[test.random(KINDS)]);
    // only the units that a crate gives: the game left the weapon of any other that is ready out, and ours has it
    for (u32 number = 0; number < UNIT_TYPE_COUNT; number++) test.set32(UNIT_TYPES + 4 * number, 0);
    for (const u32 number : units) test.set32(UNIT_TYPES + 4 * number, types_of_units[test.random(KINDS)]);
    test.argument(0, file_of(test, memory, types::WEAPONS, weapon_row::SIZE, [](RoutineCase& of, u32 row) { fill_row(of, row, weapon_row::SIZE); }));
}

void shots_to_list(RoutineCase& test) {
    MadeUp memory;
    constexpr u32 MOST_WEAPONS = 15;               // each may need two shots, and the game's list holds 40
    for (u32 number = 0; number < types::WEAPONS; number++) test.set32(types::WEAPON_TABLE + 4 * number, 0);
    for (u32 i = 0; i < MOST_WEAPONS; i++) {
        const u32 type = memory.take(weapon_type::SIZE);
        test.set32(weapon_type::shot_number.at(type), test.random(types::SHOTS));
        if (test.chance(80)) test.set32(types::WEAPON_TABLE + 4 * test.random(types::WEAPONS), type);
    }
    const u32 file = file_of(test, memory, types::SHOTS, shot_row::SIZE, shot_file_row), kinds = memory.take(4 * types::SHOTS);
    for (u32 number = 0; number < types::SHOTS; number++) test.set32(kinds + 4 * number, 1 + test.random(7));
    test.argument(0, file);
}

// ---------------------------------------------------------------- what a model says
void name_part(RoutineCase& test, u32 part, const char* name) {
    constexpr u32 WORDS = 3;                       // with the 0 after it
    u32 words[WORDS] = {};
    memcpy(words, name, strlen(name));
    for (u32 i = 0; i < WORDS; i++) test.set32(part + mesh_part::NAME + 4 * i, words[i]);
}
// Some parts of a model get other names, and some another side up
void change_parts(RoutineCase& test, u32 its_mesh) {
    for (s32 place = 0; place < mesh::part_count(its_mesh); place++) {
        const u32 part = mesh::parts(its_mesh) + (u32)place * mesh_part::SIZE;
        if (test.chance(30)) test.set16(mesh_part::half_50.at(part), test.random(2));
        if (test.chance(20)) name_part(test, part, test.pick({"handles", "neck", "hole_2_T", "hole_1", "exit_p1", "exit_s1", "track_2", "cannon", "body"}));
    }
}
// Some of the numbers get made up types, each with one of the models of the vehicles that are in the battle
void vehicles_with_models(RoutineCase& test) {
    MadeUp memory;
    const u32 places = mem_read32(ra(0x800C0A6Cu));
    std::vector<u32> with_model;
    for (u32 number = 0; number < VEHICLES_DISC; number++)
        if (types::vehicle_type_of(number) && vehicle_type::model(types::vehicle_type_of(number))) with_model.push_back(mem_read16(places + 2 * number));
    if (with_model.empty()) return test.skip();
    const u32 changed = model::mesh(mem_read32(ra(0x800BE0E4u) + 4 * test.pick(with_model)));
    if (test.chance(50)) change_parts(test, changed);
    constexpr u32 AT_ONCE = 8;
    for (u32 i = 0; i < AT_ONCE; i++) {
        const u32 number = test.random(VEHICLES_DISC), type = memory.take(vehicle_type::SIZE);
        test.set32(types::VEHICLE_TABLE + 4 * number, type);
        test.set16(places + 2 * number, test.pick(with_model));
        test.set32(vehicle_type::model.at(type), test.chance(90));
        test.set32(vehicle_type::number.at(type), number);
        test.set16(vehicle_type::gun_part.at(type), ~0u);
        test.set16(vehicle_type::most_steering.at(type), test.chance(20) ? 0 : 1 + test.random(1024));
    }
}
void nothing_changed(RoutineCase&) {}
void number_of_vehicle(RoutineCase& test) { test.argument(0, test.random(VEHICLES_DISC)); }

// ---------------------------------------------------------------- the moves of a weapon
// Some numbers get made up types, the others none: a battle has room for so many moves only
void weapons_to_hold(RoutineCase& test) {
    const u32 CLIPS = ra(0x800BCAECu), GAITS = ra(0x800BCB04u);
    constexpr u32 AT_ONCE = 6, WAYS = 14, CLIPS_EACH = 2;
    const auto left = [](u32 list) { return game_list::places(list) - game_list::used(list); };
    if (left(CLIPS) < AT_ONCE * CLIPS_EACH || left(GAITS) < AT_ONCE) return test.skip();
    MadeUp memory;
    for (u32 number = 0; number < types::WEAPONS; number++) test.set32(types::WEAPON_TABLE + 4 * number, 0);
    for (u32 i = 0; i < AT_ONCE; i++) {
        const u32 number = test.chance(80) ? test.random(types::WEAPONS) : test.pick({37u, 40u, 85u, 86u, 87u}), type = memory.take(weapon_type::SIZE);
        test.set32(types::WEAPON_TABLE + 4 * number, type);
        test.set16(weapon::number.at(type), test.chance(50) ? test.pick({16u, 56u, 57u, 74u}) : number);
        test.set16(weapon_type::hold.at(type), test.chance(40) ? 0 : test.random(WAYS + 1));
        test.set32(weapon_type::model.at(type), test.chance(90));
    }
}

const RoutineTests tests("types", {
    {"find_vehicle_type", ra(0x800F5D58u), types::find_vehicle_type, ANSWERS, number_of_vehicle},
    {"vehicle_from_row", ra(0x800F6E58u), types::vehicle_from_row, NO_ANSWER, any_vehicle_row},
    {"weapon_from_row", ra(0x801044B4u), types::weapon_from_row, NO_ANSWER, any_weapon_row},
    {"shot_from_row", ra(0x80107588u), types::shot_from_row, NO_ANSWER, any_shot_row},
    {"list_vehicles", ra(0x800F6B44u), types::list_vehicles, NO_ANSWER, vehicles_to_list},
    {"finish_vehicles", ra(0x800F5D78u), types::finish_vehicles, NO_ANSWER, vehicles_with_models},
    {"set_weapon_moves", ra(0x8010341Cu), types::set_weapon_moves, NO_ANSWER, weapons_to_hold},
    {"set_weapon_colours", ra(0x801031C4u), types::set_weapon_colours, NO_ANSWER, nothing_changed},
    {"begin_vehicle_list", ra(0x800F2AA4u), types::begin_vehicle_list, NO_ANSWER, nothing_changed},
    {"begin_weapon_list", ra(0x80103D50u), types::begin_weapon_list, NO_ANSWER, nothing_changed},
    {"begin_shot_list", ra(0x801071CCu), types::begin_shot_list, NO_ANSWER, nothing_changed},
    {"end_vehicle_list", ra(0x800F2AC8u), types::end_list, NO_ANSWER, nothing_changed},
    {"end_weapon_list", ra(0x80103D74u), types::end_list, NO_ANSWER, nothing_changed},
    {"end_shot_list", ra(0x801071F0u), types::end_list, NO_ANSWER, nothing_changed},
    {"weapons_list", ra(0x80102FD4u), types::weapons_list, ANSWERS, nothing_changed},
    {"weapons_memory", ra(0x80102FFCu), types::weapons_memory, ANSWERS, nothing_changed},
    {"shots_list", ra(0x80106D84u), types::shots_list, ANSWERS, nothing_changed},
    {"shots_memory", ra(0x80106DACu), types::shots_memory, ANSWERS, nothing_changed},
    {"list_weapons", ra(0x80103DF0u), types::list_weapons, NO_ANSWER, weapons_to_list},
    {"list_shots", ra(0x80107214u), types::list_shots, NO_ANSWER, shots_to_list},
});

} // namespace
