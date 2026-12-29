// unit_types.cpp - the rewrite's units family: what is laid out for the units before a battle begins, the numbers of each
// type of them and a table of colours for each one.
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/unit_places.h"
#include "game/battle/items/toys.h"
#include "game/recompiled/game_call.h"
#include "units.h"
#include <algorithm>

namespace {

const u32 ROUTINE_TAKE_PALETTES = ra(0x80040A98u);   // (how many) -> the first of so many free colour tables one over the other
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)
const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type)
const u32 COLOUR_TABLES = ra(0x8004815Cu);           // where each is (colour_table)

constexpr u32 TOY_BUDDY = 3;                         // toy::kind
constexpr u32 USUAL_STUN_LIMIT = 40, STUN_UNIT = 64; // the disc has the limit in 64ths of what the game counts
constexpr u32 USUAL_STUN_STEPS = 25, USUAL_STRENGTH = 4000, USUAL_PAUSE = 8, USUAL_PRESSES = 10;
constexpr s32 WHOLE = 4096;

u32 unless_zero(u32 number, u32 usual) { return number ? number : usual; }

// Two numbers are kept in 4096ths while one is divided by the other, and the game drops those again: a whole number is left
u32 worn_off_in_a_step(u32 limit, u32 steps) { return (u32)((s32)(limit << 12) / (s32)steps) >> 12; }

// ---------------------------------------------------------------- the numbers of a type
void set_speeds(u32 type, u32 row) {
    unit_type::top_speed.set(type, (u16)unit_row::top_speed(row));
    unit_type::half_10.set(type, (u16)unit_row::half_10(row));
    unit_type::top_speed_carrying.set(type, (u16)unit_row::top_speed_carrying(row));
    unit_type::half_14.set(type, (u16)unit_row::half_14(row));
    unit_type::top_speed_heavy.set(type, (u16)unit_row::top_speed_heavy(row));
    unit_type::half_18.set(type, (u16)unit_row::half_18(row));
    unit_type::jump.set(type, (s16)unit_row::jump(row));
    unit_type::half_22.set(type, (u16)unit_row::half_22(row));
    unit_type::push.set(type, (u16)unit_row::push(row));
    unit_type::brake.set(type, (u16)unit_row::brake(row));
    unit_type::turn.set(type, (u16)unit_row::turn(row));
    unit_type::warmth_kept.set(type, (u16)unit_row::warmth_kept(row));
}

void set_fighting(u32 type, u32 row) {
    unit_type::never_grabs.set(type, unit_row::never_grabs(row));
    unit_type::life.set(type, (u16)unit_row::life(row));
    unit_type::blow_damage.set(type, (u16)unit_row::blow_damage(row));
    unit_type::sneaks.set(type, unit_row::sneaks(row));
    unit_type::own_weapon.set(type, (s16)unit_row::own_weapon(row));
    unit_type::own_vehicle.set(type, (s16)unit_row::own_vehicle(row));
    unit_type::look_distance.set(type, unit_row::look_distance(row));
    unit_type::aim_quickness.set(type, unit_row::aim_quickness(row));
    unit_type::aim_freedom.set(type, unit_row::aim_freedom(row));
    unit_type::throw_strength.set(type, unless_zero(unit_row::throw_strength(row), USUAL_STRENGTH));
}

void set_stunning(u32 type, u32 limit, u32 steps) {
    unit_type::stun_limit.set(type, (u16)limit);
    unit_type::stun_steps.set(type, (u16)steps);
    unit_type::stun_recovery.set(type, worn_off_in_a_step((u16)limit, (u16)steps));
}

void set_struggle(u32 type, u32 row) {
    unit_type::struggle_pause.set(type, (u16)unless_zero(unit_row::struggle_pause(row), USUAL_PAUSE));
    unit_type::struggle_presses.set(type, (u16)unless_zero(unit_row::struggle_presses(row), USUAL_PRESSES));
}

void set_picture(u32 type, u32 row) {
    unit_type::alike.set(type, unit_row::alike(row));
    unit_type::model.set(type, (s16)unit_row::model(row));
    unit_type::body_shape.set(type, body::NONE);
}

// What the game sets without the disc's having a say, or takes over without using it
void set_the_rest(u32 type, u32 row) {
    unit_type::half_36.set(type, (u16)unit_row::half_36(row));
    unit_type::in_battle.set(type, 0);
    unit_type::flags_68.set(type, unit_type::GREETS);
    unit_type::second_figure.set(type, 0);
    unit_type::word_88.set(type, WHOLE);
    unit_type::comes_back_after.set(type, unit_type::NEVER_BACK);
    unit_type::placed.set(type, 0);
    unit_type::route_and_next.set(type, 0);
    unit_type::group_count.set(type, 0);
}

// The types a Capture battle has for animals: there they live longer and are stunned by the first blows
bool is_captured(u32 number) {
    switch (number) {
    case 13: case 22: case 26: case 32: case 58: case 59: case 60: case 61: return true;
    default: return false;
    }
}

void prepare_for_capture(u32 type, u32 row) {
    constexpr u32 LIFE_TIMES = 5, LEAST_LIFE = 100, FEW_BLOWS = 5, LEAST_STEPS = 25;
    unit_type::life.set(type, (u16)std::max(unit_row::life(row) * LIFE_TIMES, LEAST_LIFE));
    set_stunning(type, FEW_BLOWS, std::max((u32)unit_type::stun_steps(type), LEAST_STEPS));
    unit_type::comes_back_after.set(type, 0);
}

// On one map of the story the big enemy comes down as it does on no other
void prepare_boss(u32 type) {
    constexpr s32 MORE = 248, MOST = 4000;
    const s32 kept = unit_type::warmth_kept(type);
    unit_type::warmth_kept.set(type, (u16)(kept + std::min(kept + MORE, MOST)));
}

// ---------------------------------------------------------------- a table of colours for each unit
// A unit that is colder than the place is drawn with colours of its own, which the cold has changed. The tables for them
// share two columns of 256 rows, at the picture memory's right edge, with the colours of all the battle's pictures: on the
// fullest of the disc's maps those need 393. When none is free the game hands out rows that are taken: a table too many
// here, and what is loaded afterwards comes over the colours of a base. So more Buddies than four teams of twelve share
// the tables: the lowest places are taken first, and it is seen only when two of the same table are cold at a time
constexpr u32 BUDDY_TABLES = 48;

// The numbers of the tables go up from row to row, 256 rows to a column
void place_colour_table(u32 number) {
    constexpr u32 FIRST_COLUMN = 992, FIRST_ROW = 256, ROWS = 256, COLOURS = 16;
    const u32 table = COLOUR_TABLES + number * colour_table::SIZE;
    const u32 x = FIRST_COLUMN + number / ROWS * COLOURS, y = FIRST_ROW + number % ROWS;
    colour_table::x.set(table, (u16)x);
    colour_table::y.set(table, (u16)y);
    colour_table::width.set(table, COLOURS);
    colour_table::height.set(table, 1);
    colour_table::code.set(table, (u16)(y << 6 | (x >> 4 & 0x3F)));
    colour_table::number.set(table, (u16)number);
}

// Each table is asked for by itself: so many one over the other seldom find a column with room for them all
void give_colour_tables(CPU* c, const UnitPlaces& units, u32 tables) {
    for (u32 place = 0; place < units.count; place++) {
        const bool has_its_own = place < tables;
        const u32 number = has_its_own ? (u16)call_game(c, ROUTINE_TAKE_PALETTES, 1) : unit::palette(units.at(place - tables));
        if (has_its_own) place_colour_table(number);
        unit::palette.set(units.at(place), (u16)number);
    }
}

}  // namespace

// row: -> the type's row of BUDDIES.BIN. Makes the numbers its units have in this battle
void unit_type_from_disc(u32 number, u32 row) {
    constexpr u32 BOSS_MAP = 4;
    const u32 type = mem_read32(UNIT_TYPES + 4 * number);
    unit_type::number.set(type, number);
    unit_type::toy.set(type, toys::find(TOY_BUDDY, number));
    set_speeds(type, row);
    set_fighting(type, row);
    const u32 limit = unit_row::stun_limit(row);
    set_stunning(type, (limit ? limit : USUAL_STUN_LIMIT) * STUN_UNIT, unless_zero(unit_row::stun_steps(row), USUAL_STUN_STEPS));
    set_struggle(type, row);
    set_picture(type, row);
    set_the_rest(type, row);
    if (setup::has(SETUP, battle_trait::CAPTIVES) && is_captured(number)) prepare_for_capture(type, row);
    if (number == unit_type::BOSS && setup::map(SETUP) == BOSS_MAP) prepare_boss(type);
}

// GAME 800E3458 -> 1: gives the places for units their tables of colours: the teams' units, the map's animals and those the
// level placed
u32 units_colour_tables(CPU* c) {
    const UnitPlaces animals = animal_unit_places(), placed = placed_unit_places();
    give_colour_tables(c, buddy_places(), BUDDY_TABLES);
    give_colour_tables(c, animals, animals.count);
    give_colour_tables(c, placed, placed.count);
    return 1;
}

// ---------------------------------------------------------------- still called by their addresses
void unit_type_from_disc(CPU* c) { unit_type_from_disc(c->r[4], c->r[5]); }   // GAME 800E2EBC
