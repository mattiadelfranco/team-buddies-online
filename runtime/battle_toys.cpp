// battle_toys.cpp - a custom level's battle with more toys and more kinds of vehicles than the game's lists hold.
//
// Toys. The game keeps what a battle's crates can give in a list of 18 pointers. The piles of a pad of 3 x 3 squares add
// 13 places (big_pad.cpp), and the toys of hidden crates that find none of the 18 free (hidden_toys.cpp) the ones up to
// 64: the patches of the loops that go through the list ask here how many there are and where each one is.
//
// Kinds. From the toys and the placed vehicles the game makes three lists on its stack, never looking whether they are
// full: the kinds of vehicles (GAME 800F6B44, 8 places), of weapons (80103DF0, 40) and of shots (80107214, 40). In a
// battle with more than they are made for they are in the port's RAM; in any other one they stay where the game has them.
//
// Memory. Each model is a block of the game's memory, and what its allocator (SYS 8003D44C) knows of the blocks from the
// bottom up is a list of 150, most of them taken before the first vehicle: past those it gave no more memory, and the
// battle stayed a black screen. The ones after are in the port's RAM.
//
// Pictures. What is left of the console's limits is the room for the models' pictures: 152 in the game's table (SYS
// 80040BE4), whose count comes right after it in memory, and the pages of the video memory before the ones that hold the
// battle's words ("GO!"). A model whose picture finds no room gets one that is there already.
#include <algorithm>
#include <vector>
#include "psx.h"
#include "rec.h"
#include "region.h"

namespace {
const u32 TOYS = ra(0x80117E94u), GAME_TOYS = 18;        // the game's list: a pointer to each toy's record, 0 none
const u32 TOY_CLASS = 4, TOY_INDEX = 8;                  // in a toy's record: what it is, and which one of those
const u32 CLASS_VEHICLE = 1, CLASS_WEAPON = 2;
const u32 MORE_TOYS_COUNT = MORE_TOYS;                   // the toys after the pads' ones: how many
const u32 MORE_TOYS_LIST = MORE_TOYS + 4;                // ... and a pointer to each one's record

const u32 PLACED_COUNT = ra(0x800BB408u);                // the vehicles placed on the map (placed_tank.cpp): how many
const u32 PLACED_LIST = ra(0x800BB410u);                 // ... and a pointer to their records
const u32 PLACED_BYTES = 8, PLACED_KIND = 6;

const u32 STACK_VEHICLES = 8, STACK_WEAPONS = 12;        // toys that the lists on the game's stack are sure to hold
const u32 LIST_IN_FRAME = 16;                            // where each of the three lists is in its routine's stack frame

const u32 BLOCKS = ra(0x80046F70u) + 8, BLOCK_BYTES = 16, GAME_BLOCKS = 150;   // the allocator's list from the bottom up
const u32 BLOCKS_END = BLOCKS + GAME_BLOCKS * BLOCK_BYTES;

const u32 PICTURES = ra(0x80049964u), PICTURE_BYTES = 24, GAME_PICTURES = 152;   // the table of the pictures loaded
const u32 PICTURE_WIDTH = 12, PICTURE_HEIGHT = 14;       // in a picture's record; the width in words of 4 pixels
const u32 PICTURE_COUNT = ra(0x8004CCD8u);
const u32 PICTURE_FINDS_ROOM = 2;                        // the loader's flag: anywhere, not where the file says
const u32 PAGES_TAKEN = ra(0x8004A684u), PAGE_ROOM = 20; // pages of 32 x 128 words, 12 in a row; the words are in the 21st on
const u32 NEXT_QUARTER = ra(0x8004A688u);                // the next free quarter (16 x 64) of the pages already taken
const u32 NEXT_SIXTEENTH = ra(0x8004A68Cu);              // the next free piece of 8 x 32 of the quarters already taken
const u32 NONE_FREE = 0xFFFF;

const u32 TIM_FLAGS = 4, TIM_HAS_COLOURS = 8, TIM_FIRST_BLOCK = 8;   // of a picture's file (TIM)
const u32 TIM_WIDTH = 8, TIM_HEIGHT = 10;                // in its block of pixels

u32 picture_at(u32 number) { return PICTURES + number * PICTURE_BYTES; }

// has the video memory room for one more picture of this size?
bool picture_fits(u32 width, u32 height) {
    if (mem_read16(PICTURE_COUNT) >= GAME_PICTURES) return false;
    if (width <= 8 && height <= 32 && mem_read16(NEXT_SIXTEENTH) != NONE_FREE) return true;
    if (width <= 16 && height <= 64 && mem_read16(NEXT_QUARTER) != NONE_FREE) return true;
    return mem_read8(PAGES_TAKEN) < PAGE_ROOM;
}
} // namespace

u32 battle_toys_more() { return big_pad_more() + mem_read32(MORE_TOYS_COUNT); }

u32 battle_toy(u32 address) {
    const u32 game_end = TOYS + 4 * GAME_TOYS;
    if (address < game_end) return address;
    const u32 past = address - game_end;
    const u32 pads = 4 * big_pad_more();
    return past < pads ? BIG_PAD_TOYS + past : MORE_TOYS_LIST + past - pads;
}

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
        const u32 toy = mem_read32(battle_toy(TOYS + 4 * i));
        if (toy && mem_read32(toy + TOY_CLASS) == toy_class) kinds.push_back(mem_read16(toy + TOY_INDEX));
    }
    if (toy_class != CLASS_VEHICLE) return (u32)kinds.size();
    const u32 placed = mem_read16(PLACED_COUNT), list = mem_read32(PLACED_LIST);
    for (u32 i = 0; i < placed; i++) {
        const u32 kind = mem_read16(list + i * PLACED_BYTES + PLACED_KIND);
        if (std::find(kinds.begin(), kinds.end(), kind) == kinds.end()) kinds.push_back(kind);
    }
    return (u32)kinds.size();
}

u32 battle_list(u32 frame) {
    const bool long_one = battle_toys_of(CLASS_VEHICLE) > STACK_VEHICLES || battle_toys_of(CLASS_WEAPON) > STACK_WEAPONS;
    return long_one ? BATTLE_LIST - LIST_IN_FRAME : frame;
}

u32 memory_block(u32 address) {
    return address < BLOCKS_END ? address : MORE_BLOCKS + (address - BLOCKS_END);
}

u32 battle_picture(u32 found, u32 tim, u32 flags) {
    if (found || !(flags & PICTURE_FINDS_ROOM)) return found;
    const bool colours = mem_read32(tim + TIM_FLAGS) & TIM_HAS_COLOURS;
    const u32 pixels = tim + TIM_FIRST_BLOCK + (colours ? mem_read32(tim + TIM_FIRST_BLOCK) : 0);   // after the block of colours
    const u32 width = mem_read16(pixels + TIM_WIDTH), height = mem_read16(pixels + TIM_HEIGHT);
    if (picture_fits(width, height)) return 0;
    // the last one of the same size: most likely another vehicle's, and the model's corners stay inside it
    u32 other = mem_read16(PICTURE_COUNT) - 1;
    while (other > 0 && (mem_read16(picture_at(other) + PICTURE_WIDTH) != width || mem_read16(picture_at(other) + PICTURE_HEIGHT) != height)) other--;
    plog("no room for one more picture of a model: picture %u in its place\n", other);
    return picture_at(other);
}
