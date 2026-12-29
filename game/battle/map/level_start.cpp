// level_start.cpp - the rewrite's rules family: what the levels' own files say, read as a battle is loaded. The toys and
// the power-ups, how the computer decides, the scenery, and what the battle's own script asks for.
#include "game/battle/crates/big_pad_routines.h"
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/names.h"
#include "game/data/disc_files.h"
#include "level.h"
#include "scenery.h"
#include "game/battle/teams/teams.h"
#include "game/battle/models/figures.h"
#include "game/battle/ai/minds.h"
#include "game/battle/crates/crates.h"

namespace level {
namespace {

// ---------------------------------------------------------------- a file of several parts, found by their names
u32 part_named(u32 file, std::string_view name) {     // -> where it is, 0 the file has none of that name
    for (u32 number = 0; number < parted_file::count(file); number++)
        if (name_is(parted_file::row(file, number), name)) return parted_file::part(file, number);
    return 0;
}

// ---------------------------------------------------------------- the levels' common file
constexpr u32 FILE_COMMON = 954;

// who reads each of its parts that is of another family
const u32 READ_TOYS = ra(0x80073FE4u), READ_SENSES = ra(0x800C868Cu);
const u32 READ_ATTITUDES = ra(0x800C88FCu);          // (part, for which map)
const u32 READ_ORDERS = ra(0x800CEB14u);
const u32 READ_SCRIPT = ra(0x800EA2DCu);
const u32 SENSES_ARE_READ = ra(0x800C9A7Cu);         // (): how the computer decides is complete but for its orders
constexpr u32 FIRST_SCRIPT = 10;                     // the parts from here on are the maps' scripts
constexpr u32 ATTITUDES_WITHOUT_PLAYERS = 25;        // the computer plays alone: it decides as on this map

void read_part(CPU* c, u32 file, std::string_view name, u32 reader) {
    if (const u32 part = part_named(file, name)) call_game(c, reader, part);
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
const u32 WORN = ra(0x800BC228u);                    // -> a figure for each of them
enum WornModel : u32 { JETPACK = 1, ROCKET_BOOTS, SKATES, GOGGLES, FAST_BOOTS };
const struct { WornModel model; u32 name; } WORN_NAMES[] = {
    {JETPACK, ra(0x80053784u)}, {ROCKET_BOOTS, ra(0x8005378Cu)}, {SKATES, ra(0x80053794u)},
    {GOGGLES, ra(0x8005379Cu)}, {FAST_BOOTS, ra(0x800537A4u)},
};
constexpr WornModel WORN_IN_ORDER[] = {JETPACK, GOGGLES, SKATES, ROCKET_BOOTS, FAST_BOOTS};   // as WORN has them

u32 new_figure(WornModel model) {
    const u32 a_figure = figures::take_figure();
    figure::model.set(a_figure, 0);
    figure::bones.set(a_figure, 0);
    figures::draw_as(a_figure, model_kind::WORN, model);
    return a_figure;
}

}  // namespace

void read_common(CPU* c, u32 map) {
    const battle_storage::ForAWhile memory;
    const u32 file = load_disc_file(FILE_COMMON, battle_storage::ABOVE);
    if (parted_file::mark(file) == parted_file::MARK) {
        read_part(c, file, "TOYS.BIN", READ_TOYS);
        if (const u32 part = part_named(file, "POWERUP.BIN")) read_powerups(part);
        read_part(c, file, "PERCEPT.BIN", READ_SENSES);
        if (const u32 part = part_named(file, "ATTITUDE.BIN"))
            ai::load_senses_of_time(c, part, setup::players(MATCH_SETUP) ? map : ATTITUDES_WITHOUT_PLAYERS);
        call_game(c, SENSES_ARE_READ);
        read_part(c, file, "ACTION.BIN", READ_ORDERS);
        if (const u32 part = part_named(file, "STATICS.BIN")) scenery_ours::read_types(part);
        const u32 other_script = setup::word_12(MATCH_SETUP);
        const u32 script = other_script == setup::NONE ? map : other_script;
        crates::toys_begin(parted_file::part(file, FIRST_SCRIPT + script));
        battle_toys_clear();                         // what the port adds to the toys
        big_pad_toys();
    }
}

void read_minds(u32 file) {
    if (parted_file::mark(file) != parted_file::MARK) return;
    const bool ball = setup::has(MATCH_SETUP, battle_trait::BALL);
    const u32 parts = ball ? BALL_MINDS : parted_file::count(file);
    for (u32 type = 0; type < parts; type++)
        if (ball || needs_mind(type)) ai::load_states(parted_file::part(file, type), type);
}

void read_powerups(u32 part) {
    const u32 count = level_part::count(part);
    const u32 toys = part + level_part::RECORDS, others = toys + count * 4;
    const u32 rows = battle_storage::take(count * powerup_row::SIZE);
    mem_write32(POWERUPS, rows);
    for (u32 i = 0; i < count; i++) {
        const u32 row = rows + i * powerup_row::SIZE;
        powerup_row::word_0.set(row, mem_read32(others + i * 4));
        powerup_row::amount.set(row, mem_read32(toys + i * 4));
    }
    mem_write32(POWERUP_COUNT, count);
}

void make_worn_models() {
    for (const auto& worn : WORN_NAMES) figures::fill_row(model_kind::WORN, worn.model, worn.name);
    u32 at = WORN;
    for (const WornModel model : WORN_IN_ORDER) {
        mem_write32(at, new_figure(model));
        at += 4;
    }
}

} // namespace level

// ---------------------------------------------------------------- still called by their addresses (recomp/mode_rules.inc)
void level_common_read(CPU* c) { level::read_common(c, c->r[4]); }                                          // ENG 80083304
void level_minds_read(CPU* c) { level::read_minds(c->r[4]); }                                               // ENG 800834BC
void level_powerups_read(CPU* c) { level::read_powerups(c->r[4]); }                                         // ENG 800835C0
void level_worn_models_read(CPU*) { level::make_worn_models(); }                                            // ENG 8008364C
