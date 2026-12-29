// physics_sectors.cpp - the rewrite, family OURS_PHYSICS: the sectors of the map. The game does not look through all the things
// of a battle to find what is near a place: each sector, 8 x 8 squares of ground, has a list for each kind of thing that
// stands in it, and another of the lines at which the land ends.
// All of it leaves the same memory as the game's own routines did, the game's mistakes
// included: online play and the recorded results depend on every number. A map can have other sizes than the game's (map_size_routines.h, MAP_...).
#include "physics.h"
#include "game/battle/camera/view_routines.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <cstdlib>

namespace physics {
namespace {

using shots::vector_at;

const u32 SECTORS_OF_GAME = ra(0x800B2A00u);
constexpr u32 COUNT_OF_GAME = 64;
const u32 FREE_LINKS = ra(0x800B4500u);                          // list_ends of those line_link that no sector has
const u32 LINKS = ra(0x800B4508u);
constexpr u32 LINK_COUNT = 300;

constexpr s32 SECTOR_SIDE = 4096;
constexpr s32 NEAR = 256;                                        // half a square: what lies this near is at a place

// ---------------------------------------------------------------- where a sector is
struct Block { s32 column, row; };

s32 columns() { return (s32)MAP_BW; }
s32 rows() { return (s32)MAP_BH; }
s32 west_edge(s32 column) { return column * SECTOR_SIDE - (s32)MAP_HX; }
s32 north_edge(s32 row) { return row * SECTOR_SIDE - (s32)MAP_HZ; }

// A mistake of the game's, kept: what is less than a sector beyond the west or the north edge counts as inside
s32 column_of(s32 x) { return (x + (s32)MAP_HX) / SECTOR_SIDE; }
s32 row_of(s32 z) { return (z + (s32)MAP_HZ) / SECTOR_SIDE; }
Block block_of(const Vector& place) { return {column_of(place.x), row_of(place.z)}; }

bool is_on_map(const Block& block) {
    return block.column >= 0 && block.column < columns() && block.row >= 0 && block.row < rows();
}

u32 sector_of(const Block& block) { return sector_numbered((u32)(block.row * columns() + block.column)); }

// ---------------------------------------------------------------- the game's lists
// ENG 80074690
void put_first(u32 list, u32 link) {
    const u32 before = list_ends::first(list);
    if (!list_ends::last(list)) list_ends::last.set(list, link);
    if (before) line_link::previous.set(before, link);
    line_link::previous.set(link, 0);
    line_link::next.set(link, before);
    list_ends::first.set(list, link);
}

// ENG 80074710, of the first of a list. The game does not look whether there is one
u32 take_first(u32 list) {
    const u32 link = list_ends::first(list);
    const u32 next = line_link::next(link);
    if (next) line_link::previous.set(next, 0);
    else list_ends::last.set(list, 0);
    list_ends::first.set(list, next);
    return link;
}

void make_empty(u32 list) {
    list_ends::first.set(list, 0);
    list_ends::last.set(list, 0);
}

// ENG 8006E944
void make_empty_sector(u32 the_sector, u32 number) {
    sector::number.set(the_sector, number);
    for (u32 kind = 0; kind < sector::KINDS; kind++) {
        sector::first.set(the_sector, kind, 0);
        sector::count.set(the_sector, kind, 0);
    }
    make_empty(the_sector + sector::LINES);
}

void move_to_sector(CPU* c, u32 one, u32 to) {
    const u32 from = thing::sector(one);
    if (to == from) return;
    if (from) remove_from_sector(c, from, one);
    add_to_sector(to, shots::kind_of_thing(c, one), one);
    thing::sector.set(one, to);
}

// ---------------------------------------------------------------- what lies at a place
// ENG 8006EAE4: the first crate of a sector that lies over or under a place, 0 none. One that moves does not count
u32 crate_over(u32 the_sector, u32 place) {
    for (u32 one = sector::first(the_sector, KIND_CRATE); one; one = thing::next_in_sector(one)) {
        if (crate::state(one) & (crate::CARRIED | crate::LOOSE) || crate::flags(one) & crate::PARACHUTE) continue;
        const u32 holds = what_holds(one + crate::BODY, place, true, 0);
        if ((holds & ALONG_THE_GROUND) == ALONG_THE_GROUND) return one;
    }
    return 0;
}

// ENG 8006EB80: the first item of a sector that lies near a place, 0 none
u32 item_near(u32 the_sector, u32 place) {
    const Vector here = vector_at(place);
    for (u32 one = sector::first(the_sector, KIND_TOY); one; one = thing::next_in_sector(one)) {
        const Vector there = vector_at(one + thing::POSITION);
        if (abs(there.x - here.x) < NEAR && abs(there.y - here.y) < NEAR && abs(there.z - here.z) < NEAR) return one;
    }
    return 0;
}

// Looks with one of those two in the sector of a place, and then in those that begin near it
u32 find_near(u32 place, u32 (*find)(u32 the_sector, u32 place)) {
    const Vector here = vector_at(place);
    const Block block = block_of(here);
    if (!is_on_map(block)) return 0;
    if (const u32 found = find(sector_of(block), place)) return found;

    const s32 to_west = column_of(here.x - NEAR), to_east = column_of(here.x + NEAR);
    const s32 to_north = row_of(here.z - NEAR), to_south = row_of(here.z + NEAR);
    u32 found = 0;
    if (block.column > 0 && to_west != block.column) found = find(sector_of({to_west, block.row}), place);
    // a mistake of the game's, kept: it compares the column with the row, and does not look to the east when they are alike
    if (!found && block.column < columns() - 1 && to_east != block.row) found = find(sector_of({to_east, block.row}), place);
    if (!found && block.row > 0 && to_north != block.row) found = find(sector_of({block.column, to_north}), place);
    if (!found && block.row < rows() - 1 && to_south != block.row) found = find(sector_of({block.column, to_south}), place);
    return found;
}

// Keeps the thing in `nearest` when it is nearer to the place
void compare(Nearest& nearest, u32 one, const Vector& place) {
    Vector way = way_between(vector_at(one + thing::POSITION), place);
    way.y = 0;
    if (squared(way) < nearest.distance_squared) nearest = {one, squared(way)};
}

// ENG 8006F568: how much of a sector's scenery the computer counts
u32 counted_scenery(u32 the_sector) {
    constexpr u32 NO_NUMBER = 0xFFFFFFFFu;                       // nothing in a battle is known to have it
    u32 counted = 0;
    u32 one = sector::first(the_sector, KIND_SCENERY);
    for (u32 left = sector::count(the_sector, KIND_SCENERY); left; left--) {
        const bool counts = mem_read32(one) != NO_NUMBER && !(scenery::flags(one) & scenery::NO_TARGET) &&
                            scenery_type::flags(scenery::type(one)) & scenery_type::COUNTED;
        if (counts) counted++;
        one = thing::next_in_sector(one);
    }
    return counted;
}

}  // namespace

u32 sector_numbered(u32 number) { return (MAP_BIG ? MAP_SECT_BIG : SECTORS_OF_GAME) + number * sector::SIZE; }

// A mistake of the game's, kept: it only looks whether the number of the sector is one there is, so what is beyond the east
// edge is in the first sectors of the next row
u32 sector_at(const Vector& place) {
    const Block block = block_of(place);
    const bool exists = block.column >= 0 && block.row >= 0 && block.row * columns() + block.column < (s32)MAP_NS;
    return exists ? sector_of(block) : 0;
}

Sectors sectors_around(u32 the_sector) {
    const s32 number = (s32)sector::number(the_sector);
    const Block block = {number % columns(), number / columns()};
    Sectors around;
    for (s32 row = std::max(0, block.row - 1); row <= std::min(rows() - 1, block.row + 1); row++)
        for (s32 column = std::max(0, block.column - 1); column <= std::min(columns() - 1, block.column + 1); column++)
            around.at[around.count++] = sector_of({column, row});
    return around;
}

u32 next_sector_along(Vector& place, const Vector& way) {
    if (!way.x && !way.z) return 0;
    const Block block = block_of(place);
    // where it leaves this one, if it does so through its side to the east or west, or to the south or north
    const s32 side_x = way.x > 0 ? west_edge(block.column + 1) : west_edge(block.column) - 1;
    const s32 side_z = way.z > 0 ? north_edge(block.row + 1) : north_edge(block.row) - 1;
    const s32 left_x = way.x > 0 ? side_x - place.x : place.x - west_edge(block.column);
    const s32 left_z = way.z > 0 ? side_z - place.z : place.z - north_edge(block.row);
    const bool through_side_x = way.x && (!way.z || product(left_x, abs(way.z)) < product(left_z, abs(way.x)));

    Vector there = place;
    if (through_side_x) {
        there.x = side_x;
        there.z = place.z + product(way.z, side_x - place.x) / way.x;
    } else {
        there.x = place.x + product(way.x, side_z - place.z) / way.z;
        there.z = side_z;
    }
    const Block next = block_of(there);
    if (!is_on_map(next)) return 0;
    place = {(s16)there.x, place.y, (s16)there.z};
    return sector_of(next);
}

std::vector<u32> sectors_within(const Vector& place, s32 reach, s32 most) {
    // of a side that is off the map the last sector on the map; here what is just beyond an edge is not inside
    const auto within = [](s32 from_edge, s32 count, s32 otherwise) {
        const s32 number = (s16)(from_edge >> 12);
        return number >= 0 && number < count ? number : otherwise;
    };
    const s32 half_x = (s32)MAP_HX, half_z = (s32)MAP_HZ;
    const s32 first_column = within(place.x - reach + half_x, columns(), 0);
    const s32 last_column = within(place.x + reach + half_x, columns(), columns() - 1);
    const s32 first_row = within(place.z - reach + half_z, rows(), 0);
    const s32 last_row = within(place.z + reach + half_z, rows(), rows() - 1);
    std::vector<u32> found;
    for (s32 row = first_row; row <= last_row; row++)
        for (s32 column = first_column; column <= last_column; column++)
            if ((s32)found.size() < most) found.push_back(sector_of({column, row}));
    return found;
}

void begin_sectors() {
    map_size_reset();
    for (u32 i = 0; i < COUNT_OF_GAME; i++) make_empty_sector(SECTORS_OF_GAME + i * sector::SIZE, i);
    make_empty(FREE_LINKS);
    for (u32 i = 0; i < LINK_COUNT; i++) put_first(FREE_LINKS, LINKS + i * line_link::SIZE);
}

u32 nearest_sector(const Vector& place) {
    const Block block = block_of(place);
    return sector_of({std::clamp(block.column, 0, columns() - 1), std::clamp(block.row, 0, rows() - 1)});
}

u32 crate_at(u32 place) { return find_near(place, crate_over); }

u32 item_at(u32 place) { return find_near(place, item_near); }

u32 counted_scenery_around(u32 the_sector) {
    const Sectors around = sectors_around(the_sector);
    u32 counted = 0;
    for (u32 i = 0; i < around.count; i++) counted += counted_scenery(around.at[i]);
    return counted;
}

void add_line_to_sector(u32 the_sector, u32 line) {
    const u32 link = take_first(FREE_LINKS);
    line_link::line.set(link, line);
    put_first(the_sector + sector::LINES, link);
}

void add_to_sector(u32 the_sector, u32 kind, u32 one) {
    if (kind == LINES_ONLY) return;
    const u32 first = sector::first(the_sector, kind);
    if (first) thing::previous_in_sector.set(first, one);
    thing::next_in_sector.set(one, first);
    thing::previous_in_sector.set(one, 0);
    sector::first.set(the_sector, kind, one);
    sector::count.set(the_sector, kind, sector::count(the_sector, kind) + 1);
}

void remove_from_sector(CPU* c, u32 the_sector, u32 one) {
    const u32 kind = shots::kind_of_thing(c, one);
    const u32 previous = thing::previous_in_sector(one);
    const u32 next = thing::next_in_sector(one);
    if (previous) thing::next_in_sector.set(previous, next);
    else sector::first.set(the_sector, kind, next);
    if (next) thing::previous_in_sector.set(next, previous);
    sector::count.set(the_sector, kind, sector::count(the_sector, kind) - 1);
}

void change_sector(CPU* c, u32 one) {
    if (const u32 to = sector_at(vector_at(one + thing::POSITION))) move_to_sector(c, one, to);
}

void change_to_nearest_sector(CPU* c, u32 one) { move_to_sector(c, one, nearest_sector(vector_at(one + thing::POSITION))); }

void leave_sector(CPU* c, u32 one) {
    if (const u32 from = thing::sector(one)) remove_from_sector(c, from, one);
    thing::sector.set(one, 0);
}

Nearest nearest_thing_in(u32 the_sector, u32 kinds, const Vector& place) {
    Nearest nearest;
    for_each_in(the_sector, kinds, [&](u32 one) { compare(nearest, one, place); });
    return nearest;
}

Nearest nearest_scenery_in(u32 the_sector, u32 type_bits, const Vector& place, Nearest nearest) {
    for_each_in(the_sector, 1u << KIND_SCENERY, [&](u32 one) {
        if (scenery::flags(one) & scenery::NO_TARGET) return;
        if ((scenery_type::flags(scenery::type(one)) & type_bits) == type_bits) compare(nearest, one, place);
    });
    return nearest;
}

// ---------------------------------------------------------------- still called by their addresses (recomp/physics.inc)
namespace {

// The place is moved only when there is a sector
void write_next_sector(u32 write_at, u32 place_at, const Vector& way) {
    Vector place = vector_at(place_at);
    const u32 next = next_sector_along(place, way);
    mem_write32(write_at, next);
    if (next) shots::write_vector(place_at, place);
}

u32 write_nearest(const Nearest& nearest, u32 distance_at, u32 thing_at = 0) {
    if (thing_at) mem_write32(thing_at, nearest.thing);
    mem_write32(distance_at, nearest.distance_squared);
    return nearest.thing;
}

std::vector<u32> list_of(const Sectors& sectors) { return {sectors.at, sectors.at + sectors.count}; }

}  // namespace

void sectors_begin(CPU*) { begin_sectors(); }                                                              // ENG 8006C32C
// Asked not to look whether the place is on the map the game gives the address of whatever is there; this gives 0 then too
u32 sector_of_place(CPU* c) { return sector_at(vector_at(c->r[4])); }                                      // ENG 8006C3B8
u32 sector_nearest(CPU* c) { return nearest_sector(vector_at(c->r[4])); }                                  // ENG 8006C434
u32 crate_at_place(CPU* c) { return crate_at(c->r[4]); }                                                   // ENG 8006C4C8
u32 item_at_place(CPU* c) { return item_at(c->r[4]); }                                                     // ENG 8006C708
u32 sector_list_around(CPU* c) { return write_list(c->r[5], list_of(sectors_around(c->r[4]))); }           // ENG 8006C948
void sector_ahead(CPU* c) { write_next_sector(c->r[4], c->r[5], vector_at(c->r[6])); }                     // ENG 8006DF48
u32 sector_list_within(CPU* c) { return write_list(c->r[6], sectors_within(vector_at(c->r[4]), (s32)c->r[5], (s16)c->r[7])); }   // ENG 8006E5E8
u32 scenery_around(CPU* c) { return counted_scenery_around(c->r[4]); }                                     // ENG 8006E73C
void sector_add_line(CPU* c) { add_line_to_sector(c->r[4], c->r[6]); }                                     // ENG 8006E974
void sector_add(CPU* c) { add_to_sector(c->r[4], c->r[5], c->r[6]); }                                      // ENG 8006E9D4
void sector_remove(CPU* c) { remove_from_sector(c, c->r[4], c->r[5]); }                                    // ENG 8006EA2C
u32 sector_count(CPU* c) { return sector::count(c->r[4], c->r[5]); }                                       // ENG 8006EC58
u32 nearest_in_sector(CPU* c) { return write_nearest(nearest_thing_in(c->r[4], c->r[5], vector_at(c->r[6])), c->r[7]); }          // ENG 8006F38C
u32 nearest_scenery_in_sector(CPU* c) {                                                                    // ENG 8006F454
    const u32 distance_at = c->r[7], thing_at = argument_on_stack(c, 4);
    const Nearest so_far = {mem_read32(thing_at), mem_read32(distance_at)};
    return write_nearest(nearest_scenery_in(c->r[4], c->r[5], vector_at(c->r[6]), so_far), distance_at, thing_at);
}
void thing_change_sector(CPU* c) { c->r[5] ? leave_sector(c, c->r[4]) : change_sector(c, c->r[4]); }       // ENG 80075994
void thing_change_to_nearest_sector(CPU* c) { change_to_nearest_sector(c, c->r[4]); }                      // ENG 80075A48

}  // namespace physics
