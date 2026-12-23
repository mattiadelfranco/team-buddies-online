// hidden_toys.cpp - a custom level's own toys in its hidden crates ("hidden" in its manifest: one per record of the
// PLD's block 8). The game's record picks one of ten places of the battle's list of toys: the map's own two, and what
// some piles of crates build. The list has 18 places and the loaders of the models (vehicles GAME 800F46B0, weapons
// GAME 80101958) go through all of them, so the level's toys go to the places no battle fills, and the reader of the
// hidden crates (ENG 8006F124) takes them from there. A toy the crates build already needs no place of its own.
// The black crates that a rule of the mission script drops pick from the same ten places.
#include <algorithm>
#include <vector>
#include "psx.h"
#include "rec.h"
#include "region.h"

const std::vector<int>* pack_hidden();   // cdrom.cpp: the picked level's, null when it has none
std::vector<u8> pack_script(u32 mission);   // cdrom.cpp: a mission's script, the picked level's own or the disc's

namespace {
const u32 TOYS = ra(0x80117E94u), TOYS_PLACES = 18;      // a pointer to each toy's record, 0 none
const u32 TOY_RECORDS = ra(0x800BC32Cu), TOY_BYTES = 24; // TOYS.BIN's records: +4 class, +8 index in the class
const u32 SECTIONS = ra(0x800BE004u), HIDDEN = 8;        // the level's PLD: blocks' offsets; u32 count, 8 bytes each (+6 the pick)
const u32 MISSION = ra(0x8004B394u) + 16;                // the battle's mission, in the match setup
const u32 PLACED_COUNT = ra(0x800BB408u), PLACED_LIST = ra(0x800BB410u);   // the placed vehicles (placed_tank.cpp)
const u32 CLASS_VEHICLE = 1, CLASS_BUDDY = 3;
const u32 MAP_OWN = 3;                                   // the map's own two toys: places 3 and 4, picks 0 and 1
const u32 FREE[] = {11, 14, 15, 16, MAP_OWN, MAP_OWN + 1};
const u32 MAX_VEHICLES = 8;                              // GAME 800F46B0 lists them in an array of 8: with 9 no battle starts

u32 block() {
    const u32 pld = mem_read32(SECTIONS);
    return pld + mem_read32(pld + HIDDEN);
}
u32 toy_record(int id) { return mem_read32(TOY_RECORDS) + (u32)id * TOY_BYTES; }

int place_of(u32 toy) {
    for (u32 i = 0; i < TOYS_PLACES; i++)
        if (mem_read32(TOYS + 4 * i) == toy) return (int)i;
    return -1;
}

// Does a rule of the mission script drop a crate with one of the map's own two toys? The script is loaded after the
// toys' models, so it is read here from the file: at +0x28 the number of records and of start actions (4 bytes each,
// from +0x38), then the records. One that doesn't read as that counts as a yes: the toys stay.
bool rules_pick_map_own(const std::vector<u8>& d) {
    auto word = [&](size_t o) -> u32 { return o + 4 <= d.size() ? d[o] | d[o + 1] << 8 | d[o + 2] << 16 | (u32)d[o + 3] << 24 : 0; };
    auto byte = [&](size_t o) -> u32 { return o < d.size() ? d[o] : 0; };
    if (d.size() < 0x38) return true;
    const u32 records = word(0x28) & 0xFFFFu;
    size_t at = 0x38 + 4 * (size_t)(word(0x28) >> 16);
    for (u32 r = 0; r < records; r++) {
        if (at + 4 > d.size()) return true;
        u64 words;   // the record's size
        const auto list = [&](u32 off) -> u64 { const u32 n = word(at + off); return n == 0xFFFFFFFFu ? 0 : n; };   // -1: any
        const auto few = [&](u32 off) -> u64 { const u32 n = byte(at + off); return n == 0xFFu ? 0 : n; };
        switch (word(at)) {
        case 1: {   // a rule: its lists one after the other, the crates (x, z, 0, pick) after seven others
            const u64 before = 7 + 2 * few(8) + 2 * few(11) + 4 * few(10) + few(12) + 2 * few(13) + 2 * few(14);
            for (u64 i = 0; i < few(15); i++) {
                const u64 pick = at + 4 * (before + 4 * i + 3);
                if (pick + 4 > d.size() || word((size_t)pick) < 2) return true;
            }
            words = before + 4 * few(15) + few(16) + few(17) + 2 * few(18) + few(19) + 4 * list(0x18);
            break;
        }
        case 2: case 9: words = 4; break;
        case 3: words = 12 + 2 * list(0x10) + 2 * list(0x14) + 4 * list(0x18) + 2 * list(0x24) + list(0x2c); break;
        case 4: case 11: words = 5; break;
        case 5: case 6: case 13: case 14: case 15: words = 4 + few(4) + few(5) + few(6) + list(0xc); break;
        case 7: words = 2 + 4 * list(4); break;
        case 8: words = 7 + list(4) + list(8); break;
        case 10: words = 9; break;
        case 12: words = 3 + 2 * (u64)(word(at + 4) >> 16) + list(8); break;
        default: return true;
        }
        if (words * 4 > d.size() - at) return true;
        at += (size_t)words * 4;
    }
    return false;
}

// the vehicles the battle loads, as the game counts them: every place of the list, then each kind placed on the map
// that isn't there yet
u32 vehicles() {
    std::vector<u32> list;
    for (u32 i = 0; i < TOYS_PLACES; i++) {
        const u32 toy = mem_read32(TOYS + 4 * i);
        if (toy && mem_read32(toy + 4) == CLASS_VEHICLE) list.push_back(mem_read16(toy + 8));
    }
    const u32 n = mem_read16(PLACED_COUNT), at = mem_read32(PLACED_LIST);
    for (u32 i = 0; i < n; i++) {
        const u32 v = mem_read16(at + 8 * i + 6);
        bool in = false;
        for (u32 l : list) in |= l == v;
        if (!in) list.push_back(v);
    }
    return (u32)list.size();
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
        if (kinds.size() < MAX_VEHICLES) { kinds.push_back(v); continue; }
        plog("placed vehicle %u: no room for kind %u with these toys, kind %u instead\n", i + 1, v, kinds.back());
        mem_write16(at, (u16)kinds.back());
    }
}
} // namespace

void hidden_toys() {
    const std::vector<int>* own = pack_hidden();
    if (!own) { fit_placed(); return; }
    const u32 at = block(), n = mem_read32(at);
    // the map's own two take a place each, and a vehicle's when they are one: only when a crate still picks them, a
    // hidden one or one that a rule drops
    bool map_own = rules_pick_map_own(pack_script(mem_read16(MISSION)));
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
        if (slot == TOYS_PLACES) { plog("hidden crate %u: no place left for toy %d\n", i + 1, id); continue; }
        mem_write32(TOYS + 4 * slot, toy);
        if (kind == CLASS_VEHICLE && vehicles() > MAX_VEHICLES) {
            plog("hidden crate %u: toy %d left out, the battle has %u vehicles already\n", i + 1, id, MAX_VEHICLES);
            mem_write32(TOYS + 4 * slot, 0);
        }
    }
}

u32 hidden_toy_place(u32 rec, u32 place) {
    const std::vector<int>* own = pack_hidden();
    if (!own) return place;
    const u32 i = (rec - block() - 4) / 8;
    if (i < own->size() && (*own)[i] >= 0) {
        const int p = place_of(toy_record((*own)[i]));
        if (p >= 0) return (u32)p;
    }
    return place < TOYS_PLACES && mem_read32(TOYS + 4 * place) ? place : 0;   // one left out: what its record says, else what a crate builds
}
