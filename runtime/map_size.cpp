// map_size.cpp - maps of other sizes than the game's 64 x 64 tiles. The game's level loader reads the size from the
// terrain's file and lays its grids out by it, but the rest of its code has 64 (and 65 corners, 128 half-tiles, 16384
// units from the middle to the edge) written in. The recompiler's patches (recomp/map_size.inc) put the names of
// rec.h in the place of those numbers; here is where they get their values, at each level's load.
// A map is W x H tiles, each a multiple of 8 from 16 to 120, centred on the world's 0. 120 is the most: a place is
// 16 bits, 512 units a tile. Everything here comes from the level's own file: the same on every machine.
#include "rec.h"
#include "psx.h"

u32 g_map_w = 64, g_map_h = 64;
static const u32 SECT_BYTES = 108, VIS_WORDS = 8;

// ENG 800A7FBC, the terrain's parser, at its entry: a0 = the .PND file ("PSM0", models, objects, then the corners a
// row at +8 and the rows of them at +10, one more than the tiles). Custom levels were checked when they were picked
// (tbmap_level.cpp); anything else than a size the code can run is played as 64 x 64, as the game would.
void map_size_level(CPU* c) {
    const u32 w = (u32)mem_read16(c->r[4] + 8) - 1, h = (u32)mem_read16(c->r[4] + 10) - 1;
    const bool ok = w >= 16 && w <= 120 && h >= 16 && h <= 120 && !(w & 7) && !(h & 7);
    if (!ok) plog("map size: a terrain of %u x %u tiles is played as 64 x 64\n", w, h);
    g_map_w = ok ? w : 64;
    g_map_h = ok ? h : 64;
    if (!MAP_BIG) return;
    plog("map size: %u x %u tiles\n", g_map_w, g_map_h);
    // the sectors as the game's own 64 are left by ENG 8006C32C, which ran just before: its number, nothing in it
    for (u32 i = 0; i < MAP_NS; i++) {
        for (u32 o = 0; o < SECT_BYTES; o += 4) mem_write32(MAP_SECT_BIG + i * SECT_BYTES + o, 0);
        mem_write32(MAP_SECT_BIG + i * SECT_BYTES, i);
    }
    for (u32 i = 0; i < 2 * VIS_WORDS; i++) mem_write32(MAP_VIS + 4 * i, 0);
}

// ENG 8006C32C, which empties the game's own table of sectors before a level is loaded: until the terrain says
// otherwise the map is the game's size
void map_size_reset() { g_map_w = g_map_h = 64; }

// The blocks in view. ENG 800A75EC writes the mask a row of blocks after the other, a bit a block, and starts a new
// word every 4 rows of 8; here a word holds as many whole rows as fit, and there are as many words as the rows need.
static u32 vis_rows() { return 32u / MAP_BW; }
u32 map_vis_words() { return (MAP_BH + vis_rows() - 1) / vis_rows(); }
// the rows of the word that starts at this z (the last word can have fewer)
u32 map_vis_rows(u32 z) {
    const u32 done = (z + MAP_HZ) >> 12, left = done < MAP_BH ? MAP_BH - done : 1;
    return left < vis_rows() ? left : vis_rows();
}
u32 map_vis_any() {
    u32 any = 0;
    for (u32 i = 0; i < VIS_WORDS; i++) any |= mem_read32(MAP_VIS + 4 * i);
    return any;
}
void map_vis_union() {
    for (u32 i = 0; i < VIS_WORDS; i++) mem_write32(MAP_VIS_ALL + 4 * i, mem_read32(MAP_VIS_ALL + 4 * i) | mem_read32(MAP_VIS + 4 * i));
}
void map_vis_clear() {
    for (u32 i = 0; i < VIS_WORDS; i++) mem_write32(MAP_VIS_ALL + 4 * i, 0);
}
void map_vis_restore() {
    for (u32 i = 0; i < VIS_WORDS; i++) mem_write32(MAP_VIS + 4 * i, mem_read32(MAP_VIS_ALL + 4 * i));
}
u32 map_vis_count() {
    u32 n = 0;
    for (u32 i = 0; i < VIS_WORDS; i++)
        for (u32 w = mem_read32(MAP_VIS + 4 * i); w; w &= w - 1) n++;
    return n;
}
// the n-th block in view, from 0, as row * MAP_BW + column (ENG 800A9034 picks one at random)
u32 map_vis_nth(u32 n) {
    for (u32 i = 0; i < VIS_WORDS; i++) {
        const u32 w = mem_read32(MAP_VIS + 4 * i);
        for (u32 b = 0; b < 32; b++)
            if ((w >> b & 1) && !n--) return (i * vis_rows() + b / MAP_BW) * MAP_BW + b % MAP_BW;
    }
    return 0;
}
// ENG 8008E7E8: is the block of this place (x at +0, z at +4) in view
u32 map_vis_point(u32 place) {
    s32 bx = ((s32)(s16)mem_read16(place) + (s32)MAP_HX) >> 12, bz = ((s32)(s16)mem_read16(place + 4) + (s32)MAP_HZ) >> 12;
    bx = bx < 0 ? 0 : bx >= (s32)MAP_BW ? (s32)MAP_BW - 1 : bx;
    bz = bz < 0 ? 0 : bz >= (s32)MAP_BH ? (s32)MAP_BH - 1 : bz;
    return mem_read32(MAP_VIS + 4 * ((u32)bz / vis_rows())) >> ((u32)bz % vis_rows() * MAP_BW + (u32)bx) & 1;
}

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
