// turret_kit.cpp - a turret built from crates is carried and placed by hand.
// A pile whose recipe gives a turret (a custom level's "crates"; none of the game's own recipes does) would leave it
// standing on the pad. Built by a player it comes out packed instead: a black crate, the kit, which the game's own
// controls lift, carry and put down, and which stacks with no other crate. Broken anywhere, by anyone, it is the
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
const u32 CRATE_X = 8, CRATE_Y = 10, CRATE_Z = 12, CRATE_FALL = 54, CRATE_BODY = 104, CRATE_FLAGS = 184, CRATE_HOME = 204;
const u32 PARACHUTE = 8, BLACK = 0x80;    // of the flags; bits 12-20: a hidden crate's item (never with a kit's bit)
const u32 KIT = 0x200000, KIT_ITEM = 12, KIT_ITEM_BITS = 0x1Fu << KIT_ITEM;   // the item plus 1
const u32 UNIT_CONTROL = 768, BY_PLAYER = 1, UNIT_TEAM = 792, TEAM_NUMBER = 52;
const u32 VEHICLE_TYPE = 424, TYPE_KIND = 296, KIND_TURRET = 8, TURRET_TEAM = 568;
const int KIT_DROP = 300;                 // how high over the pile the kit comes down from

const u32 GAME_NEW_CRATE = ra(0x800E2280u);    // a place in the pool, 0: 45 crates already
const u32 GAME_INIT_CRATE = ra(0x800E423Cu);   // a0 = the place
const u32 GAME_BLACK_CRATE = ra(0x800E6C54u);  // a0 = a crate: the black one's flag and model
const u32 ENG_PLACE_BODY = ra(0x8007E960u);    // a0 = a body, a1 = its place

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

// the kit with item's turret, over the pile at pos; false: no room for it
bool make_kit(CPU* c, u32 item, u32 pos) {
    const RecFn create = rec_lookup(GAME_NEW_CRATE), init = rec_lookup(GAME_INIT_CRATE),
                black = rec_lookup(GAME_BLACK_CRATE), place = rec_lookup(ENG_PLACE_BODY);
    if (!create || !init || !black || !place) return false;
    const u32 at = call(c, create, 0, 0), kit = at ? call(c, init, at, 1) : 0;
    if (!kit) return false;
    call(c, black, kit, 0);
    mem_write32(kit + CRATE_FLAGS, KIT | (item + 1) << KIT_ITEM | PARACHUTE);   // black only to look at: black ones can't be lifted
    for (u32 i = 0; i < 6; i += 2) mem_write16(kit + CRATE_X + i, mem_read16(pos + i));
    mem_write16(kit + CRATE_Y, (u16)(mem_read16(kit + CRATE_Y) - KIT_DROP));
    mem_write16(kit + CRATE_FALL, 1920);
    call(c, place, kit + CRATE_BODY, kit + CRATE_X);
    mem_write32(kit + CRATE_BODY + 16, 0);         // the box of one crate, as the game's own special crate has it
    mem_write16(kit + CRATE_BODY + 52, 192);
    mem_write32(kit + CRATE_BODY + 48, 0x9000);
    mem_write16(kit + CRATE_HOME, mem_read16(kit + CRATE_X));       // where the parachute steers to
    mem_write16(kit + CRATE_HOME + 4, mem_read16(kit + CRATE_Z));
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

// ... and its toy is about to come out: s0 = the place, s1 = the crate, s2 = the toy, s3 = who broke it.
// true: it was a player's turret, now packed
bool turret_kit_pack(CPU* c) {
    const u32 pos = c->r[16], crate = c->r[17], toy = c->r[18], who = c->r[19];
    if (!is_turret(toy) || !who || mem_read32(who + UNIT_CONTROL) != BY_PLAYER) return false;
    if (mem_read32(crate + CRATE_FLAGS) & BLACK) return false;
    u32 item = 0;
    while (item < TOY_ITEMS && mem_read32(TOYS + 4 * item) != toy) item++;
    if (item == TOY_ITEMS) return false;
    u32 r[32];
    memcpy(r, c->r, sizeof r);
    const u32 hi = c->hi, lo = c->lo;
    const bool made = make_kit(c, item, pos);
    memcpy(c->r, r, sizeof r);
    c->hi = hi;
    c->lo = lo;
    return made;
}

// a vehicle came out of a crate: v0 = it (0: none), s2 = who broke the crate (0: nobody)
void turret_team(CPU* c) {
    const u32 turret = c->r[2], who = c->r[18];
    if (!turret || !who || mem_read32(mem_read32(turret + VEHICLE_TYPE) + TYPE_KIND) != KIND_TURRET) return;
    mem_write16(turret + TURRET_TEAM, mem_read16(mem_read32(who + UNIT_TEAM) + TEAM_NUMBER));
}
