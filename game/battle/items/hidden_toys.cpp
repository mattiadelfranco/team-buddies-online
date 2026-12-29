// hidden_toys.cpp - a custom level's own toys in its hidden crates ("hidden" in its manifest: one per record of the
// PLD's block 8). The game's record picks one of ten places of the battle's list of toys: the map's own two, and what
// some piles of crates build. The list has 18 places and the loaders of the models (vehicles GAME 800F46B0, weapons
// GAME 80101958) go through all of them, so the level's toys go to the places no battle fills, and the reader of the
// hidden crates (ENG 8006F124) takes them from there. A toy the crates build already needs no place of its own.
// The black crates that a rule of the mission script drops pick from the same ten places.
#include <algorithm>
#include <vector>
#include "game/console/psx.h"
#include "game/data/custom_levels.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "game/battle/rules/script_file.h"
#include "item_routines.h"

namespace {
const u32 TOYS = ra(0x80117E94u), TOYS_PLACES = 18;      // a pointer to each toy's record, 0 none
const u32 TOY_RECORDS = ra(0x800BC32Cu), TOY_BYTES = 24; // TOYS.BIN's records: +4 class, +8 index in the class
const u32 SECTIONS = ra(0x800BE004u), HIDDEN = 8;        // the level's PLD: blocks' offsets; u32 count, 8 bytes each (+6 the pick)
const u32 MISSION = ra(0x8004B394u) + 16;                // the battle's mission, in the match setup
const u32 PLACED_COUNT = ra(0x800BB408u), PLACED_LIST = ra(0x800BB410u);   // the placed vehicles (placed_tank.cpp)
const u32 CLASS_VEHICLE = 1, CLASS_WEAPON = 2, CLASS_BUDDY = 3;
const u32 MAP_OWN = 3;                                   // the map's own two toys: places 3 and 4, picks 0 and 1
const u32 FREE[] = {11, 14, 15, 16, MAP_OWN, MAP_OWN + 1};

// what the level says of each hidden crate, nullptr: nothing
const std::vector<int>* toys_of_level() {
    const tbmap::Map* const level = custom_levels::picked();
    return level && !level->hidden.empty() ? &level->hidden : nullptr;
}

u32 block() {
    const u32 pld = mem_read32(SECTIONS);
    return pld + mem_read32(pld + HIDDEN);
}
u32 toy_record(int id) { return mem_read32(TOY_RECORDS) + (u32)id * TOY_BYTES; }

int place_of(u32 toy) {
    for (u32 i = 0; i < TOYS_PLACES + battle_toys_more(); i++)
        if (mem_read32(battle_toy(TOYS + 4 * i)) == toy) return (int)i;
    return -1;
}

// Does a rule of the mission script drop a crate with one of the map's own two toys? The script is loaded after the
// toys' models, so it is read here from the file. One that doesn't read as a script counts as a yes: the toys stay.
bool rules_pick_map_own(const ScriptFile& script) {
    const size_t CRATE = 16, PICK = 12;      // a crate's bytes, and where in them its pick is
    bool map_own = false;
    const bool readable = script.each_rule([&](size_t rule) {
        const ScriptFile::List crates = script.crates(rule);
        for (u32 i = 0; i < crates.count; i++) map_own |= script.word(crates.at + CRATE * i + PICK) < 2;
    });
    return map_own || !readable;
}

// The host can choose toys the level's maker did not count on: a placed vehicle of a kind there is no room for becomes
// one the battle has anyway
void fit_placed() {
    std::vector<u32> kinds;
    for (u32 i = 0; i < TOYS_PLACES; i++) {
        const u32 toy = mem_read32(TOYS + 4 * i);
        if (toy && mem_read32(toy + 4) == CLASS_VEHICLE) kinds.push_back(mem_read16(toy + 8));
    }
    const u32 n = mem_read16(PLACED_COUNT), list = mem_read32(PLACED_LIST);
    for (u32 i = 0; i < n; i++) {
        const u32 at = list + 8 * i + 6, v = mem_read16(at);
        if (std::find(kinds.begin(), kinds.end(), v) != kinds.end()) continue;
        if (kinds.size() < BATTLE_VEHICLES) { kinds.push_back(v); continue; }
        plog("placed vehicle %u: no room for kind %u with these toys, kind %u instead\n", i + 1, v, kinds.back());
        mem_write16(at, (u16)kinds.back());
    }
}
} // namespace

void hidden_toys() {
    const std::vector<int>* own = toys_of_level();
    if (!own) { fit_placed(); return; }
    const u32 at = block(), n = mem_read32(at);
    // the map's own two take a place each, and a vehicle's when they are one: only when a crate still picks them, a
    // hidden one or one that a rule drops
    bool map_own = rules_pick_map_own(ScriptFile::of_mission(mem_read16(MISSION)));
    for (u32 i = 0; i < n && i < 255; i++)
        map_own |= (i >= own->size() || (*own)[i] < 0) && mem_read16(at + 4 + 8 * i + 6) < 2;
    if (!map_own)
        for (u32 i = 0; i < 2; i++) mem_write32(TOYS + 4 * (MAP_OWN + i), 0);
    fit_placed();
    for (u32 i = 0; i < n && i < own->size(); i++) {
        const int id = (*own)[i];
        if (id < 0) continue;
        const u32 toy = toy_record(id), kind = mem_read32(toy + 4);
        if (kind == CLASS_BUDDY) { plog("hidden crate %u: toy %d is a buddy, which the game leaves out\n", i + 1, id); continue; }
        if (place_of(toy) >= 0) continue;
        u32 slot = TOYS_PLACES;
        for (u32 f : FREE)
            if (slot == TOYS_PLACES && !mem_read32(TOYS + 4 * f)) slot = f;
        if (slot < TOYS_PLACES) mem_write32(TOYS + 4 * slot, toy);
        else if (!battle_toys_add(toy)) { plog("hidden crate %u: no place left for toy %d\n", i + 1, id); continue; }
        const u32 most = kind == CLASS_VEHICLE ? BATTLE_VEHICLES : BATTLE_WEAPONS;
        if ((kind == CLASS_VEHICLE || kind == CLASS_WEAPON) && battle_toys_of(kind) > most) {
            plog("hidden crate %u: toy %d left out, the battle has %u of its class already\n", i + 1, id, most);
            if (slot < TOYS_PLACES) mem_write32(TOYS + 4 * slot, 0);
            else battle_toys_drop();
        }
    }
}

u32 hidden_toy_place(u32 rec, u32 place) {
    const std::vector<int>* own = toys_of_level();
    if (!own) return place;
    const u32 i = (rec - block() - 4) / 8;
    if (i < own->size() && (*own)[i] >= 0) {
        const int p = place_of(toy_record((*own)[i]));
        if (p >= 0) return (u32)p;
    }
    return place < TOYS_PLACES && mem_read32(TOYS + 4 * place) ? place : 0;   // one left out: what its record says, else what a crate builds
}
