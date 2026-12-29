// types_needed.cpp - the rewrite, family OURS_TYPES: which types of vehicles, weapons and shots a battle needs.
//
// Vehicles come first: what the battle's crates can give and what the level has placed. Then weapons: what the crates can
// give, the guns of those vehicles, what each Buddy that the crates or the level bring comes with. Then the shots of those
// weapons, and the shots those burst into. The types of each sort lie side by side in one piece of memory, in the order in
// which they were found to be needed; a table says by number where each is.
//
// Each routine here stands for one of the game's (recomp/types.inc) and leaves the same memory. The game keeps the numbers
// in a list on its stack, which a big battle overran; here the list is as long as it has to be.
//
// Four of the story's missions name vehicles, weapons and shots of their own in these routines of the game. They are not
// here: the story is played by an engine of its own.
#include "game/battle/memory/battle_storage.h"
#include "game/battle/map/hangar.h"
#include "game/battle/rules/sent_units.h"
#include "types.h"
#include <algorithm>
#include <vector>

namespace types {
namespace {

const u32 MATCH_SETUP = ra(0x8004B394u);
const u32 UNIT_TYPES = ra(0x80119B00u);            // -> the type of each kind of unit (unit_type)
const u32 TOYS = ra(0x80117E94u);                  // -> each toy the battle's crates can give, 0 none
constexpr u32 KINDS_OF_UNIT = 62;
constexpr u32 GAME_TOYS = 18;                      // and there may be more: battle_toys.cpp
const u32 PLACED_VEHICLES = ra(0x800BB408u);       // how many the level has placed, u16
const u32 PLACED_VEHICLES_AT = ra(0x800BB410u);    // -> them (placed_vehicle_row)
constexpr u32 LEVEL_UNITS = 24;                    // the part of the level with the units it has placed (placed_units)

// where the types are, how many, and how many rows the disc has of them
const u32 VEHICLE_TYPES_AT = ra(0x8011A514u), VEHICLE_TYPE_COUNT = ra(0x8011983Cu);
const u32 WEAPON_TYPES_AT = ra(0x801198F4u), WEAPON_TYPE_COUNT = ra(0x801198F0u), WEAPON_ROWS = ra(0x8011A524u);
const u32 SHOT_TYPES_AT = ra(0x80119910u), SHOT_TYPE_COUNT = ra(0x80119914u), SHOT_ROWS = ra(0x8011A694u);
const u32 DEBRIS_TYPE = ra(0x80119918u);           // the type of what flies off a unit that bursts: it is on no row

const u32 ROUTINE_LEVEL_PART = ra(0x800ABD04u);    // (part) -> what the level says there

constexpr u32 ROWS = 4;                            // in a file of rows: how many there are, then the rows

// The numbers of what is needed, in the order they came
class Needed {
public:
    void add(u32 number) { numbers_.push_back(number); }
    void add_once(s32 number) {
        constexpr s32 NOTHING = -1;
        if (number != NOTHING && std::find(numbers_.begin(), numbers_.end(), (u32)number) == numbers_.end()) add((u32)number);
    }
    u32 count() const { return (u32)numbers_.size(); }
    std::vector<u32>::const_iterator begin() const { return numbers_.begin(); }
    std::vector<u32>::const_iterator end() const { return numbers_.end(); }

private:
    std::vector<u32> numbers_;
};

// Memory for a type of each number, one after the other, and in the table where each is
template <class Slot> u32 make_room(const Needed& needed, u32 size, Slot slot_of) {
    const u32 room = battle_storage::take(needed.count() * size);
    u32 type = room;
    for (const u32 number : needed) {
        mem_write32(slot_of(number), type);
        type += size;
    }
    return room;
}

void clear_table(u32 table, u32 count) {
    for (u32 number = 0; number < count; number++) mem_write32(table + 4 * number, 0);
}

// Every toy the crates can give, the last one first
template <class Look> void each_toy(Look look) {
    for (u32 place = GAME_TOYS + battle_toys_more(); place-- > 0;)
        if (const u32 one = mem_read32(battle_toy(TOYS + 4 * place))) look(one);
}

template <class Look> void each_placed_vehicle(Look look) {
    const u32 count = mem_read16(PLACED_VEHICLES), first = mem_read32(PLACED_VEHICLES_AT);
    for (u32 i = 0; i < count; i++) look((u32)placed_vehicle_row::number(first + i * placed_vehicle_row::SIZE));
}

// Every type of unit the battle has got ready: also what its rules send and what a hangar makes, which no crate and no
// place of the level names
template <class Look> void each_ready_unit(Look look) {
    for (u32 unit = 0; unit < KINDS_OF_UNIT; unit++)
        if (const u32 type = mem_read32(UNIT_TYPES + 4 * unit)) look(type);
}

void add_guns(Needed& weapons, u32 vehicle) {
    const u32 type = vehicle_type_of(vehicle);
    weapons.add_once(vehicle_type::third_weapon(type));
    weapons.add_once(vehicle_type::weapon(type));
    weapons.add_once(vehicle_type::second_weapon(type));
}

void add_own_weapon(Needed& weapons, u32 unit) { weapons.add_once(unit_type::own_weapon(mem_read32(UNIT_TYPES + 4 * unit))); }

Needed vehicles_needed() {
    Needed vehicles;
    each_toy([&](u32 one) {                        // two toys that give the same vehicle make two types of it, the second in use
        if (toy::kind(one) == toy::VEHICLE) vehicles.add(toy::number(one));
    });
    std::vector<u32> placed;
    each_placed_vehicle([&](u32 number) { placed.push_back(number); });
    for (auto number = placed.rbegin(); number != placed.rend(); ++number) vehicles.add_once((s32)*number);
    for (const u32 number : vehicles_brought_by_rules()) vehicles.add_once((s32)number);
    for (const u32 number : vehicles_of_hangar()) vehicles.add_once((s32)number);
    each_ready_unit([&](u32 type) { vehicles.add_once(unit_type::own_vehicle(type)); });
    return vehicles;
}

Needed weapons_needed(CPU* c) {
    constexpr u32 WEAPON_OF_GHOSTS = 40;
    Needed weapons;
    if (setup::has(MATCH_SETUP, battle_trait::GHOSTS)) weapons.add(WEAPON_OF_GHOSTS);
    each_toy([&](u32 one) {
        const u32 number = toy::number(one);
        switch (toy::kind(one)) {
        case toy::VEHICLE: add_guns(weapons, number); break;
        case toy::WEAPON: weapons.add_once((s32)number); break;
        case toy::BUDDY: add_own_weapon(weapons, number); break;
        }
    });
    each_placed_vehicle([&](u32 number) { add_guns(weapons, number); });
    const u32 units = call_game(c, ROUTINE_LEVEL_PART, LEVEL_UNITS), first = units + placed_units::FIRST;
    for (u32 i = 0; i < placed_units::units(units); i++) add_own_weapon(weapons, placed_unit::type(first + i * placed_unit::SIZE));
    for (const u32 number : vehicles_needed()) add_guns(weapons, number);
    each_ready_unit([&](u32 type) { weapons.add_once(unit_type::own_weapon(type)); });
    return weapons;
}

Needed shots_needed(u32 rows) {
    Needed shots;
    for (u32 number = 0; number < WEAPONS; number++) {
        const u32 weapon = weapon_type_of(number);
        if (!weapon) continue;
        const u32 shot = weapon_type::shot_number(weapon);
        const s32 child = shot_row::child(rows + shot * shot_row::SIZE);
        if (child >= 0) shots.add_once(child);
        shots.add_once((s32)shot);
    }
    return shots;
}

void begin_weapon(u32 type) {
    weapon_type::shot.set(type, 0);
    weapon_type::model.set(type, 0);
    weapon_type::walk.set(type, 0);
    weapon_type::shoot.set(type, 0);
    weapon_type::half_0.set(type, 0);
    weapon_type::half_2.set(type, 0);
}

void give_weapons_their_shots() {
    for (u32 number = 0; number < WEAPONS; number++)
        if (const u32 weapon = weapon_type_of(number)) weapon_type::shot.set(weapon, shot_type_of(weapon_type::shot_number(weapon)));
}

void make_debris() {
    using namespace shot_type;
    const u32 type = DEBRIS_TYPE;
    number.set(type, SHOTS);                       // after all the others
    kind.set(type, FUSED);
    flags.set(type, MAKES_CRATER | BOUNCES_ASIDE);
    has_fuse.set(type, 1);
    keeps_level.set(type, 1);
    fuse.set(type, 45);
    bounce.set(type, 2048);
    gravity.set(type, 4096);
    top_speed.set(type, 64);
    reach.set(type, shots::SMALLEST_REACH);
    half_46.set(type, 10);
    half_48.set(type, 10);
    child.set(type, -1);
    for (const auto* none : {&speed_gain, &drag, &range}) none->set(type, 0);
    for (const auto* none : {&beam, &seeks_aside}) none->set(type, 0);
    temperature.set(type, 0);
    children.set(type, 0);
}

} // namespace

void list_vehicles(CPU* c, u32 file) {
    const u32 rows = file + ROWS;
    clear_table(VEHICLE_TABLE, VEHICLES_DISC);
    vehicle_types_clear();
    const Needed vehicles = vehicles_needed();
    mem_write32(VEHICLE_TYPES_AT, make_room(vehicles, vehicle_type::SIZE, vehicle_slot_of));
    mem_write16(VEHICLE_TYPE_COUNT, vehicles.count());
    for (const u32 number : vehicles) fill_vehicle(c, number, rows + number * vehicle_row::SIZE);
}

void list_weapons(CPU* c, u32 file) {
    const u32 rows = file + ROWS;
    clear_table(WEAPON_TABLE, WEAPONS);
    const Needed weapons = weapons_needed(c);
    mem_write32(WEAPON_TYPES_AT, make_room(weapons, weapon_type::SIZE, [](u32 number) { return WEAPON_TABLE + 4 * number; }));
    mem_write32(WEAPON_TYPE_COUNT, weapons.count());
    mem_write32(WEAPON_ROWS, mem_read32(file));
    for (const u32 number : weapons) {
        begin_weapon(weapon_type_of(number));
        fill_weapon(number, rows + number * weapon_row::SIZE);
    }
}

void list_shots(u32 file) {
    const u32 rows = file + ROWS, count = mem_read32(file), kinds = rows + count * shot_row::SIZE;
    clear_table(SHOT_TABLE, SHOTS);
    const Needed needed = shots_needed(rows);
    mem_write32(SHOT_TYPES_AT, make_room(needed, shot_type::SIZE, [](u32 number) { return SHOT_TABLE + 4 * number; }));
    mem_write32(SHOT_TYPE_COUNT, needed.count());
    mem_write32(SHOT_ROWS, count);
    for (const u32 number : needed) fill_shot(number, rows + number * shot_row::SIZE, kinds + 4 * number);
    give_weapons_their_shots();
    make_debris();
}

// ---------------------------------------------------------------- still called by their addresses (recomp/types.inc)
u32 find_vehicle_type(CPU* c) { return vehicle_type_of((u16)c->r[4]); }   // GAME 800F5D58
void list_vehicles(CPU* c) { list_vehicles(c, c->r[4]); }                 // GAME 800F6B44
void list_weapons(CPU* c) { list_weapons(c, c->r[4]); }                   // GAME 80103DF0
void list_shots(CPU* c) { list_shots(c->r[4]); }                          // GAME 80107214

} // namespace types
