// physics_sectors.cpp - the rewrite, family OURS_PHYSICS: the sectors of the map. The game does not look through all the things
// of a battle to find what is near a place: each sector, 8 x 8 squares of ground, has a list for each kind of thing that
// stands in it, and another of the lines at which the land ends.
// Each routine here stands for one of the game's (recomp/physics.inc) and leaves the same memory, the game's mistakes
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

// The nearest sector to a place that can be off the map
u32 nearest_sector(const Vector& place) {
    const Block block = block_of(place);
    return sector_of({std::clamp(block.column, 0, columns() - 1), std::clamp(block.row, 0, rows() - 1)});
}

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

// ---------------------------------------------------------------- a thing comes and goes
// ENG 8006E9D4
void add(u32 the_sector, u32 kind, u32 one) {
    if (kind == LINES_ONLY) return;
    const u32 first = sector::first(the_sector, kind);
    if (first) thing::previous_in_sector.set(first, one);
    thing::next_in_sector.set(one, first);
    thing::previous_in_sector.set(one, 0);
    sector::first.set(the_sector, kind, one);
    sector::count.set(the_sector, kind, sector::count(the_sector, kind) + 1);
}

// ENG 8006EA2C
void remove(CPU* c, u32 the_sector, u32 one) {
    const u32 kind = shots::kind_of_thing(c, one);
    const u32 previous = thing::previous_in_sector(one);
    const u32 next = thing::next_in_sector(one);
    if (previous) thing::next_in_sector.set(previous, next);
    else sector::first.set(the_sector, kind, next);
    if (next) thing::previous_in_sector.set(next, previous);
    sector::count.set(the_sector, kind, sector::count(the_sector, kind) - 1);
}

void change_sector(CPU* c, u32 one, u32 to) {
    const u32 from = thing::sector(one);
    if (to == from) return;
    if (from) remove(c, from, one);
    add(to, shots::kind_of_thing(c, one), one);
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

// The nearest thing to a place along the ground, while it is being found
struct Nearest {
    u32 thing = 0, distance_squared = ~0u;
    void look_at(u32 one, const Vector& place) {
        Vector way = way_between(vector_at(one + thing::POSITION), place);
        way.y = 0;
        if (squared(way) >= distance_squared) return;
        thing = one;
        distance_squared = squared(way);
    }
};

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

// ---------------------------------------------------------------- the game's routines
// ENG 8006C32C: before a level is loaded: nothing is anywhere, and the map has the game's size until its terrain says
// otherwise. The sectors of a map of another size begin with it (map_size.cpp)
void sectors_begin(CPU*) {
    map_size_reset();
    for (u32 i = 0; i < COUNT_OF_GAME; i++) make_empty_sector(SECTORS_OF_GAME + i * sector::SIZE, i);
    make_empty(FREE_LINKS);
    for (u32 i = 0; i < LINK_COUNT; i++) put_first(FREE_LINKS, LINKS + i * line_link::SIZE);
}

// ENG 8006C3B8 (-> a place, whether not to look if it is on the map): -> its sector, 0 none. Asked not to look the game gives
// for a place off the map the address of whatever is there; this gives 0 then too
u32 sector_of_place(CPU* c) { return sector_at(vector_at(c->r[4])); }

// ENG 8006C434 (-> a place): -> the nearest sector to it
u32 sector_nearest(CPU* c) { return nearest_sector(vector_at(c->r[4])); }

// ENG 8006C4C8 (-> a place): -> the crate that lies over or under it, 0 none
u32 crate_at_place(CPU* c) { return find_near(c->r[4], crate_over); }

// ENG 8006C708 (-> a place): -> the item that lies there, 0 none
u32 item_at_place(CPU* c) { return find_near(c->r[4], item_near); }

// ENG 8006C948 (sector, -> where to list them): -> how many sectors it put there: it and those next to it
u32 sector_list_around(CPU* c) {
    const u32 list = c->r[5];
    const Sectors around = sectors_around(c->r[4]);
    for (u32 i = 0; i < around.count; i++) mem_write32(list + i * 4, around.at[i]);
    return around.count;
}

// ENG 8006DF48 (-> where to write the sector, -> a place, -> a way): next_sector_along; the place is moved there
void sector_ahead(CPU* c) {
    const u32 write_at = c->r[4], place_at = c->r[5];
    Vector place = vector_at(place_at);
    const u32 next = next_sector_along(place, vector_at(c->r[6]));
    mem_write32(write_at, next);
    if (!next) return;
    shots::write_vector(place_at, place);
}

// ENG 8006E5E8 (-> a place, how far, -> where to list them, how many fit): -> how many sectors that near it put there
u32 sector_list_within(CPU* c) {
    const u32 list = c->r[6];
    u32 count = 0;
    for (const u32 one : sectors_within(vector_at(c->r[4]), (s32)c->r[5], (s16)c->r[7])) mem_write32(list + count++ * 4, one);
    return count;
}

// ENG 8006E73C (sector): -> how much of the scenery in it and next to it the computer counts
u32 scenery_around(CPU* c) {
    const Sectors around = sectors_around(c->r[4]);
    u32 counted = 0;
    for (u32 i = 0; i < around.count; i++) counted += counted_scenery(around.at[i]);
    return counted;
}

// ENG 8006E974 (sector, 9, -> a line at which the land ends, or a part of it): it is in this sector
void sector_add_line(CPU* c) {
    const u32 the_sector = c->r[4], line = c->r[6];
    const u32 link = take_first(FREE_LINKS);
    line_link::line.set(link, line);
    put_first(the_sector + sector::LINES, link);
}

// ENG 8006E9D4 (sector, kind, thing): the thing is in it
void sector_add(CPU* c) { add(c->r[4], c->r[5], c->r[6]); }

// ENG 8006EA2C (sector, thing): it is no more
void sector_remove(CPU* c) { remove(c, c->r[4], c->r[5]); }

// ENG 8006EC58 (sector, kind): -> how many things of that kind are in it
u32 sector_count(CPU* c) { return sector::count(c->r[4], c->r[5]); }

// ENG 80075994 (thing, whether it goes): it is in the list of the sector it is over now, or in none any more. Off the map it
// stays in the list it was in
void thing_change_sector(CPU* c) {
    const u32 one = c->r[4];
    const bool goes = c->r[5];
    if (goes) {
        if (const u32 from = thing::sector(one)) remove(c, from, one);
        thing::sector.set(one, 0);
    } else if (const u32 to = sector_at(vector_at(one + thing::POSITION))) {
        change_sector(c, one, to);
    }
}

// ENG 8006F38C (sector, a bit for each ThingKind, -> a place, where to write how far): -> the thing of these kinds nearest to
// the place, 0 none. How far is squared, along the ground, and with none the largest number there is
u32 nearest_in_sector(CPU* c) {
    const u32 the_sector = c->r[4], kinds = c->r[5], how_far = c->r[7];
    const Vector place = vector_at(c->r[6]);
    Nearest nearest;
    for_each_in(the_sector, kinds, [&](u32 one) { nearest.look_at(one, place); });
    mem_write32(how_far, nearest.distance_squared);
    return nearest.thing;
}

// ENG 8006F454 (sector, bits, -> a place, where how far is, where the nearest is): the same for scenery whose type has all these
// bits and that can be aimed at. It goes on from the nearest one that is there already, of another sector
u32 nearest_scenery_in_sector(CPU* c) {
    constexpr u32 FIFTH = 4;                                     // the fifth argument is on the stack
    const u32 the_sector = c->r[4], bits = c->r[5], how_far = c->r[7];
    const u32 which = mem_read32(c->r[29] + 4 * FIFTH);
    const Vector place = vector_at(c->r[6]);
    Nearest nearest = {mem_read32(which), mem_read32(how_far)};
    for_each_in(the_sector, 1u << KIND_SCENERY, [&](u32 one) {
        if (scenery::flags(one) & scenery::NO_TARGET) return;
        if ((scenery_type::flags(scenery::type(one)) & bits) == bits) nearest.look_at(one, place);
    });
    mem_write32(which, nearest.thing);
    mem_write32(how_far, nearest.distance_squared);
    return nearest.thing;
}

// ENG 80075A48 (thing): the same, but off the map it is in the nearest sector
void thing_change_to_nearest_sector(CPU* c) {
    const u32 one = c->r[4];
    change_sector(c, one, nearest_sector(vector_at(one + thing::POSITION)));
}

}  // namespace physics
