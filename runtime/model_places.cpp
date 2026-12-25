// model_places.cpp - room for the models of a custom level with many things on it.
// Everything drawn as a model (the map's trees and houses, vehicles, turrets, buddies, crates...) holds one of 290
// places of 12 bytes, and the game's own maps have at most 63 things. The routine that gives a place (ENG 800ADA68)
// does not look whether there is one left: past the last it returned addresses out of whatever memory comes after its
// list, the same one to two vehicles (a turret was drawn as the snowmobile that came later) or one inside the game's
// code. On a custom level the places and the lists that go with them are in the port's own RAM, and there are more.
#include "rec.h"
#include "region.h"

namespace {
const u32 POOL = ra(0x800BD974u);     // places in all, in use, the first in use, then -> three lists of u16, one a
const u32 NEXT = 12, PREVIOUS = 16, FREE = 20;   // place each: the next in use, the one before, the free ones
const u32 PLACES = ra(0x800BE724u);   // -> the places
const u32 GAME_PLACES = ra(0x800BD98Cu), PLACE_SIZE = 12;
} // namespace

void model_places() {
    mem_write32(PLACES, pack_on() ? MODEL_PLACES : GAME_PLACES);
    if (!pack_on()) return;
    const u32 lists = MODEL_PLACES + MODEL_PLACE_COUNT * PLACE_SIZE, list = MODEL_PLACE_COUNT * 2;
    for (u32 a = MODEL_PLACES; a < lists + 3 * list; a += 4) mem_write32(a, 0);
    mem_write32(POOL, MODEL_PLACE_COUNT);
    mem_write32(POOL + NEXT, lists);
    mem_write32(POOL + PREVIOUS, lists + list);
    mem_write32(POOL + FREE, lists + 2 * list);
    for (u32 i = 0; i < MODEL_PLACE_COUNT; i++) mem_write16(lists + 2 * list + 2 * i, (u16)i);
}
