// battle_toys.cpp - a custom level's battle with more toys and more kinds of vehicles than the game's lists hold.
//
// Toys. The game keeps what a battle's crates can give in a list of 18 pointers. The piles of a pad of 3 x 3 squares add
// 13 places (big_pad.cpp), and the toys of hidden crates that find none of the 18 free (hidden_toys.cpp) the ones up to
// 64: the patches of the loops that go through the list ask here how many there are and where each one is.
//
// Kinds. From the toys and the placed vehicles the game makes three lists on its stack, never looking whether they are
// full: the kinds of vehicles (GAME 800F6B44, 8 places), of weapons (80103DF0, 40) and of shots (80107214, 40). In a
// battle with more than they are made for they are in the port's RAM; in any other one they stay where the game has them.
#include <algorithm>
#include <vector>
#include "game/battle/crates/big_pad_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"

namespace {
const u32 TOYS = ra(0x80117E94u), GAME_TOYS = 18;        // the game's list: a pointer to each toy's record, 0 none
const u32 MORE_TOYS_COUNT = MORE_TOYS;                   // the toys after the pads' ones: how many
const u32 MORE_TOYS_LIST = MORE_TOYS + 4;                // ... and a pointer to each one's record

const u32 PLACED_COUNT = ra(0x800BB408u);                // the vehicles placed on the map (placed_tank.cpp): how many
const u32 PLACED_LIST = ra(0x800BB410u);                 // ... and a pointer to their records
const u32 PLACED_BYTES = 8, PLACED_KIND = 6;

const u32 STACK_VEHICLES = 8, STACK_WEAPONS = 12;        // toys that the lists on the game's stack are sure to hold
const u32 LIST_IN_FRAME = 16;                            // where each of the three lists is in its routine's stack frame
} // namespace

u32 battle_toys_more() { return big_pad_more() + mem_read32(MORE_TOYS_COUNT); }

u32 battle_toy(u32 address) {
    const u32 game_end = TOYS + 4 * GAME_TOYS;
    if (address < game_end) return address;
    const u32 past = address - game_end;
    const u32 pads = 4 * big_pad_more();
    return past < pads ? BIG_PAD_TOYS + past : MORE_TOYS_LIST + past - pads;
}

u32 toy_built_by(u32 item) { return mem_read32(battle_toy(TOYS + 4 * (item - 1))); }

void battle_toys_clear() {
    while (mem_read32(MORE_TOYS_COUNT)) battle_toys_drop();
}

bool battle_toys_add(u32 toy) {
    if (GAME_TOYS + battle_toys_more() >= BATTLE_TOYS) return false;
    const u32 count = mem_read32(MORE_TOYS_COUNT);
    mem_write32(MORE_TOYS_LIST + 4 * count, toy);
    mem_write32(MORE_TOYS_COUNT, count + 1);
    return true;
}

void battle_toys_drop() {
    const u32 last = mem_read32(MORE_TOYS_COUNT) - 1;
    mem_write32(MORE_TOYS_LIST + 4 * last, 0);
    mem_write32(MORE_TOYS_COUNT, last);
}

// counted as the game's loaders do: every place of the list, twice the same toy too, then each kind of placed vehicle
// that is not there yet
u32 battle_toys_of(u32 toy_class) {
    std::vector<u32> kinds;
    const u32 places = GAME_TOYS + battle_toys_more();
    for (u32 i = 0; i < places; i++) {
        const u32 record = mem_read32(battle_toy(TOYS + 4 * i));
        if (record && toy::kind(record) == toy_class) kinds.push_back(toy::number(record));
    }
    if (toy_class != toy::VEHICLE) return (u32)kinds.size();
    const u32 placed = mem_read16(PLACED_COUNT), list = mem_read32(PLACED_LIST);
    for (u32 i = 0; i < placed; i++) {
        const u32 kind = mem_read16(list + i * PLACED_BYTES + PLACED_KIND);
        if (std::find(kinds.begin(), kinds.end(), kind) == kinds.end()) kinds.push_back(kind);
    }
    return (u32)kinds.size();
}

u32 battle_list(u32 frame) {
    const bool long_one = battle_toys_of(toy::VEHICLE) > STACK_VEHICLES || battle_toys_of(toy::WEAPON) > STACK_WEAPONS;
    return long_one ? BATTLE_LIST - LIST_IN_FRAME : frame;
}
