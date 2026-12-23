// crate_zones.cpp - the crate zones of a custom level with settings of its own ("zones", cdrom.cpp zones_levels) drop
// their crates as often as the settings say. The game's own code (GAME 800E7C24 runs a zone each tick, 800E798C drops)
// makes fewer of them, in three ways that the recompiler's patches change here, on those levels only:
// - a crate that finds no room (`max` waiting, or 40 on the map) was lost and the next one came an interval later: it
//   now waits and falls as soon as there is room;
// - with 40 crates on the map the red ones, the more frequent, took nearly every place that came free: a blue one that
//   waits goes first;
// - with an `end`, the crates were at most (end - start) / rate, those at the start among them, and the last five came
//   slower and slower: only the time stops them now.
#include "rec.h"
#include "region.h"

namespace {
const u32 CRATES_IN_USE = ra(0x80113BACu);
const u32 ZONE_COUNT = ra(0x80117790u), ZONES = ra(0x80117794u), ZONE_SIZE = 76;   // u16; u32 the list
// a zone, two of each: u16 +16 max, +20 waiting, +42 ticks to the next crate, u32 +48 running
const u32 RED = 0, BLUE = 1;
const u32 MAP_CRATES = 40;           // the game drops none with this many on the map

bool s_own;

bool below_max(u32 zone, u32 stream) { return mem_read16(zone + 20 + 2 * stream) < mem_read16(zone + 16 + 2 * stream); }

u32 blue_ones_due() {
    const u32 n = mem_read16(ZONE_COUNT), list = mem_read32(ZONES);
    u32 due = 0;
    for (u32 i = 0; i < n; i++) {
        const u32 zone = list + i * ZONE_SIZE;
        due += mem_read32(zone + 48 + 4 * BLUE) && !mem_read16(zone + 42 + 2 * BLUE) && below_max(zone, BLUE);
    }
    return due;
}
} // namespace

void zones_own(bool own) { s_own = own; }

u32 zone_budget(u32 budget) { return s_own ? 0xFFFFFFFFu : budget; }

u32 zone_wait(u32 zone, u32 stream, u32 ticks) {
    if (!s_own || ticks) return ticks;
    const u32 ahead = stream == RED ? blue_ones_due() : 0;
    if (below_max(zone, stream) && mem_read32(CRATES_IN_USE) + ahead < MAP_CRATES) return 0;
    return 1;   // the game takes one off and asks again at the next tick
}
