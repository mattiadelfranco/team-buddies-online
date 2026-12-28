// lists_places.cpp - the rewrite, family OURS_LISTS: lists of numbered places. Whatever a battle has several of (units, crates,
// shots, vehicles, effects ...) is kept in a row of records, and a list like these says which of the records are in use. It
// has three rows of u16, a number for each place (game_records.h, game_list): two link the places in use to each other, the
// third holds the free ones, the next to be taken at number `used`. So a place is taken or given back at once, however
// many there are.
//
// The rows of all lists are cut one after the other from one store, taken from the memory as the battle is loaded.
//
// Each routine here stands for one of the game's (recomp/lists.inc) and leaves the same memory.
#include "lists.h"
#include "game/recompiled/region.h"

namespace lists {
namespace {

const u32 ROUTINE_TAKE_MEMORY = ra(0x8003D44Cu);   // (bytes, at which end, its name) -> where it is
const u32 ROUTINE_TRIM_MEMORY = ra(0x8003D68Cu);   // (what was taken last, bytes): it gives back what is beyond those
constexpr u32 FIRST_END = 0;
const u32 STORE_NAME = ra(0x800535ACu);            // the text the game calls the store by

const u32 STORE = ra(0x800BE830u);                 // -> the store
const u32 STORE_NEXT = ra(0x800BE828u);            // -> what of it is not given out yet
const u32 STORE_LEFT = ra(0x800BE82Cu);            // for how many places there still is room; the game never looks
const u32 STORE_USED = ra(0x800BE824u);            // how many places have theirs

constexpr u32 ROW_ENTRY = 2;                       // bytes a place has in each row
constexpr u32 ENTRIES = 3 * ROW_ENTRY;             // and in all three

u32 entry(const Field<u32>& row, u32 list, u32 place) { return row(list) + place * ROW_ENTRY; }

} // namespace

void lay_out_list(u32 list, u32 places) {
    game_list::places.set(list, places);
    const u32 rows = places ? mem_read32(STORE_NEXT) : 0;
    game_list::next_row.set(list, rows);
    game_list::previous_row.set(list, rows + places * ROW_ENTRY);
    game_list::free_row.set(list, rows + 2 * places * ROW_ENTRY);
    if (places) {
        mem_write32(STORE_NEXT, rows + places * ENTRIES);
        mem_write32(STORE_LEFT, mem_read32(STORE_LEFT) - places);
        mem_write32(STORE_USED, mem_read32(STORE_USED) + places);
    }
    for (u32 place = 0; place < places; place++) mem_write16(entry(game_list::free_row, list, place), (u16)place);
    game_list::used.set(list, 0);
    game_list::first.set(list, game_list::END);
}

void forget_rows_of(u32 list) {
    game_list::next_row.set(list, 0);
    game_list::previous_row.set(list, 0);
    game_list::free_row.set(list, 0);
}

u32 take(u32 list) {
    const u32 used = game_list::used(list);
    const u32 place = mem_read16(entry(game_list::free_row, list, used));
    const u32 old_first = game_list::first(list);
    game_list::used.set(list, used + 1);
    mem_write16(entry(game_list::next_row, list, place), (u16)old_first);
    mem_write16(entry(game_list::previous_row, list, place), (u16)game_list::END);
    if (old_first != game_list::END) mem_write16(entry(game_list::previous_row, list, old_first), (u16)place);
    game_list::first.set(list, place);
    return place;
}

void give_back(u32 list, u32 place) {
    const u32 previous = mem_read16(entry(game_list::previous_row, list, place));
    const u32 next = mem_read16(entry(game_list::next_row, list, place));
    const u32 used = game_list::used(list) - 1;
    game_list::used.set(list, used);
    mem_write16(entry(game_list::free_row, list, used), (u16)place);
    if (next != game_list::END) mem_write16(entry(game_list::previous_row, list, next), (u16)previous);
    if (previous != game_list::END) mem_write16(entry(game_list::next_row, list, previous), (u16)next);
    else game_list::first.set(list, next);
}

// ENG 80074834 (a list): forget_rows_of
void forget_rows(CPU* c) { forget_rows_of(c->r[4]); }

// ENG 80074870 (how many places): takes the store with room for the rows of so many
void store_begin(CPU* c) {
    const u32 places = c->r[4];
    const u32 store = call_game(c, ROUTINE_TAKE_MEMORY, places * ENTRIES, FIRST_END, STORE_NAME);
    mem_write32(STORE, store);
    mem_write32(STORE_NEXT, store);
    mem_write32(STORE_LEFT, places);
    mem_write32(STORE_USED, 0);
}

// ENG 800748D4 (): all lists are laid out; the memory goes back that none of them has asked for
void store_trim(CPU* c) { call_game(c, ROUTINE_TRIM_MEMORY, mem_read32(STORE), mem_read32(STORE_USED) * ENTRIES); }

// ENG 8007490C (a list, how many places): lay_out_list
void lay_out(CPU* c) {
    const u32 list = c->r[4], places = c->r[5];
    lay_out_list(list, places);
}

// ENG 800749C4 (a list) -> the place taken
u32 take_place(CPU* c) { return take(c->r[4]); }

// ENG 80074A34 (a list, a place in use)
void give_back_place(CPU* c) {
    const u32 list = c->r[4], place = c->r[5];
    give_back(list, place);
}

} // namespace lists
