// unit_types_ready.cpp - which types of unit a battle can have. The numbers of each are made
// before the battle begins (unit_types.cpp), its model and its mind are loaded with it, and its body is measured on the first
// unit of it.
#include "game/battle/memory/battle_storage.h"
#include "game/battle/map/hangar.h"
#include "game/battle/map/level_parts.h"
#include "game/battle/rules/sent_units.h"
#include "game/battle/physics/physics.h"
#include "units.h"
#include <vector>

namespace {

const u32 SETUP = ra(0x8004B394u);
const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type), 0: the battle has none of it
const u32 TYPES_IN_ONE_PIECE = ra(0x80119AF8u);      // -> all those numbers, one type after the other
const u32 TYPES_READY = ra(0x8010E6C0u);             // how many there are of them
const u32 ROWS_ON_DISC = ra(0x80119AF4u);            // the first word of BUDDIES.BIN: how many rows (unit_row) come after it
constexpr u32 TYPE_COUNT = 62;
constexpr u32 TOYS_BY_GAME = 18;                     // as many toys the crates of a battle give, and those a level adds
const u32 TOYS_OF_BATTLE = ra(0x8011A328u);          // -> each (toy), 0 none; by battle_toy()

// The types of the units that a crate gives, the last crate's first
std::vector<u32> types_from_crates() {
    std::vector<u32> types;
    for (u32 pile = TOYS_BY_GAME + battle_toys_more(); pile-- > 0;) {
        const u32 given = mem_read32(battle_toy(TOYS_OF_BATTLE + pile * 4));
        if (given && toy::kind(given) == toy::BUDDY) types.push_back(toy::number(given));
    }
    return types;
}

std::vector<u32> types_placed(CPU* c) {
    const u32 part = part_of_level(c, level_part::PLACED_UNITS);
    std::vector<u32> types;
    for (u32 i = 0; i < placed_units::units(part); i++)
        types.push_back(placed_unit::type(part + placed_units::FIRST + i * placed_unit::SIZE));
    return types;
}

// Only two types of battle have the units that the level places: the others forget them
void forget_placed_units(CPU* c) {
    if (setup::has(SETUP, battle_trait::SENDS_UNITS) || setup::has(SETUP, battle_trait::CAPTIVES)) return;
    placed_units::units.set(part_of_level(c, level_part::PLACED_UNITS), 0);
}

// Every type the battle can have. One the level places twice is there twice, and its last numbers are the ones used
std::vector<u32> types_of_battle(CPU* c) {
    std::vector<u32> types{unit_type::BUDDY};
    if (setup::has(SETUP, battle_trait::GHOSTS)) types.push_back(unit_type::BUDDY_GHOST);
    for (u32 type : types_from_crates())
        if (type != unit_type::BUDDY && type != unit_type::BUDDY_GHOST) types.push_back(type);
    for (u32 type : types_placed(c)) types.push_back(type);
    std::set<u32> only_come_later = types_sent_by_rules();
    for (u32 type : unit_types_of_hangar()) only_come_later.insert(type);
    for (u32 type : types) only_come_later.erase(type);
    types.insert(types.end(), only_come_later.begin(), only_come_later.end());
    return types;
}

void load_with_battle(u32 type) {
    const u32 numbers = mem_read32(UNIT_TYPES + 4 * type);
    if (numbers) unit_type::in_battle.set(numbers, 1);
}

}  // namespace

// file: -> BUDDIES.BIN. Before a battle, makes the numbers of the types of unit it can have
void unit_types_make(CPU* c, u32 file) {
    const u32 rows = file + 4;
    for (u32 type = 0; type < TYPE_COUNT; type++) mem_write32(UNIT_TYPES + 4 * type, 0);
    forget_placed_units(c);
    const std::vector<u32> types = types_of_battle(c);
    const u32 count = (u32)types.size(), memory = battle_storage::take(count * unit_type::SIZE);
    mem_write32(TYPES_IN_ONE_PIECE, memory);
    mem_write32(TYPES_READY, count);
    for (u32 i = 0; i < count; i++) mem_write32(UNIT_TYPES + 4 * types[i], memory + i * unit_type::SIZE);
    mem_write32(ROWS_ON_DISC, mem_read32(file));
    for (u32 type : types) unit_type_from_disc(type, rows + type * unit_row::SIZE);
}

// The first unit made of a type tells how big its body is
void unit_type_measure(u32 type, u32 one) {
    const u32 its_body = one + unit::BODY;
    if (unit_type::body_shape(type) != body::NONE) return;
    const u32 shape = body::shape(its_body);
    const s16 middle = position::y(its_body + body::OFFSET);
    unit_type::body_shape.set(type, shape);
    if (shape == body::PILLAR) {
        unit_type::body_size.set(type, 0, (s16)physics::radius_of(its_body));
        unit_type::body_size.set(type, 1, (s16)body::pillar_height(its_body));
        unit_type::body_size.set(type, 2, middle);
    } else if (shape == body::BOX) {
        for (u32 side = 0; side < 3; side++) unit_type::body_size.set(type, side, (s16)body::box_sides(its_body, side));
        unit_type::body_size.set(type, 3, middle);
    } else if (shape == body::NONE) {
        for (u32 i = 0; i < 4; i++) unit_type::body_size.set(type, i, 0);
    }
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void unit_types_make(CPU* c) { unit_types_make(c, c->r[4]); }   // GAME 800E2BB8
void unit_type_measure(CPU* c) { unit_type_measure(c->r[4], c->r[5]); }   // GAME 800E32D8
void unit_types_choose_models(CPU* c) { for (u32 type : types_of_battle(c)) load_with_battle(type); }   // GAME 800E3EE4
