// map_size.cpp - maps of other sizes than the game's 64 x 64 tiles. The game's level loader reads the size from the
// terrain's file and lays its grids out by it, but the rest of its code has 64 (and 65 corners, 128 half-tiles, 16384
// units from the middle to the edge) written in. The recompiler's patches (recomp/map_size.inc) put the names of
// rec.h in the place of those numbers; here is where they get their values, at each level's load.
// A map is W x H tiles, each a multiple of 8 from 16 to 120, centred on the world's 0. 120 is the most: a place is
// 16 bits, 512 units a tile. Everything here comes from the level's own file: the same on every machine.
#include "rec.h"
#include "psx.h"

u32 g_map_w = 64, g_map_h = 64;
static const u32 SECT_BYTES = 108;

// ENG 800A7FBC, the terrain's parser, at its entry: the .PND file ("PSM0", models, objects, then the corners a
// row at +8 and the rows of them at +10, one more than the tiles). Custom levels were checked when they were picked
// (tbmap_level.cpp); anything else than a size the code can run is played as 64 x 64, as the game would.
void map_size_level(u32 terrain_file) {
    const u32 w = (u32)mem_read16(terrain_file + 8) - 1, h = (u32)mem_read16(terrain_file + 10) - 1;
    const bool ok = w >= 16 && w <= 120 && h >= 16 && h <= 120 && !(w & 7) && !(h & 7);
    if (!ok) plog("map size: a terrain of %u x %u tiles is played as 64 x 64\n", w, h);
    g_map_w = ok ? w : 64;
    g_map_h = ok ? h : 64;
    view_blocks::set_each(false);
    view_blocks::forget_all_views();
    if (!MAP_BIG) return;
    plog("map size: %u x %u tiles\n", g_map_w, g_map_h);
    // the sectors as the game's own 64 are left by ENG 8006C32C, which ran just before: its number, nothing in it
    for (u32 i = 0; i < MAP_NS; i++) {
        for (u32 o = 0; o < SECT_BYTES; o += 4) mem_write32(MAP_SECT_BIG + i * SECT_BYTES + o, 0);
        mem_write32(MAP_SECT_BIG + i * SECT_BYTES, i);
    }
}

// ENG 8006C32C, which empties the game's own table of sectors before a level is loaded: until the terrain says
// otherwise the map is the game's size
void map_size_reset() { g_map_w = g_map_h = 64; }

// ENG 8006E238 walks the sectors a ray crosses and tests each once: its 64 bits of "done" are two registers
static u32 s_ray[8];
void map_ray_reset() {
    for (u32& w : s_ray) w = 0;
}
bool map_ray_seen(u32 sector) {
    sector &= 255;
    const bool seen = s_ray[sector >> 5] >> (sector & 31) & 1;
    s_ray[sector >> 5] |= 1u << (sector & 31);
    return seen;
}
