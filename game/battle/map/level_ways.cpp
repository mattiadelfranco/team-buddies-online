// level_ways.cpp - what a level says of the ways on its map. The outlines of what stands in the
// way, the rounds its units make, the edges of its high land, and its tunnels.
#include "game/battle/memory/battle_storage.h"
#include "ground.h"
#include "level.h"
#include "game/battle/physics/physics.h"
#include "game/battle/teams/teams.h"

namespace level {
namespace {

const u32 OUTLINE_COUNT = ra(0x800BFED0u), OUTLINES = ra(0x800BFECCu);   // -> routes of OUTLINE_SIZE
const u32 ROUND_COUNT = ra(0x800BFEDCu), ROUNDS = ra(0x800BC130u);       // the routes themselves, of ROUND_SIZE: room for ten
const u32 LAND_COUNT = ra(0x800BFED4u), LANDS = ra(0x800BFED8u);         // -> land
const u32 TUNNEL_COUNT = ra(0x800BFEECu), TUNNELS = ra(0x800BFEE8u);     // -> tunnel
const u32 ROUTINES_OF_OUTLINE = ra(0x800C46ECu);

constexpr u32 NOTHING_NEARER = 0xFFFFFFFFu;

// ---------------------------------------------------------------- routes
// The points follow their number in the file, and stay there. -> what comes after them
u32 read_route(u32 a_route, u32 in_file) {
    constexpr u32 POINTS = 4;
    const u32 points = mem_read16(in_file);
    route::points.set(a_route, in_file + POINTS);
    route::count.set(a_route, points);
    return in_file + POINTS + points * route_point::SIZE;
}

u32 round_at(u32 place) { return ROUNDS + place * route::ROUND_SIZE; }

// ---------------------------------------------------------------- high land
// ENG 800821A4. -> what comes after it in the file
u32 read_land(u32 a_land, u32 in_file, u32 number) {
    const u32 corners = land_in_file::corner_count(in_file);
    const u32 sectors = land_in_file::sector_count(in_file);
    const u32 first_corner = in_file + land_in_file::CORNERS;
    const u32 first_way_out = first_corner + corners * land::CORNER_SIZE;
    land::corner_count.set(a_land, corners);
    land::sector_count.set(a_land, sectors);
    land::outline.set(a_land, mem_read32(OUTLINES) + land_in_file::outline(in_file) * route::OUTLINE_SIZE);
    land::half_10.set(a_land, 0);
    land::corners.set(a_land, first_corner);
    land::outward.set(a_land, first_way_out);

    u32 next = first_way_out + corners * land::CORNER_SIZE;
    for (u32 i = 0; i < sectors; i++) {
        constexpr u32 ROOM_BEFORE_LINES = 4;
        const u32 lines = next + ROOM_BEFORE_LINES;
        next = lines + land_lines::LINES + land_lines::count(lines) * land_lines::LINE_SIZE;
        physics::add_line_to_sector(physics::sector_numbered(land_lines::sector(lines)), lines);
        land_lines::land.set(lines, number);
    }
    return next;
}

// ---------------------------------------------------------------- tunnels
constexpr s32 HALF_SQUARE = 256;

u32 tunnel_numbered(u32 place) { return mem_read32(TUNNELS) + place * tunnel::SIZE; }

// The first open tunnel that has some of these half squares, 0 none
u32 tunnel_among(u32 left, u32 top, u32 right, u32 bottom) {
    if (!mem_read32(TUNNELS)) return 0;
    for (u32 i = 0; i < mem_read32(TUNNEL_COUNT); i++) {
        const u32 a_tunnel = tunnel_numbered(i);
        const bool apart = (s32)right < tunnel::left(a_tunnel) || (s32)left > tunnel::right(a_tunnel) ||
                           (s32)bottom < tunnel::top(a_tunnel) || (s32)top > tunnel::bottom(a_tunnel);
        if (!apart && tunnel::open(a_tunnel)) return a_tunnel;
    }
    return 0;
}

s32 middle_x(u32 a_tunnel) {
    return (tunnel::left(a_tunnel) + tunnel::right(a_tunnel) + 1) * HALF_SQUARE / 2 - (s32)MAP_HX;
}
s32 middle_z(u32 a_tunnel) {
    return (tunnel::top(a_tunnel) + tunnel::bottom(a_tunnel) + 1) * HALF_SQUARE / 2 - (s32)MAP_HZ;
}

// Its mouth is on the side where the ground beside its middle is lowest
u32 side_of_mouth(u32 a_tunnel) {
    constexpr s32 ASIDE = HALF_SQUARE / 2;
    const s32 x = middle_x(a_tunnel), z = middle_z(a_tunnel);
    const s32 east = terrain::height_at(x + ASIDE, z), west = terrain::height_at(x - ASIDE, z);
    const s32 south = terrain::height_at(x, z + ASIDE), north = terrain::height_at(x, z - ASIDE);
    if (std::max(north, south) < std::max(west, east)) return east < west ? tunnel::WEST : tunnel::EAST;
    return south < north ? tunnel::NORTH : tunnel::SOUTH;
}

// ENG 80082D08
void read_tunnel(u32 a_tunnel, u32 in_file) {
    for (u32 offset = 0; offset < tunnel::FROM_FILE; offset += 4) mem_write32(a_tunnel + offset, mem_read32(in_file + offset));
    tunnel::word_16.set(a_tunnel, 0);
    tunnel::word_20.set(a_tunnel, 0);
    tunnel::half_24.set(a_tunnel, 1);
    for (s32 x = tunnel::left(a_tunnel); x <= tunnel::right(a_tunnel); x++)
        for (s32 z = tunnel::top(a_tunnel); z <= tunnel::bottom(a_tunnel); z++)
            terrain::keep_square(x * HALF_SQUARE - (s32)MAP_HX, z * HALF_SQUARE - (s32)MAP_HZ, true);
    tunnel::mouth.set(a_tunnel, side_of_mouth(a_tunnel));
}

}  // namespace

void read_outlines(u32 lands_in_file) {
    const u32 part = part_of_level(level_part::OUTLINES);
    const u32 count = level_part::count(part);
    mem_write32(OUTLINE_COUNT, count);
    const u32 outlines = battle_storage::take(count * route::OUTLINE_SIZE);
    mem_write32(OUTLINES, outlines);
    u32 in_file = part + level_part::RECORDS;
    for (u32 i = 0; i < count; i++) {
        const u32 outline = outlines + i * route::OUTLINE_SIZE;
        route::routines.set(outline, ROUTINES_OF_OUTLINE);
        in_file = read_route(outline, in_file);
    }
    read_rounds();
    read_lands(lands_in_file);
}

void read_rounds() {
    constexpr u32 KIND_BYTES = 4;
    const u32 part = part_of_level(level_part::ROUNDS);
    const u32 count = level_part::count(part);
    mem_write32(ROUND_COUNT, count);
    u32 in_file = part + level_part::RECORDS;
    for (u32 i = 0; i < count; i++) {
        route::kind.set(round_at(i), mem_read32(in_file));
        in_file = read_route(round_at(i), in_file + KIND_BYTES);
    }
}

void read_lands(u32 file) {
    const u32 count = level_part::count(file);
    mem_write32(LAND_COUNT, count);
    const u32 lands = count ? battle_storage::take(count * land::SIZE) : 0;
    mem_write32(LANDS, lands);
    u32 in_file = file + level_part::RECORDS;
    for (u32 i = 0; i < count; i++) in_file = read_land(lands + i * land::SIZE, in_file, i);
}

u32 round_numbered(u32 number) { return number ? round_at(number - 1) : 0; }

u32 nearest_round(const Vector& place) {
    u32 nearest = 0, least = NOTHING_NEARER;
    for (u32 i = 0; i < mem_read32(ROUND_COUNT); i++) {
        const u32 first = route::points(round_at(i));
        const s32 off_x = shots::apart(place.x, (s16)route_point::x(first));
        // the port made only x ready for a larger map
        const s32 off_z = (s16)(place.z - (s16)route_point::z(first));
        const u32 distance = (u32)(off_x * off_x) + (u32)(off_z * off_z);
        if (distance >= least) continue;
        least = distance;
        nearest = round_at(i);
    }
    return nearest;
}

void read_tunnels() {
    const u32 part = part_of_level(level_part::TUNNELS);
    const u32 count = level_part::count(part);
    mem_write32(TUNNEL_COUNT, count);
    mem_write32(TUNNELS, count ? battle_storage::take(count * tunnel::SIZE) : 0);
    for (u32 i = 0; i < count; i++) read_tunnel(tunnel_numbered(i), part + level_part::RECORDS + i * tunnel::FROM_FILE);
}

u32 tunnel_at(u32 x, u32 z) { return tunnel_among(x, z, x, z); }

u32 tunnel_between(u32 x, u32 z, u32 other_x, u32 other_z) {
    return tunnel_among(std::min(x, other_x), std::min(z, other_z), std::max(x, other_x), std::max(z, other_z));
}

Vector mouth_of_tunnel(u32 a_tunnel) {
    const auto edge_x = [&](s32 half_square) { return half_square * HALF_SQUARE - (s32)MAP_HX; };
    const auto edge_z = [&](s32 half_square) { return half_square * HALF_SQUARE - (s32)MAP_HZ; };
    s32 x = middle_x(a_tunnel), z = middle_z(a_tunnel);
    switch (tunnel::mouth(a_tunnel)) {
        case tunnel::EAST: x = edge_x(tunnel::right(a_tunnel) + 1); break;
        case tunnel::WEST: x = edge_x(tunnel::left(a_tunnel)); break;
        case tunnel::SOUTH: z = edge_z(tunnel::bottom(a_tunnel) + 1); break;
        default: z = edge_z(tunnel::top(a_tunnel)); break;
    }
    return {x, terrain::height_at(x, z), z};
}

Vector middle_of_tunnel(u32 a_tunnel) { return {middle_x(a_tunnel), 0, middle_z(a_tunnel)}; }

u32 nearest_tunnel(const Vector& place) {
    u32 nearest = 0, least = ~0u;
    for (u32 i = 0; i < mem_read32(TUNNEL_COUNT); i++) {
        const u32 a_tunnel = tunnel_numbered(i);
        if (!tunnel::open(a_tunnel)) continue;
        const s32 x = (s16)(place.x - middle_x(a_tunnel)), z = (s16)(place.z - middle_z(a_tunnel));
        const u32 distance = (u32)(x * x) + (u32)(z * z);   // squared
        if (distance >= least) continue;
        least = distance;
        nearest = a_tunnel;
    }
    return nearest;
}

} // namespace level

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void level_outlines_read(CPU* c) { level::read_outlines(c->r[4]); }                                         // ENG 80081DDC
void level_rounds_read(CPU*) { level::read_rounds(); }                                                      // ENG 80081ED0
void level_lands_read(CPU* c) { level::read_lands(c->r[4]); }                                               // ENG 80081F60
u32 level_round_numbered(CPU* c) { return level::round_numbered(c->r[4] & 0xFF); }                          // ENG 80082054
u32 level_round_nearest(CPU* c) { return level::nearest_round(shots::vector_at(c->r[4])); }                 // ENG 80082088
void level_tunnels_read(CPU*) { level::read_tunnels(); }                                                    // ENG 80082AB4
u32 level_tunnel_at(CPU* c) { return level::tunnel_at((u16)c->r[4], (u16)c->r[5]); }                        // ENG 80082B88
u32 level_tunnel_between(CPU* c) {                                                                          // ENG 80082C28
    return level::tunnel_between((u16)c->r[4], (u16)c->r[5], (u16)c->r[6], (u16)c->r[7]);
}
void level_tunnel_mouth(CPU* c) { shots::write_vector(c->r[5], level::mouth_of_tunnel(c->r[4])); }          // ENG 80082FB8
void level_tunnel_middle(CPU* c) { shots::write_vector(c->r[5], level::middle_of_tunnel(c->r[4])); }        // ENG 800830C4
u32 level_tunnel_nearest(CPU* c) { return level::nearest_tunnel(shots::vector_at(c->r[4])); }               // ENG 80083100
