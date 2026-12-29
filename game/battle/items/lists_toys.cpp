// lists_toys.cpp - the rewrite, family OURS_LISTS: the table of toys, all that a crate can hold: power-ups, vehicles, weapons and
// Buddies (game_records.h, toy). It is read from the disc as a battle is loaded; here each toy gets its icon and, in a
// mission, its name, which the player is told the first time.
//
// Each function here stands for one of the game's (recomp/lists.inc) and leaves the same memory.
#include "toys.h"
#include "game/battle/crates/crates.h"
#include "game/battle/memory/battle_storage.h"
#include "game/battle/weapons/weapon_routines.h"
#include "game/data/disc_files.h"
#include "game/battle/memory/lists.h"
#include "game/recompiled/region.h"

namespace toys {
namespace {

const u32 TOY_COUNT = ra(0x800BC328u), TOYS = ra(0x800BC32Cu);   // how many there are, -> the first (toy)
const u32 TOYS_OF_BATTLE = ra(0x8011A328u);        // -> those that the crates of this battle give, 0 none; the rest by battle_toy()
constexpr u32 GAME_TOYS_OF_BATTLE = 18;
const u32 UNIT_TYPES = ra(0x80119B00u);            // -> each type of unit (unit_type)
const u32 MATCH_SETUP = ra(0x8004B394u);           // namespace setup
const u32 OPTIONS = ra(0x8004A9C4u);               // namespace options

// ---------------------------------------------------------------- the names
const u32 ROUTINE_VEHICLE_TYPE = ra(0x800F5D58u);  // (a vehicle's number) -> its type, 0: no vehicle of the battle is one
const u32 PLACED_VEHICLES = ra(0x800BB408u);       // how many vehicles the level has placed
constexpr u32 NAME_BYTES = 32;
constexpr u32 NAMES_AT_LEAST = 36 * 4, NAMES_A_VEHICLE = 4;   // so much room is taken for them

// The three files of names, one after the other, and which one a choice on the language screen reads
constexpr u32 FIRST_NAMES_FILE = 16;
u32 names_file() {
    const s32 language = (s32)mem_read32(OPTIONS);
    switch (language) {
        case 1: case 3: return FIRST_NAMES_FILE + 1;
        case 2: case 4: return FIRST_NAMES_FILE + 2;
        default: return FIRST_NAMES_FILE;
    }
}

// The file has a line for each toy, after one that says what it is. Each becomes a text of its own, its line end kept
void split_lines(u32 text, u32 bytes) {
    constexpr u8 CARRIAGE_RETURN = 13, LINE_FEED = 10;
    constexpr u32 COUNTED_IN = 0x10000;            // 16 bits
    for (u32 left = bytes % COUNTED_IN; left; left--, text++) {
        if (mem_read8(text) != CARRIAGE_RETURN) continue;
        mem_write8(text, LINE_FEED);
        mem_write8(text + 1, 0);
    }
}

u32 after_text(u32 text) {
    while (mem_read8(text)) text++;
    return text + 1;
}

void copy_text(u32 to, u32 from) {
    u8 letter;
    do {
        letter = mem_read8(from++);
        mem_write8(to++, letter);
    } while (letter);
}

// Power-ups can come in any battle, the others only from its crates or, vehicles, with the level
bool can_come(CPU* c, u32 the_toy) {
    const u32 kind = toy::kind(the_toy), number = toy::number(the_toy);
    if (kind == toy::VEHICLE && call_game(c, ROUTINE_VEHICLE_TYPE, number)) return true;
    return kind == toy::POWERUP || crates::toy_place(kind, number) != crates::NOT_IN_BATTLE;
}

void names_from_disc(CPU* c) {
    const u32 name_room = (NAMES_AT_LEAST + mem_read32(PLACED_VEHICLES) * NAMES_A_VEHICLE) * NAME_BYTES;
    u32 name = battle_storage::take(name_room);
    const battle_storage::ForAWhile memory;
    const u32 file = names_file();
    u32 text = load_disc_file(file, battle_storage::ABOVE);
    split_lines(text, disc_file_size(file));
    for (u32 number = 0; number < mem_read32(TOY_COUNT); number++) {
        text = after_text(text);
        const u32 the_toy = numbered(number);
        if (!can_come(c, the_toy)) continue;
        toy::name.set(the_toy, name);
        copy_text(name, text);
        name += NAME_BYTES;
    }
}

// ---------------------------------------------------------------- telling a name
const u32 NAMES_TOLD = ra(0x800C0498u);            // -> the name to be shown: as a hint, and of what was picked up
enum : u32 { AS_HINT = 0, AS_PICKED_UP = 1 };
const u32 HINT_SINCE = ra(0x800C045Cu);            // the battle's clock when that hint came
const u32 BATTLE_CLOCK = ra(0x800C048Cu);          // in steps
constexpr u32 HEART = 62, AMMUNITION = 63;         // toys nobody needs to be told of

bool is_told(u32 the_toy) {
    if (!setup::story(MATCH_SETUP)) return false;
    if (toy::name_shown(the_toy) && toy::kind(the_toy) != toy::POWERUP) return false;   // a power-up each time
    const u32 row = toy::row(the_toy);
    return row != HEART && row != AMMUNITION;
}

// The file of toys: how many there are, then a row for each
namespace toy_file {
inline constexpr Field<u32> count{0};
inline constexpr u32 ROWS = 4;
}
namespace toy_row {
inline constexpr u32 SIZE = 12;
inline constexpr Field<u32> kind{0}, number{4};    // as a toy's
inline constexpr Field<u16> picture{8};
}

void toy_from_row(u32 the_toy, u32 number, u32 row) {
    constexpr u32 NOT_ONE = 2;                     // what the file has where a power-up has no number
    const u32 kind = toy_row::kind(row), of_kind = toy_row::number(row);
    toy::row.set(the_toy, number);
    toy::kind.set(the_toy, kind);
    toy::number.set(the_toy, kind == toy::POWERUP && of_kind == NOT_ONE ? 0 : of_kind);
    toy::picture.set(the_toy, toy_row::picture(row));
    toy::name.set(the_toy, 0);
    toy::name_shown.set(the_toy, 0);
}

} // namespace

void read(CPU* c, u32 file) {
    CPU with_file = *c;                            // weapon_set_toys still takes it from there
    with_file.r[4] = file;
    weapon_set_toys(&with_file);
    const u32 count = toy_file::count(file);
    const u32 toys = battle_storage::take(count * toy::SIZE);
    mem_write32(TOYS, toys);
    for (u32 number = 0; number < count; number++)
        toy_from_row(toys + number * toy::SIZE, number, file + toy_file::ROWS + number * toy_row::SIZE);
    mem_write32(TOY_COUNT, count);
}

u32 numbered(u32 row) { return mem_read32(TOYS) + row * toy::SIZE; }

// The pictures of the power-ups come after nine others
void choose_icons() {
    constexpr u16 PICTURES_BEFORE = 9;
    for (u32 number = 0; number < mem_read32(TOY_COUNT); number++) {
        const u32 the_toy = numbered(number);
        if (toy::kind(the_toy) != toy::POWERUP) continue;
        const u16 picture = toy::picture(the_toy);
        toy::icon.set(the_toy, (u16)(picture + PICTURES_BEFORE));
        if (picture == toy::NO_PICTURE) toy::picture.set(the_toy, 0);
    }
}

// The toy with the number in unit_type::alike looks like the unit's own
void share_icons() {
    constexpr s16 NO_TOY = -1;
    constexpr u32 FIRST_PASSED_OVER = 3, LAST_PASSED_OVER = 4;   // the game does not look at these two
    for (u32 pile = 0; pile < GAME_TOYS_OF_BATTLE + battle_toys_more(); pile++) {
        if (pile >= FIRST_PASSED_OVER && pile <= LAST_PASSED_OVER) continue;
        const u32 given = mem_read32(battle_toy(TOYS_OF_BATTLE + pile * 4));
        if (!given || toy::kind(given) != toy::BUDDY) continue;
        const s32 alike = unit_type::alike(mem_read32(UNIT_TYPES + toy::number(given) * 4));
        if (alike == NO_TOY) continue;
        for (u32 number = 0; number < mem_read32(TOY_COUNT); number++) {
            const u32 the_toy = numbered(number);
            if (toy::number(the_toy) != (u32)alike) continue;
            toy::picture.set(the_toy, toy::picture(given));
            toy::icon.set(the_toy, toy::icon(given));
        }
    }
}

void read_names(CPU* c) {
    if (setup::story(MATCH_SETUP)) names_from_disc(c);
    weapon_set_names_end(c);
}

void tell_name(u32 the_toy, bool as_hint) {
    if (!is_told(the_toy)) return;
    toy::name_shown.set(the_toy, 1);
    mem_write32(NAMES_TOLD + (as_hint ? AS_HINT : AS_PICKED_UP) * 4, toy::name(the_toy));
    if (as_hint) mem_write32(HINT_SINCE, mem_read32(BATTLE_CLOCK));
}

u32 find(u32 kind, u32 number) {
    for (u32 place = mem_read32(TOY_COUNT); place-- > 0;) {
        const u32 the_toy = numbered(place);
        if (toy::kind(the_toy) == kind && toy::number(the_toy) == number) return the_toy;
    }
    return 0;
}

} // namespace toys

namespace lists {
// ---------------------------------------------------------------- still called by their addresses (recomp/lists.inc)
void toys_read(CPU* c) { toys::read(c, c->r[4]); }                     // ENG 80073FE4
u32 toy_numbered(CPU* c) { return toys::numbered((u16)c->r[4]); }      // ENG 8007409C
void toys_choose_icons(CPU*) { toys::choose_icons(); }                 // ENG 800740BC
void toys_share_icons(CPU*) { toys::share_icons(); }                   // ENG 800741A0
void toys_read_names(CPU* c) { toys::read_names(c); }                  // ENG 800742E8
void toy_tell_name(CPU* c) { toys::tell_name(c->r[4], c->r[5] != 0); } // ENG 800744E8
u32 toy_find(CPU* c) { return toys::find(c->r[4], c->r[5]); }          // ENG 80074584
} // namespace lists
