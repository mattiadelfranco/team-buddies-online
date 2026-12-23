// turret_kit.cpp - a turret built from crates is carried and placed by hand.
// A pile whose recipe gives a turret (a custom level's "crates"; none of the game's own recipes does) would leave it
// standing on the pad. Built by a player it comes out packed instead: the kit, a crate drawn as the turret in small,
// already in the hands of the buddy who broke the pile (hands that hold something break no pile). The game's own
// controls carry it, put it down and lift it, and it stacks with no other crate. Broken anywhere, by anyone, it is the
// turret. The computer's buddies build theirs in place, but take a kit they find as any crate: broken on their pad, it
// is theirs. With no room for one more crate the turret stands on the pad.
// A turret from a crate fights for the team that broke the crate: the game gives a team only to the ones placed on the
// map, and one without shoots at everybody, its builder first.
// The kit is a crate of the game's pool; its flags (+184) hold what is in it, in bits a red crate leaves unused.
#include "psx.h"
#include "rec.h"
#include "region.h"
#include <cstring>

namespace {
const u32 TOYS = ra(0x80117E94u);         // per item a pointer to its record, 0 none: +4 class, +8 index in the class
const u32 TOY_ITEMS = 18, CLASS_VEHICLE = 1, FIRST_TURRET = 30, TURRETS_END = 46;
const u32 CRATE_TURN = 24, CRATE_FLAGS = 184;  // its rotation, a 3x3 matrix of s16, 4096 = 1
const u32 BLACK = 0x80;                     // of the flags; bits 12-20: a hidden crate's item (never with a kit's bit)
const u32 KIT = 0x200000, KIT_ITEM = 12, KIT_ITEM_BITS = 0x1Fu << KIT_ITEM;   // the item plus 1
const u32 UNIT_CONTROL = 768, BY_PLAYER = 1, UNIT_TEAM = 792, TEAM_NUMBER = 52;
const u32 VEHICLE_TYPE = 424, TYPE_KIND = 296, KIND_TURRET = 8, TURRET_TEAM = 568;
const u32 UNIT_HOLDS = 572, UNIT_VEHICLE = 808;
const u32 VEHICLE_MODELS = ra(0x800BE56Cu) + 4 * 3;  // -> per vehicle the s16 index of its record, -1 not loaded
const u32 MODEL_RECORDS = ra(0x800BE0E4u), RECORD_MODEL = 36;
const u32 MODEL_COUNT = 2, MODEL_PARTS = 8, PART_SIZE = 116;
const int KIT_SCALE = 2458;                    // the turret's size as a kit, 4096 = its own: about a crate's

const u32 GAME_NEW_CRATE = ra(0x800E2280u);    // a place in the pool, 0: 45 crates already
const u32 GAME_INIT_CRATE = ra(0x800E423Cu);   // a0 = the place
const u32 GAME_CRATE_HELD = ra(0x800E4438u);   // a0 = a crate, a1 = the unit that takes it
const u32 ENG_ATTACH = ra(0x800725A4u);        // a0 = a unit, a1 = what it holds
const u32 ENG_VIEW_MATRIX = ra(0x800AF148u);   // a0 = turn and place, a1 = room for them as the camera sees them, a2 = and the light
const u32 ENG_DRAW_PART = ra(0x800947F4u);     // a0 = a model, a1 = its part, a2 = a pose (0: its own), a3 = 2, then those two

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
} // namespace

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

// ... and its toy is about to come out: s1 = the crate, s2 = the toy, s3 = who broke it.
// true: it was a player's turret, now packed
bool turret_kit_pack(CPU* c) {
    const u32 crate = c->r[17], toy = c->r[18], who = c->r[19];
    if (!is_turret(toy) || !who || mem_read32(who + UNIT_CONTROL) != BY_PLAYER) return false;
    if (mem_read32(crate + CRATE_FLAGS) & BLACK) return false;
    u32 item = 0;
    while (item < TOY_ITEMS && mem_read32(TOYS + 4 * item) != toy) item++;
    if (item == TOY_ITEMS) return false;
    u32 r[32];
    memcpy(r, c->r, sizeof r);
    const u32 hi = c->hi, lo = c->lo;
    const bool made = make_kit(c, item, who);
    memcpy(c->r, r, sizeof r);
    c->hi = hi;
    c->lo = lo;
    return made;
}

// a crate is drawn: s1 = it, a0 = its place. A kit is drawn as its turret, made smaller the way the game makes the
// parachute of black crates bigger. true: done, s0 = what the game's drawing of a model leaves there
bool turret_kit_draw(CPU* c) {
    const u32 crate = c->r[17], pos = c->r[4];
    if (!turret_kit(crate)) return false;
    const u32 toy = mem_read32(TOYS + 4 * turret_kit_item(crate, 0)), model = is_turret(toy) ? turret_model(toy) : 0;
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
void turret_team(CPU* c) {
    const u32 turret = c->r[2], who = c->r[18];
    if (!turret || !who || mem_read32(mem_read32(turret + VEHICLE_TYPE) + TYPE_KIND) != KIND_TURRET) return;
    mem_write16(turret + TURRET_TEAM, mem_read16(mem_read32(who + UNIT_TEAM) + TEAM_NUMBER));
}
