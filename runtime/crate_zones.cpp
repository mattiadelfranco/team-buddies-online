// crate_zones.cpp - the crate zones of a custom level with settings of its own ("zones", cdrom.cpp zones_levels) drop
// their crates as often as the settings say. The game's own code (GAME 800E7C24 runs a zone each tick, 800E798C drops)
// makes fewer of them, in four ways that the recompiler's patches change here, on those levels only:
// - a crate that finds no room (`max` waiting, or 40 on the map) was lost and the next one came an interval later: it
//   now waits and falls as soon as there is room;
// - a crate falling on another one knocked it away and often broke it: it now falls on a free cell of the zone;
// - with 40 crates on the map the red ones, the more frequent, took every place that came free: a blue one that waits
//   goes first;
// - with an `end`, the crates were at most (end - start) / rate, those at the start among them, and the last five came
//   slower and slower: only the time stops them now.
#include "rec.h"
#include "region.h"
#include <cstdlib>

namespace {
const u32 CRATES = ra(0x80113BA8u);  // the pool: u32 +4 in use, +8 the last one taken, +12 its links (u16 each), then the crates
const u32 CRATE = 24, CRATE_SIZE = 240, CRATE_PLACES = 45;   // s16 +8 x, +12 z; +192 its size, 2 bits a side (x, up, z)
const u32 ZONE_COUNT = ra(0x80117790u), ZONES = ra(0x80117794u), ZONE_SIZE = 76;   // u16; u32 the list
// a zone, two of each but the cells: u16 +16 max, +20 waiting, u32 +24 the cells, u16 +28 their count, +42 ticks to
// the next crate, u32 +48 running
const u32 RED = 0, BLUE = 1;
const u32 MAP_CRATES = 40;           // the game drops none with this many on the map
const int CELL = 256;                // a crate is as wide as a cell

bool s_own;

int middle(u32 v) { return ((int)v - 64) * CELL + CELL / 2; }

bool cell_free(u32 cell) {
    const int x = middle(cell & 0x7Fu), z = middle(cell >> 7);
    const u32 links = mem_read32(CRATES + 12);
    u32 k = mem_read32(CRATES + 8);
    for (u32 n = 0; n < CRATE_PLACES && k < CRATE_PLACES; n++, k = mem_read16(links + 2 * k)) {
        const u32 at = CRATES + CRATE + k * CRATE_SIZE, size = mem_read16(at + 192);
        const int wide = (int)((size & 3u) > (size >> 4 & 3u) ? size & 3u : size >> 4 & 3u);   // a stack may be turned
        const int reach = (wide + 1) * CELL / 2;
        if (abs((s16)mem_read16(at + 8) - x) < reach && abs((s16)mem_read16(at + 12) - z) < reach) return false;
    }
    return true;
}

u32 cell_at(u32 zone, u32 i) { return mem_read16(mem_read32(zone + 24) + 2 * i); }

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
    if (below_max(zone, stream) && mem_read32(CRATES + 4) + ahead < MAP_CRATES) {
        const u32 n = mem_read16(zone + 28);
        for (u32 i = 0; i < n; i++)
            if (cell_free(cell_at(zone, i))) return 0;
    }
    return 1;   // the game takes one off and asks again at the next tick
}

u32 zone_cell(u32 zone, u32 cell) {
    if (!s_own || cell_free(cell)) return cell;
    const u32 n = mem_read16(zone + 28);
    u32 first = 0;
    while (first < n && cell_at(zone, first) != cell) first++;
    for (u32 i = 1; i < n; i++) {
        const u32 other = cell_at(zone, (first + i) % n);
        if (cell_free(other)) return other;
    }
    return cell;
}
