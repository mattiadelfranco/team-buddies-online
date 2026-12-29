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
#include "game/battle/map/map_size_routines.h"
#include "game/console/custom_level_routines.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "game/battle/teams/teams.h"

namespace {
const u32 PLACED_COUNT = ra(0x800BB408u); // u16
const u32 PLACED_LIST = ra(0x800BB410u);  // 8 bytes each: x, z, rotation, vehicle's index
const u32 TOYS = ra(0x80117E94u);         // per item a pointer to its record, 0 none: +4 class, +8 index in the class
const u32 TOY_ITEMS = 18, CLASS_VEHICLE = 1;
const u32 ITEM_VEHICLE = 10, ITEM_BIG_VEHICLE = 17;         // of the TOYS row's choices, a vehicle in every one
const u32 ITEM_SPECIAL = 3, ITEM_SPECIAL_END = 5;           // the map's own two, which no crates build
const u32 FIRST_TURRET = 30, TURRETS_END = 46;
const u32 SCENERY = ra(0x800BB40Cu), SCENERY_COUNT = ra(0x800BE000u);   // -> the level's first thing, and how many (s16)
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);   // (-> a place)
const u32 ROUTINE_NEW_VEHICLE = ra(0x800F23F4u);     // (its number, -> a place) -> a vehicle that stands there, 0: no room
const u32 ROUTINE_TURRETS_ON = ra(0x8009226Cu);      // (one of the scenery): turrets where its model has a place for one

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
    const u32 a_team = pad::team(pad_at(base - 1));   // the bases are in the level's order
    return is_a_team(a_team) ? team::number(a_team) : nearest;   // none: the level has fewer bases
}

namespace {
// The team whose base is the nearest to a vehicle, 0 none. The game leaves out the first team's, so what stands beside the
// first player's base fired at that player; on a custom level it counts as the others do
u32 team_of_nearest_base(u32 a_vehicle) {
    const u32 left_out = pack_on() ? 0 : team_at(0), first = mem_read32(SCENERY);
    const s16 count = (s16)mem_read16(SCENERY_COUNT);
    u32 nearest = 0, least = ~0u;
    for (s32 i = 0; i < count; i++) {
        const u32 one = first + (u32)i * scenery::SIZE;
        if (!(scenery::flags(one) & scenery::BASE)) continue;
        const u32 a_team = base::team(scenery::base(one));
        if (a_team == left_out) continue;
        const s32 x = (s16)map_sub16((u32)thing::x(one), (u32)thing::x(a_vehicle));
        const s32 z = (s16)map_sub16((u32)thing::z(one), (u32)thing::z(a_vehicle));
        const u32 distance = (u32)(x * x) + (u32)(z * z);
        if (distance < least) least = distance, nearest = a_team;
    }
    return nearest;
}

u32 make_vehicle(CPU* c, u32 placed) {
    const StackRoom stack(c, position::SIZE);
    const u32 place = stack.address();
    position::x.set(place, placed_vehicle_row::x(placed));
    position::z.set(place, placed_vehicle_row::z(placed));
    position::y.set(place, (s16)call_game(c, ROUTINE_GROUND_HEIGHT, place));
    return call_game(c, ROUTINE_NEW_VEHICLE, (u32)(s32)placed_vehicle_row::number(placed), place);
}

// Its heading is the other way round from what its row says. A turret (the game writes it for every vehicle) is of the team that starts at the base its row names, or else at the
// nearest one
void set_up_vehicle(u32 a_vehicle, u32 placed) {
    constexpr u16 HALF_TURN = 2048, BASE_SHIFT = 12;
    const u16 turned = placed_vehicle_row::turned(placed);
    thing::heading.set(a_vehicle, (u16)((pack_on() ? turned & ANGLE_MASK : turned) ^ HALF_TURN));
    const u32 a_team = team_of_nearest_base(a_vehicle);
    if (!a_team) return;
    const u32 number = team::number(a_team);
    turret::team.set(a_vehicle, (s16)(pack_on() ? placed_team(turned >> BASE_SHIFT, number) : number));
}
}  // namespace

// ENG 800A8780: the vehicles and turrets that the level places come into the battle, and the turrets of a hangar. The game
// looked for one on the disc's map alone that has it: elsewhere it had none, and nothing could ever hurt it
void battle_place_vehicles(CPU* c) {
    constexpr u16 MAP_OF_SECOND_TEAM = 30;
    const u16 map = setup::map(MATCH_SETUP);
    for (u32 i = 0; i < mem_read32(PLACED_COUNT); i++) {
        const u32 placed = mem_read32(PLACED_LIST) + i * placed_vehicle_row::SIZE, one = make_vehicle(c, placed);
        if (!one) continue;
        if (map == MAP_OF_SECOND_TEAM) turret::team.set(one, 1);
        else set_up_vehicle(one, placed);
    }
    for (s32 i = 0; i < (s16)mem_read16(SCENERY_COUNT); i++) {
        const u32 one = mem_read32(SCENERY) + (u32)i * scenery::SIZE;
        if (scenery::flags(one) & scenery::HANGAR) call_game(c, ROUTINE_TURRETS_ON, one);
    }
}

bool team_ally(u32 a_team, u32 other) {
    if (!a_team || !other) return false;
    for (u32 i = 0; i < team::ALLY_PLACES; i++)
        if (team::allies(a_team, i) == other) return true;
    return false;
}
