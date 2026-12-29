// lists_toys.cpp - the rewrite, family OURS_LISTS: the table of toys, all that a crate can hold: power-ups, vehicles, weapons and
// Buddies (game_records.h, toy). It is read from the disc as a battle is loaded; here each toy gets its icon.
//
// Each function here stands for one of the game's (recomp/lists.inc) and leaves the same memory.
#include "toys.h"
#include "game/battle/crates/crates.h"
#include "game/battle/memory/battle_storage.h"
#include "game/battle/weapons/weapon_routines.h"
#include "game/battle/memory/lists.h"
#include "game/recompiled/region.h"
#include "game/battle/models/types.h"

namespace toys {
namespace {

const u32 TOY_COUNT = ra(0x800BC328u), TOYS = ra(0x800BC32Cu);   // how many there are, -> the first (toy)
const u32 TOYS_OF_BATTLE = ra(0x8011A328u);        // -> those that the crates of this battle give, 0 none; the rest by battle_toy()
constexpr u32 GAME_TOYS_OF_BATTLE = 18;
const u32 UNIT_TYPES = ra(0x80119B00u);            // -> each type of unit (unit_type)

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
u32 toy_find(CPU* c) { return toys::find(c->r[4], c->r[5]); }          // ENG 80074584
} // namespace lists
