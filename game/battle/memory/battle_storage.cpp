// battle_storage.cpp - the memory for all that is loaded with a battle (battle_storage.h).
//
// Its state is in the game's memory, so that a battle that is kept, sent or played again has it too. Addresses here are
// without their highest bit, as the game's records have them.
#include "battle_storage.h"
#include "game_records.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"

namespace battle_storage {
namespace {

// What is known of an end: where it stands in the game's memory, its blocks and its marks in the port's
struct Pile {
    u32 state;                                    // storage_end
    u32 blocks, most_blocks;                      // storage_block, one after the other as they were taken
    u32 marks;                                    // marked_end
};
constexpr u32 MOST_BLOCKS_BELOW = 512, MOST_BLOCKS_ABOVE = 64, MOST_MARKS = 16;
constexpr u32 BLOCKS_BELOW = STORAGE_LISTS, BLOCKS_ABOVE = BLOCKS_BELOW + MOST_BLOCKS_BELOW * storage_block::SIZE;
constexpr u32 MARKS_BELOW = BLOCKS_ABOVE + MOST_BLOCKS_ABOVE * storage_block::SIZE, MARKS_ABOVE = MARKS_BELOW + MOST_MARKS * marked_end::SIZE;
static_assert(MARKS_ABOVE + MOST_MARKS * marked_end::SIZE <= STORAGE_LISTS + STORAGE_LISTS_BYTES, "the lists have no room");

const Pile FROM_BELOW = {ra(0x80046F70u), BLOCKS_BELOW, MOST_BLOCKS_BELOW, MARKS_BELOW};
const Pile FROM_ABOVE = {ra(0x80046D18u), BLOCKS_ABOVE, MOST_BLOCKS_ABOVE, MARKS_ABOVE};
const u32 FREE_BYTES = ra(0x8004949Cu);           // how much is between the two ends

const Pile& pile_of(End end) { return end == BELOW ? FROM_BELOW : FROM_ABOVE; }

constexpr u32 whole_words(u32 bytes) { return (bytes + 3) & ~3u; }

u32 last_block(const Pile& pile) { return pile.blocks + (storage_end::blocks(pile.state) - 1u) * storage_block::SIZE; }

void move_to(const Pile& pile, u32 address) {
    storage_end::at.set(pile.state, address);
    const Space space = free_space();
    mem_write32(FREE_BYTES, space.to - space.from);
}

// The console says at the start where the space for what is loaded begins and how large it is
void begin() {
    const u32 SPACE_BEGINS = ra(0x80031170u), SPACE_BYTES = ra(0x80031174u);
    constexpr u32 WITHOUT_HIGH_BITS = 0x00FFFFFF;
    const u32 from = mem_read32(SPACE_BEGINS) & WITHOUT_HIGH_BITS;
    for (const Pile& pile : {FROM_BELOW, FROM_ABOVE}) {
        storage_end::blocks.set(pile.state, 0);
        storage_end::marks.set(pile.state, 0);
    }
    move_to(FROM_BELOW, from);
    move_to(FROM_ABOVE, from + (mem_read32(SPACE_BYTES) & ~3u));
}

} // namespace

Space free_space() { return {storage_end::at(FROM_BELOW.state), storage_end::at(FROM_ABOVE.state)}; }

u32 take(u32 bytes, End end) {
    const Pile& pile = pile_of(end);
    const Space space = free_space();
    const u32 size = whole_words(bytes), count = storage_end::blocks(pile.state);
    if (!size) return 0;
    if (size > space.to - space.from || count == pile.most_blocks) {
        plog("battle storage: no room for %u bytes, %u are free, %u blocks are taken\n", size, space.to - space.from, count);
        return 0;
    }
    const u32 address = end == BELOW ? space.from : space.to - size;
    storage_end::blocks.set(pile.state, (u16)(count + 1));
    storage_block::address.set(last_block(pile), address);
    storage_block::bytes.set(last_block(pile), size);
    move_to(pile, end == BELOW ? address + size : address);
    return address;
}

u32 take_all_below() {
    const Space space = free_space();
    return take(space.to - space.from);
}

void keep_of_last(u32 bytes) {
    if (!storage_end::blocks(FROM_BELOW.state)) return;
    const u32 block = last_block(FROM_BELOW), size = whole_words(bytes ? bytes : 1);
    storage_block::bytes.set(block, size);
    move_to(FROM_BELOW, storage_block::address(block) + size);
}

void begin_last_at(u32 address) {
    if (!storage_end::blocks(FROM_ABOVE.state)) return;
    const u32 block = last_block(FROM_ABOVE), ends = storage_block::address(block) + storage_block::bytes(block);
    storage_block::address.set(block, address);
    storage_block::bytes.set(block, ends - address);
    move_to(FROM_ABOVE, address);
}

void give_back(u32 address, End end) {
    const Pile& pile = pile_of(end);
    if (!storage_end::blocks(pile.state) || storage_block::address(last_block(pile)) != address) return;
    move_to(pile, end == BELOW ? address : address + storage_block::bytes(last_block(pile)));
    storage_end::blocks.set(pile.state, (u16)(storage_end::blocks(pile.state) - 1));
}

void mark(End end) {
    const Pile& pile = pile_of(end);
    const u32 count = storage_end::marks(pile.state);
    if (count == MOST_MARKS) {
        plog("battle storage: no place for one more mark\n");
        return;
    }
    const u32 made = pile.marks + count * marked_end::SIZE;
    marked_end::at.set(made, storage_end::at(pile.state));
    marked_end::blocks.set(made, storage_end::blocks(pile.state));
    storage_end::marks.set(pile.state, (u16)(count + 1));
}

void back_to_mark(End end) {
    const Pile& pile = pile_of(end);
    const u32 count = storage_end::marks(pile.state);
    if (!count) return;
    const u32 last = pile.marks + (count - 1) * marked_end::SIZE;
    storage_end::marks.set(pile.state, (u16)(count - 1));
    storage_end::blocks.set(pile.state, marked_end::blocks(last));
    move_to(pile, marked_end::at(last));
}

} // namespace battle_storage

// ---------------------------------------------------------------- for the game's own routines
// Those that still read files, pictures and sounds, and the menus, come here in place of the game's (recomp/battle_storage.inc)
namespace {

using battle_storage::End;

constexpr u32 ONE_END = 0xFF;                     // they look at so much of the argument that says which end,
constexpr u32 FROM_THE_TOP = 1;                   // where this bit is the end,
constexpr u32 WHOLE_ADDRESS = 2;                  // and this one asks for an address with its highest bit

// Which end, when a routine takes no other number than 0 or 1
template <class Do> void at_end(u32 which, Do&& act) {
    if ((which & ONE_END) <= FROM_THE_TOP) act((End)(which & ONE_END));
}

} // namespace

// SYS 8003D3B4 (): nothing is taken any more. The console's fast memory is cleared with it
void storage_begin(CPU*) {
    battle_storage::begin();
    memset(g_scratch, 0, sizeof g_scratch);
}

// SYS 8003D44C (bytes, which end, a name that no one reads) -> the memory, 0 none
void storage_take(CPU* c) {
    const u32 which = c->r[5], address = battle_storage::take(c->r[4], (End)(which & FROM_THE_TOP));
    c->r[2] = address && which & WHOLE_ADDRESS ? address | 0x80000000u : address;
}

// SYS 8003D5C4 (memory, which end)
void storage_give_back(CPU* c) {
    at_end(c->r[5], [&](End end) { battle_storage::give_back(c->r[4], end); });
}

// SYS 8003D68C (the last memory from below, bytes)
void storage_keep_of_last(CPU* c) { battle_storage::keep_of_last(c->r[5]); }

// SYS 8003D6FC (the last memory from above, where it begins now)
void storage_begin_last_at(CPU* c) { battle_storage::begin_last_at(c->r[5]); }

// SYS 8003D754 and 8003D7B4 (which end)
void storage_mark(CPU* c) { at_end(c->r[4], battle_storage::mark); }
void storage_back_to_mark(CPU* c) { at_end(c->r[4], battle_storage::back_to_mark); }
