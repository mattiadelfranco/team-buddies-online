// model_places.cpp - room for the things of a custom level with many of them; the game's own maps have at most 63.
// Everything drawn as a model (the map's trees and houses, vehicles, turrets, buddies, crates...) holds one of 290
// places of 12 bytes, and everything that something else may watch, to be told when it goes, one of 480. The routines
// that give a place (ENG 800ADA68, 80074CC0) do not look whether there is one left. Past the last model's place the game
// returned addresses out of whatever memory comes after its list, the same one to two vehicles (a turret was drawn as
// the snowmobile that came later) or one inside the game's code; past the last of the others it wrote over the tables
// that follow. On a custom level, and in a battle with the extended limits, the places and the lists that go with them are in the port's own RAM, and there are more.
#include "game/console/custom_level_routines.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "model_routines.h"

namespace {
// a pool of places: how many, how many in use, the first in use, then -> three lists of u16, one a place each: the
// next in use, the one before, the free ones
const u32 NEXT = 12, PREVIOUS = 16, FREE = 20;
const u32 MODELS = ra(0x800BD974u);
const u32 PLACES = ra(0x800BE724u);   // -> the models' places
const u32 GAME_PLACES = ra(0x800BD98Cu), PLACE_SIZE = 12;
const u32 WATCHED = ra(0x800B7C8Cu);
// a word a place: -> the thing, who watches it, whom it watches
const u32 TABLES[3] = {ra(0x800BE834u), ra(0x800BEFB4u), ra(0x800BF734u)};

// count empty places of size bytes at places, their three lists after them
void lay_out(u32 pool, u32 places, u32 count, u32 size) {
    const u32 lists = places + count * size, list = count * 2;
    for (u32 a = places; a < lists + 3 * list; a += 4) mem_write32(a, 0);
    mem_write32(pool, count);
    mem_write32(pool + NEXT, lists);
    mem_write32(pool + PREVIOUS, lists + list);
    mem_write32(pool + FREE, lists + 2 * list);
    for (u32 i = 0; i < count; i++) mem_write16(lists + 2 * list + 2 * i, (u16)i);
}
} // namespace

void model_places() {
    mem_write32(PLACES, more_lists() ? MODEL_PLACES : GAME_PLACES);
    if (more_lists()) lay_out(MODELS, MODEL_PLACES, MODEL_PLACE_COUNT, PLACE_SIZE);
}

void watched_places() {
    if (more_lists()) lay_out(WATCHED, WATCHED_PLACES, WATCHED_COUNT, 4 * 3);
}

u32 watched_table(u32 table) {
    if (mem_read32(WATCHED) != WATCHED_COUNT) return table;   // the game's own, 480
    for (u32 i = 0; i < 3; i++)
        if (table == TABLES[i]) return WATCHED_PLACES + i * WATCHED_COUNT * 4;
    return table;
}
