// level_start.cpp - the rewrite's rules family: what the levels' own files say, read as a battle is loaded. The toys and
// the power-ups, how the computer decides, the scenery, and what the battle's own script asks for.
#include "level_parts.h"
#include "teams.h"

namespace {

// ---------------------------------------------------------------- a file of several parts, found by their names
const u32 ROUTINE_FIND_PART = ra(0x8003D000u);       // (file, -> a name) -> the part's row, 0 none

u32 part_named(CPU* c, u32 file, u32 name) {
    const u32 row = call_game(c, ROUTINE_FIND_PART, file, name);
    return row ? file + parted_file::begins(row) : 0;
}

// ---------------------------------------------------------------- the levels' common file
const u32 ROUTINE_KEEP_MEMORY = ra(0x8003D754u);     // (which end of it): what is taken there from now on ...
const u32 ROUTINE_GIVE_MEMORY = ra(0x8003D7B4u);     // (which end of it): ... is free again
const u32 ROUTINE_READ_FILE = ra(0x8003D234u);       // (which of the disc's files, at which end of the memory) -> where it is
const u32 ROUTINE_END_LOADING = ra(0x8003D084u);     // (): waits until it is there
constexpr u32 LAST_END = 1, FILE_COMMON = 954;

// the names of its parts, and who reads each
const u32 NAME_TOYS = ra(0x80053738u), READ_TOYS = ra(0x80073FE4u);
const u32 NAME_POWERUPS = ra(0x80053744u), READ_POWERUPS = ra(0x800835C0u);
const u32 NAME_SENSES = ra(0x80053750u), READ_SENSES = ra(0x800C868Cu);
const u32 NAME_ATTITUDES = ra(0x8005375Cu), READ_ATTITUDES = ra(0x800C88FCu);   // (part, for which map)
const u32 NAME_ORDERS = ra(0x8005376Cu), READ_ORDERS = ra(0x800CEB14u);
const u32 NAME_SCENERY = ra(0x80053778u), READ_SCENERY = ra(0x80093A44u);
const u32 READ_SCRIPT = ra(0x800EA2DCu);
const u32 SENSES_ARE_READ = ra(0x800C9A7Cu);         // (): how the computer decides is complete but for its orders
constexpr u32 FIRST_SCRIPT = 10;                     // the parts from here on are the maps' scripts
constexpr u32 ATTITUDES_WITHOUT_PLAYERS = 25;        // the computer plays alone: it decides as on this map

void read_part(CPU* c, u32 file, u32 name, u32 reader) {
    if (const u32 part = part_named(c, file, name)) call_game(c, reader, part);
}

// ---------------------------------------------------------------- how the units of a battle decide
const u32 READ_MIND = ra(0x800C84D8u);               // (part, for which type of unit)
const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type), 0: not in this battle
constexpr u32 BALL_MINDS = 2;                        // in the file for Bomb Ball

bool needs_mind(u32 type) {
    const u32 row = mem_read32(UNIT_TYPES + type * 4);
    return row && unit_type::in_battle(row) && unit_type::model(row) == unit_type::NOTHING;   // else it has another's
}

// ---------------------------------------------------------------- the power-ups
const u32 POWERUP_COUNT = ra(0x800BFEF0u), POWERUPS = ra(0x800BFEF4u);
const u32 ROUTINE_FIND_MODEL = ra(0x800AD934u);      // (which kind of models, which of them, -> its name)
const u32 ROUTINE_NEW_DRAWN = ra(0x800ADA68u);       // () -> the record of what is drawn for a thing (figure)
const u32 ROUTINE_MAKE_DRAWN = ra(0x800ADAD8u);      // (that record, which kind of models, which of them)
constexpr u32 WORN_MODELS = 1;                       // the kind of models that a unit wears
const u32 WORN = ra(0x800BC228u);                    // -> a figure for each of them
enum WornModel : u32 { JETPACK = 1, ROCKET_BOOTS, SKATES, GOGGLES, FAST_BOOTS };
const struct { WornModel model; u32 name; } WORN_NAMES[] = {
    {JETPACK, ra(0x80053784u)}, {ROCKET_BOOTS, ra(0x8005378Cu)}, {SKATES, ra(0x80053794u)},
    {GOGGLES, ra(0x8005379Cu)}, {FAST_BOOTS, ra(0x800537A4u)},
};
constexpr WornModel WORN_IN_ORDER[] = {JETPACK, GOGGLES, SKATES, ROCKET_BOOTS, FAST_BOOTS};   // as WORN has them

u32 new_figure(CPU* c, WornModel model) {
    const u32 a_figure = call_game(c, ROUTINE_NEW_DRAWN);
    figure::model.set(a_figure, 0);
    figure::bones.set(a_figure, 0);
    c->r[6] = model;
    call_game(c, ROUTINE_MAKE_DRAWN, a_figure, WORN_MODELS);
    return a_figure;
}

}  // namespace

// ENG 80083304 (which map)
void level_common_read(CPU* c) {
    const u32 map = c->r[4];
    call_game(c, ROUTINE_KEEP_MEMORY, LAST_END);
    const u32 file = call_game(c, ROUTINE_READ_FILE, FILE_COMMON, LAST_END);
    call_game(c, ROUTINE_END_LOADING);
    if (parted_file::mark(file) == parted_file::MARK) {
        read_part(c, file, NAME_TOYS, READ_TOYS);
        read_part(c, file, NAME_POWERUPS, READ_POWERUPS);
        read_part(c, file, NAME_SENSES, READ_SENSES);
        if (const u32 part = part_named(c, file, NAME_ATTITUDES))
            call_game(c, READ_ATTITUDES, part, setup::players(MATCH_SETUP) ? map : ATTITUDES_WITHOUT_PLAYERS);
        call_game(c, SENSES_ARE_READ);
        read_part(c, file, NAME_ORDERS, READ_ORDERS);
        read_part(c, file, NAME_SCENERY, READ_SCENERY);
        const u32 other_script = setup::word_12(MATCH_SETUP);
        const u32 script = other_script == setup::NONE ? map : other_script;
        call_game(c, READ_SCRIPT, parted_file::part(file, FIRST_SCRIPT + script));
        battle_toys_clear();                         // what the port adds to the toys
        big_pad_toys();
    }
    call_game(c, ROUTINE_GIVE_MEMORY, LAST_END);
}

// ENG 800834BC (file): a part for each type of unit; those are read whose type is in this battle
void level_minds_read(CPU* c) {
    const u32 file = c->r[4];
    if (parted_file::mark(file) != parted_file::MARK) return;
    const bool ball = setup::has(MATCH_SETUP, battle_trait::BALL);
    const u32 parts = ball ? BALL_MINDS : parted_file::count(file);
    for (u32 type = 0; type < parts; type++)
        if (ball || needs_mind(type)) call_game(c, READ_MIND, parted_file::part(file, type), type);
}

// ENG 800835C0 (part): how many, a number for each, then another for each
void level_powerups_read(CPU* c) {
    const u32 part = c->r[4], count = level_part::count(part);
    const u32 toys = part + level_part::RECORDS, others = toys + count * 4;
    const u32 rows = take_memory(c, count * powerup_row::SIZE);
    mem_write32(POWERUPS, rows);
    for (u32 i = 0; i < count; i++) {
        const u32 row = rows + i * powerup_row::SIZE;
        powerup_row::word_0.set(row, mem_read32(others + i * 4));
        powerup_row::amount.set(row, mem_read32(toys + i * 4));
    }
    mem_write32(POWERUP_COUNT, count);
}

// ENG 8008364C (): the models of what a unit wears
void level_worn_models_read(CPU* c) {
    for (const auto& worn : WORN_NAMES) {
        c->r[6] = worn.name;
        call_game(c, ROUTINE_FIND_MODEL, WORN_MODELS, worn.model);
    }
    u32 at = WORN;
    for (const WornModel model : WORN_IN_ORDER) {
        mem_write32(at, new_figure(c, model));
        at += 4;
    }
}
