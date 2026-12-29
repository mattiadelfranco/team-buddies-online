// turret_kit.cpp - a turret built from crates is carried and placed by hand.
// A pile whose recipe gives a turret (a custom level's "crates"; none of the game's own recipes does) would leave it
// standing on the pad. Built by a player it comes out packed instead: the kit, a crate drawn as the turret in small,
// already in the hands of the buddy who broke the pile (hands that hold something break no pile). The game's own
// controls carry it, put it down and lift it, and it stacks with no other crate. Broken anywhere, by anyone, it is the
// turret. The computer's buddies build theirs in place, but take a kit they find as any crate: broken on their pad, it
// is theirs. With no room for one more crate the turret stands on the pad.
// Where a turret stands: on the ground, clear of crates, vehicles and the map's own things (turret_place). The
// computer's go around the pad, never on it, so the pad stays free for its next piles.
// A turret from a crate fights for the team that broke the crate: the game gives a team only to the ones placed on the
// map, and one without shoots at everybody, its builder first.
// The kit is a crate of the game's pool; its flags (+184) hold what is in it, in bits a red crate leaves unused.
#include "game/battle/crates/big_pad_routines.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/pad_table.h"
#include "game/console/psx.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include <cstring>

namespace {
const u32 TOYS = ra(0x80117E94u);         // per item a pointer to its record, 0 none: +4 class, +8 index in the class
const u32 TOY_ITEMS = 18, CLASS_VEHICLE = 1, FIRST_TURRET = 30, TURRETS_END = 46;
const u32 CRATE_TURN = 24, CRATE_FLAGS = 184;  // its rotation, a 3x3 matrix of s16, 4096 = 1
const u32 BLACK = 0x80;                     // of the flags; bits 12-21: a hidden crate's item (never with a kit's bit)
const u32 KIT = 0x400000, KIT_ITEM = 12, KIT_ITEM_BITS = 0x1Fu << KIT_ITEM;   // the item plus 1
const u32 UNIT_CONTROL = 768, BY_PLAYER = 1;
const u32 VEHICLE_TYPE = 424, TYPE_KIND = 296, KIND_TURRET = 8, TURRET_TEAM = 568;
const u32 UNIT_HOLDS = 572, UNIT_VEHICLE = 808;
const u32 VEHICLE_MODELS = ra(0x800BE56Cu) + 4 * 3;  // -> per vehicle the s16 index of its record, -1 not loaded
const u32 MODEL_RECORDS = ra(0x800BE0E4u), RECORD_MODEL = 36;
const u32 MODEL_COUNT = 2, MODEL_PARTS = 8, PART_SIZE = 116;
const int KIT_SCALE = 2458;                    // the turret's size as a kit, 4096 = its own: about a crate's

const u32 CRATE_SIZE = 240, CRATE_KIND = 192;    // kind 0: a free place
const u32 CRATE_STATE = 80, CRATE_CARRIED = 8;
const u32 VEHICLES = ra(0x8011736Cu), VEHICLE_POOL = ra(0x80117EF4u);  // +8 the first, +12 -> per vehicle the next; -> the
const u32 LAST = 0xFFFF;                                               // vehicles
const u32 THINGS = ra(0x800BB40Cu), THING_COUNT = ra(0x800BE000u), THING_SIZE = 244;   // the map's houses, trees...
const u32 X = 8, Z = 12;                       // of all of these, s16; their body:
const u32 BODY_SHAPE = 120, BOX = 3, BODY_WIDTH = 152, BODY_DEPTH = 156;   // not a box: the radius at +156
const u32 PAD_X = 184, PAD_WIDTH = 188;
const u32 ZONE_MAP = ra(0x800BB3F8u);          // -> squares of 256 units, 2 x 2 a tile, a byte each: 0 to 2 plain
const u32 PLAIN_END = 3;                      // ground, then water; 0x10: no unit goes there
const int TURRET_HALF = 131, LEVEL = 128;      // half a turret's width; how much higher or lower than its centre a ring may be
const u32 TEAM_TURRETS = 3;                    // a computer's team has at most these: with the original limits a battle has room for 18 vehicles in all

const u32 GAME_NEW_CRATE = ra(0x800E2280u);    // a place in the pool, 0: as many crates as there can be
const u32 GAME_INIT_CRATE = ra(0x800E423Cu);   // a0 = the place
const u32 GAME_CRATE_HELD = ra(0x800E4438u);   // a0 = a crate, a1 = the unit that takes it
const u32 ENG_ATTACH = ra(0x800725A4u);        // a0 = a unit, a1 = what it holds
const u32 ENG_VIEW_MATRIX = ra(0x800AF148u);   // a0 = turn and place, a1 = room for them as the camera sees them, a2 = and the light
const u32 ENG_DRAW_PART = ra(0x800947F4u);     // a0 = a model, a1 = its part, a2 = a pose (0: its own), a3 = 2, then those two
const u32 ENG_GROUND = ra(0x800A91BCu);        // a0 = a place: the ground's height there

bool is_turret(u32 toy) {
    if (!toy || mem_read32(toy + 4) != CLASS_VEHICLE) return false;
    const u32 v = mem_read32(toy + 8);
    return v >= FIRST_TURRET && v < TURRETS_END;
}

u32 call(CPU* c, RecFn fn, u32 a0, u32 a1) {
    c->r[4] = a0;
    c->r[5] = a1;
    c->r[31] = ra(0x800E4B20u);
    fn(c);
    return c->r[2];
}

// the model of the turret toy builds, 0: not loaded
u32 turret_model(u32 toy) {
    const u32 list = mem_read32(VEHICLE_MODELS);
    const s16 at = list ? (s16)mem_read16(list + 2 * mem_read32(toy + 8)) : -1;
    const u32 record = at < 0 ? 0 : mem_read32(MODEL_RECORDS + 4 * at);
    return record ? mem_read32(record + RECORD_MODEL) : 0;
}

// the kit with item's turret, in the hands of who; false: they are not free, or no room for one more crate
bool make_kit(CPU* c, u32 item, u32 who) {
    if (mem_read32(who + UNIT_HOLDS) || mem_read32(who + UNIT_VEHICLE)) return false;
    const RecFn create = rec_lookup(GAME_NEW_CRATE), init = rec_lookup(GAME_INIT_CRATE),
                held = rec_lookup(GAME_CRATE_HELD), attach = rec_lookup(ENG_ATTACH);
    if (!create || !init || !held || !attach) return false;
    const u32 at = call(c, create, 0, 0), kit = at ? call(c, init, at, 1) : 0;
    if (!kit) return false;
    mem_write32(kit + CRATE_FLAGS, KIT | (item + 1) << KIT_ITEM);
    mem_write32(who + UNIT_HOLDS, kit);           // from here as the game gives a new buddy its crate
    call(c, held, kit, who);
    call(c, attach, who, kit);
    return true;
}

int at16(u32 a) { return (s16)mem_read16(a); }
int far(int a, int b) { return a < b ? b - a : a - b; }

// a turret at x, z would stand in e, a crate, a vehicle or a thing of the map
bool touches(u32 e, int x, int z) {
    const bool box = mem_read32(e + BODY_SHAPE) == BOX;
    const int w = at16(e + (box ? BODY_WIDTH : BODY_DEPTH)), d = at16(e + BODY_DEPTH);
    return far(at16(e + X), x) < TURRET_HALF + (box ? w / 2 : w) && far(at16(e + Z), z) < TURRET_HALF + (box ? d / 2 : d);
}

// no crate (but the one that opens and those in somebody's hands), vehicle or thing of the map at x, z
bool is_clear(u32 opens, int x, int z) {
    const u32 crates = crates_at(), places = crates_most();
    for (u32 i = 0; i < places; i++) {
        const u32 e = crates + i * CRATE_SIZE;
        if (e != opens && mem_read16(e + CRATE_KIND) && !(mem_read32(e + CRATE_STATE) & CRATE_CARRIED) && touches(e, x, z)) return false;
    }
    for (u32 i = mem_read32(VEHICLES + 8); i != LAST; i = mem_read16(mem_read32(VEHICLES + 12) + 2 * i))
        if (touches(mem_read32(VEHICLE_POOL) + i * vehicle_size(), x, z)) return false;
    for (u32 i = 0, n = mem_read16(THING_COUNT); i < n; i++)
        if (touches(mem_read32(THINGS) + i * THING_SIZE, x, z)) return false;
    return true;
}

bool on_pad(u32 pad, int x, int z, int margin) {
    const int w = at16(pad + PAD_WIDTH) / 2, d = at16(pad + PAD_WIDTH + 2) / 2;
    return far(at16(pad + PAD_X) + w, x) < w + margin && far(at16(pad + PAD_X + 2) + d, z) < d + margin;
}

bool plain(int x, int z) {
    const int columns = (int)MAP_W * 2, rows = (int)MAP_H * 2;   // 128 x 128 on the game's own maps
    const int column = (x + (int)MAP_HX) >> 8, row = (z + (int)MAP_HZ) >> 8;
    return column >= 0 && column < columns && row >= 0 && row < rows &&
           mem_read8(mem_read32(ZONE_MAP) + (u32)(row * columns + column)) < PLAIN_END;
}

int ground(CPU* c, u32 at, int x, int z) {     // at: room for a place, left with x, z and the height there
    mem_write16(at, (u16)x);
    mem_write16(at + 4, (u16)z);
    const int y = (s16)call(c, rec_lookup(ENG_GROUND), at, 0);
    mem_write16(at + 2, (u16)y);
    return y;
}

// at becomes the first good place of a ring of eight around x, z: none lies straight or at 45 degrees from there, where
// the ways to a base run. Good: plain ground all the way from x, z, level with it, clear and on no pad
bool ring(CPU* c, u32 at, u32 opens, int x, int z, int step) {
    static const int RING[8][2] = {{5, 2}, {-5, 2}, {-2, -5}, {2, 5}, {5, -2}, {-2, 5}, {-5, -2}, {2, -5}};
    const int y = ground(c, at, x, z);
    for (const int* r : RING) {
        const int px = x + r[0] * step, pz = z + r[1] * step;
        bool good = true;
        for (int k = 1; good && k <= 16; k++) good = plain(x + r[0] * step * k / 16, z + r[1] * step * k / 16);
        for (int k = 0; good && k < 4; k++) good = plain(px + (k & 1 ? TURRET_HALF : -TURRET_HALF), pz + (k & 2 ? TURRET_HALF : -TURRET_HALF));
        for (u32 k = 0, n = pads_in_battle(); good && k < n; k++) good = !on_pad(pad_at(k), px, pz, TURRET_HALF);
        if (good && is_clear(opens, px, pz) && far(ground(c, at, px, pz), y) <= LEVEL) return true;
    }
    return false;
}

u32 turrets_of(u32 team) {
    u32 n = 0;
    for (u32 i = mem_read32(VEHICLES + 8); i != LAST; i = mem_read16(mem_read32(VEHICLES + 12) + 2 * i)) {
        const u32 v = mem_read32(VEHICLE_POOL) + i * vehicle_size();
        n += mem_read32(mem_read32(v + VEHICLE_TYPE) + TYPE_KIND) == KIND_TURRET && mem_read16(v + TURRET_TEAM) == team;
    }
    return n;
}

// at: room for the place of the turret that comes out of crate, broken by who; false: a computer's, and there is none
bool find_place(CPU* c, u32 at, u32 crate, u32 who) {
    const int x = at16(crate + X), z = at16(crate + Z);
    if (who && mem_read32(who + UNIT_CONTROL) != BY_PLAYER) {
        const u32 its_team = unit::team(who), pad = team::pad(its_team);
        if (!turret_room(its_team)) return false;
        if (pad && on_pad(pad, x, z, TURRET_HALF)) {
            const int px = at16(pad + PAD_X) + at16(pad + PAD_WIDTH) / 2, pz = at16(pad + PAD_X + 2) + at16(pad + PAD_WIDTH + 2) / 2;
            return ring(c, at, crate, px, pz, 256) || ring(c, at, crate, px, pz, 352);
        }
    }
    if (is_clear(crate, x, z)) ground(c, at, x, z);
    else if (!ring(c, at, crate, x, z, 80) && !ring(c, at, crate, x, z, 128) && !ring(c, at, crate, x, z, 176))
        for (u32 i = 0; i < 6; i += 2) mem_write16(at + i, mem_read16(crate + X + i));   // nowhere: up where it was
    return true;
}
} // namespace

bool turret_toy(u32 toy) { return is_turret(toy); }
bool turret_room(u32 a_team) { return turrets_of(team::number(a_team)) < TEAM_TURRETS; }
bool turret_kit(u32 crate) { return (mem_read32(crate + CRATE_FLAGS) & KIT) != 0; }

// a crate is broken, its flags read: a kit opens as the game's black crates do, wherever it is
u32 turret_kit_open(u32 crate, u32 flags) {
    if (!(flags & KIT)) return flags;
    mem_write32(crate + CRATE_FLAGS, flags | BLACK);
    return flags | BLACK;
}

// ... the item a black crate holds
u32 turret_kit_item(u32 crate, u32 item) {
    const u32 flags = mem_read32(crate + CRATE_FLAGS);
    return flags & KIT ? ((flags & KIT_ITEM_BITS) >> KIT_ITEM) - 1 : item;
}

// ... and its toy is about to come out; who broke it, 0 nobody. true: it was a player's turret, now packed
bool turret_kit_pack(CPU* c, u32 crate, u32 toy, u32 who) {
    if (!is_turret(toy) || !who || mem_read32(who + UNIT_CONTROL) != BY_PLAYER) return false;
    if (mem_read32(crate + CRATE_FLAGS) & BLACK) return false;
    u32 item = 0;
    while (item < TOY_ITEMS + big_pad_more() && mem_read32(big_pad_toy(TOYS + 4 * item)) != toy) item++;
    if (item == TOY_ITEMS + big_pad_more()) return false;
    u32 r[32];
    memcpy(r, c->r, sizeof r);
    const u32 hi = c->hi, lo = c->lo;
    const bool made = make_kit(c, item, who);
    memcpy(c->r, r, sizeof r);
    c->hi = hi;
    c->lo = lo;
    return made;
}

// ... or it stands: place, where the toy would come out, is changed to one on the ground with nothing in it, written at
// sp + 16, free by now. false: a computer's turret with no place left; the crate gives what a loose one does
bool turret_place(CPU* c, u32 crate, u32 toy, u32 who, u32& place) {
    const u32 at = c->r[29] + 16;
    if (!is_turret(toy) || !rec_lookup(ENG_GROUND)) return true;
    u32 r[32];
    memcpy(r, c->r, sizeof r);
    const u32 hi = c->hi, lo = c->lo;
    const bool found = find_place(c, at, crate, who);
    memcpy(c->r, r, sizeof r);
    c->hi = hi;
    c->lo = lo;
    if (found) place = at;
    return found;
}

// a crate is drawn: s1 = it, a0 = its place. A kit is drawn as its turret, made smaller the way the game makes the
// parachute of black crates bigger. true: done, s0 = what the game's drawing of a model leaves there
bool turret_kit_draw(CPU* c) {
    const u32 crate = c->r[17], pos = c->r[4];
    if (!turret_kit(crate)) return false;
    const u32 toy = mem_read32(big_pad_toy(TOYS + 4 * turret_kit_item(crate, 0))), model = is_turret(toy) ? turret_model(toy) : 0;
    const RecFn view = rec_lookup(ENG_VIEW_MATRIX), draw = rec_lookup(ENG_DRAW_PART);
    if (!model || !view || !draw) return false;
    const u32 sp = c->r[29], seen = sp - 72, light = sp - 40;   // two matrices: 9 s16 of turn, the place at +20
    c->r[29] = sp - 96;
    for (u32 i = 0; i < 18; i += 2) mem_write16(seen + i, mem_read16(crate + CRATE_TURN + i));
    for (u32 i = 0; i < 3; i++) mem_write32(seen + 20 + 4 * i, (u32)(s32)(s16)mem_read16(pos + 2 * i));
    c->r[6] = light;
    call(c, view, seen, seen);
    for (u32 i = 0; i < 18; i += 2) mem_write16(seen + i, (u16)((s16)mem_read16(seen + i) * KIT_SCALE / 4096));
    for (u32 i = 0, n = mem_read16(model + MODEL_COUNT); i < n; i++) {
        c->r[6] = 0;
        c->r[7] = 2;
        mem_write32(sp - 96 + 16, seen);
        mem_write32(sp - 96 + 20, light);
        call(c, draw, model, mem_read32(model + MODEL_PARTS) + PART_SIZE * i);
    }
    c->r[29] = sp;
    c->r[16] = 7;
    return true;
}

// a vehicle came out of a crate: v0 = it (0: none), s2 = who broke the crate (0: nobody)
void turret_team(CPU* c) { turret_joins(c->r[2], c->r[18]); }
void turret_joins(u32 turret, u32 who) {
    if (!turret || !who || mem_read32(mem_read32(turret + VEHICLE_TYPE) + TYPE_KIND) != KIND_TURRET) return;
    mem_write16(turret + TURRET_TEAM, team::number(unit::team(who)));
}
