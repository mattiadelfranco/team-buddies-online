// placed_tank.cpp - a custom level's placed vehicles, beyond the few the game's object types name.
// PLACED_VEHICLE + n in a record's last field: vehicle n, whatever the record's type (placed_vehicle). From 84 on it is a
// new vehicle of the battle's weapon set (vehicle_set.cpp); when the set has no such one the record's type is there.
// PLACED_TOYS there: a tank that follows the toys: a record of the PND's list of placed vehicles and
// turrets with PLACED_TOYS in its last field (0 in every level of the game) places the vehicle this battle's crates
// build, not the one its type names. Without the port, or on an older build of it, the type's own vehicle is there.
// The list's reader (ENG 800A5AC8) puts each vehicle's index in the game's own list and the recompiler's patch there
// marks the ones to change; once the battle's toys are known, and before the vehicles' models are loaded (GAME
// 800F46B0 reads the same list), placed_tanks gives them their index. The vehicle is one the crates have already, so it
// takes none of the places for kinds of vehicles a battle has.
#include "rec.h"
#include "region.h"

namespace {
const u32 PLACED_COUNT = ra(0x800BB408u); // u16
const u32 PLACED_LIST = ra(0x800BB410u);  // 8 bytes each: x, z, rotation, vehicle's index
const u32 TOYS = ra(0x80117E94u);         // per item a pointer to its record, 0 none: +4 class, +8 index in the class
const u32 TOY_ITEMS = 18, CLASS_VEHICLE = 1;
const u32 ITEM_VEHICLE = 10, ITEM_BIG_VEHICLE = 17;         // of the TOYS row's choices, a vehicle in every one
const u32 ITEM_SPECIAL = 3, ITEM_SPECIAL_END = 5;           // the map's own two, which no crates build
const u32 BASE = ra(0x801166A0u), BASE_SIZE = 328, BASE_TEAM = 324;   // the bases in the level's order, a pointer to the team of each
const u32 TEAMS = ra(0x800BAC58u), TEAM_SIZE = 228, TEAM_NUMBER = 52, TEAM_ALLIES = 160;   // 8 pointers, 0 none
const u32 FIRST_TURRET = 30, TURRETS_END = 46;

// the vehicle item i builds, -1 when it is none or a turret
int vehicle_of(u32 i) {
    const u32 toy = mem_read32(TOYS + 4 * i);
    if (!toy || mem_read32(toy + 4) != CLASS_VEHICLE) return -1;
    const u32 v = mem_read32(toy + 8);
    return v >= PLACED_TOYS_MARK || (v >= FIRST_TURRET && v < TURRETS_END) ? -1 : (int)v;
}

int toys_vehicle() {
    int v = vehicle_of(ITEM_VEHICLE);
    if (v < 0) v = vehicle_of(ITEM_BIG_VEHICLE);
    for (u32 i = 0; v < 0 && i < TOY_ITEMS; i++) // a level's own recipes can build it at any pile
        if (i < ITEM_SPECIAL || i >= ITEM_SPECIAL_END) v = vehicle_of(i);
    return v;
}
} // namespace

void placed_vehicle(u32 field, u32 at, u32 vehicle) {
    if (field == PLACED_TOYS) mem_write16(at, (u16)(vehicle | PLACED_TOYS_MARK));
    else if (field >= PLACED_VEHICLE && field < PLACED_VEHICLE + vehicle_count()) mem_write16(at, (u16)(field - PLACED_VEHICLE));
}

void placed_tanks() {
    const u32 n = mem_read16(PLACED_COUNT), list = mem_read32(PLACED_LIST);
    for (u32 i = 0; i < n; i++) {
        const u32 at = list + 8 * i + 6, own = mem_read16(at);
        if (!(own & PLACED_TOYS_MARK)) continue;
        const int v = toys_vehicle();
        mem_write16(at, v < 0 ? (u16)(own & ~PLACED_TOYS_MARK) : (u16)v);
    }
}

u32 placed_team(u32 base, u32 nearest) {
    if (!base) return nearest;
    const u32 team = mem_read32(BASE + (base - 1) * BASE_SIZE + BASE_TEAM);
    if (team < TEAMS || team >= TEAMS + 8 * TEAM_SIZE) return nearest;   // the level has fewer bases
    return mem_read16(team + TEAM_NUMBER);
}

bool team_ally(u32 team, u32 other) {
    if (!team || !other) return false;
    for (u32 i = 0; i < 8; i++)
        if (mem_read32(team + TEAM_ALLIES + 4 * i) == other) return true;
    return false;
}
