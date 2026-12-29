// crate_zones.cpp - the crate zones of a custom level with settings of its own ("zones", custom_levels.cpp zones_levels) drop
// their crates as often as the settings say. The game's own code (GAME 800EA0F0 runs a zone each tick, 800E9E58 drops; ours: crates_zones.cpp)
// makes fewer of them, in three ways that the recompiler's patches change here, on those levels only:
// - a crate that finds no room (`max` waiting, or 40 on the map, 195 with the extended limits) was lost and the next one
//   came an interval later: it now waits and falls as soon as there is room;
// - with so many crates on the map the red ones, the more frequent, took nearly every place that came free: a blue one
//   that waits goes first;
// - with an `end`, the crates were at most (end - start) / rate, those at the start among them, and the last five came
//   slower and slower: only the time stops them now.
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "game/battle/memory/game_records.h"
#include "crate_routines.h"

namespace {
const u32 CRATES_IN_USE = ra(0x80113BACu);
const u32 ZONE_COUNT = ra(0x80117790u);           // u16
const u32 ZONES = ra(0x80117794u);                // the address of the first zone
const u32 RED = 0, BLUE = 1;                      // a zone's colours

bool s_own;

bool has_room(u32 zone, u32 colour) { return zone::waiting(zone, colour) < zone::most(zone, colour); }

u32 blue_ones_due() {
    const u32 count = mem_read16(ZONE_COUNT);
    const u32 first_zone = mem_read32(ZONES);
    u32 due = 0;
    for (u32 i = 0; i < count; i++) {
        const u32 zone = first_zone + i * zone::SIZE;
        const bool its_time = zone::dropping(zone, BLUE) && !zone::steps_left(zone, BLUE);
        if (its_time && has_room(zone, BLUE)) due++;
    }
    return due;
}
} // namespace

void zones_own(bool own) { s_own = own; }

u32 zone_budget(u32 budget) { return s_own ? 0xFFFFFFFFu : budget; }

u32 zone_wait(u32 zone, u32 colour, u32 ticks) {
    if (!s_own || ticks) return ticks;
    const u32 ahead = colour == RED ? blue_ones_due() : 0;
    if (has_room(zone, colour) && mem_read32(CRATES_IN_USE) + ahead < crates_dropped_most()) return 0;
    return 1;   // the game takes one off and asks again at the next tick
}
