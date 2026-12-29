// level_ways.cpp - the rewrite's rules family: what a level says of the ways on its map. The outlines of what stands in the
// way, the rounds its units make, the edges of its high land, and its tunnels.
#include "game/battle/memory/battle_storage.h"
#include "level_parts.h"
#include "game/battle/physics/physics.h"
#include "game/battle/teams/teams.h"

namespace {

using physics::Vector;

const u32 OUTLINE_COUNT = ra(0x800BFED0u), OUTLINES = ra(0x800BFECCu);   // -> routes of OUTLINE_SIZE
const u32 ROUND_COUNT = ra(0x800BFEDCu), ROUNDS = ra(0x800BC130u);       // the routes themselves, of ROUND_SIZE: room for ten
const u32 LAND_COUNT = ra(0x800BFED4u), LANDS = ra(0x800BFED8u);         // -> land
const u32 TUNNEL_COUNT = ra(0x800BFEECu), TUNNELS = ra(0x800BFEE8u);     // -> tunnel
const u32 ROUTINES_OF_OUTLINE = ra(0x800C46ECu);

const u32 ROUTINE_ADD_LINES_TO_SECTOR = ra(0x8006E974u);   // (sector, which list of it, -> land_lines)
const u32 ROUTINE_MARK_GROUND = ra(0x800A79F4u);           // (x, z, 1): sets two bits in the corners of the square there
constexpr u32 LINES_OF_LAND = 9;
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
u32 read_land(CPU* c, u32 a_land, u32 in_file, u32 number) {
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
        c->r[6] = lines;
        call_game(c, ROUTINE_ADD_LINES_TO_SECTOR, physics::sector_numbered(land_lines::sector(lines)), LINES_OF_LAND);
        land_lines::land.set(lines, number);
    }
    return next;
}

// ---------------------------------------------------------------- where a line crosses an edge of the land
struct Crossing { s32 way, along; };           // both as shares of land_crossing::ALL
constexpr u32 SHARE_BITS = 9;

// How much of `whole` a part of it is, as a share. The game keeps to 32 bits by giving up the low bits of the larger ones
s32 share_of(s32 part, s32 whole) {
    constexpr s32 SMALL = 4096, STILL_FITS = 0x3FFFFF;
    if (whole > SMALL) whole >>= SHARE_BITS;
    else if (part <= STILL_FITS) part = product(part, land_crossing::ALL);
    const s32 share = part / whole;
    return share > land_crossing::ALL ? land_crossing::ALL : share;
}

// Seen from above, where a way from a place crosses the line from one corner to another. false: it does not
bool find_crossing(const Vector& place, const Vector& way, const Vector& corner, const Vector& side, Crossing& found) {
    const Vector off = physics::way_between(corner, place);
    s32 whole = product(way.x, side.z) - product(way.z, side.x);
    s32 part = product(side.x, off.z) - product(side.z, off.x);
    if (whole < 0) {
        whole = -whole;
        part = -part;
    }
    if (!whole || part <= 0 || part > whole) return false;
    found.way = share_of(part, whole);
    const bool more_along_x = std::abs(side.z) < std::abs(side.x);
    const s32 way_along = more_along_x ? way.x : way.z, off_along = more_along_x ? off.x : off.z;
    const s32 side_along = more_along_x ? side.x : side.z;
    found.along = (product(found.way, way_along) + product(off_along, land_crossing::ALL)) / side_along;
    return found.along >= 0 && found.along <= land_crossing::ALL;
}

s32 part_of(s32 length, s32 share) { return product(length, share) >> SHARE_BITS; }

// ---------------------------------------------------------------- tunnels
constexpr s32 HALF_SQUARE = 256;

u32 tunnel_at(u32 place) { return mem_read32(TUNNELS) + place * tunnel::SIZE; }

// The first open tunnel that has some of these half squares, 0 none
u32 tunnel_among(u32 left, u32 top, u32 right, u32 bottom) {
    if (!mem_read32(TUNNELS)) return 0;
    for (u32 i = 0; i < mem_read32(TUNNEL_COUNT); i++) {
        const u32 a_tunnel = tunnel_at(i);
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
u32 side_of_mouth(CPU* c, u32 a_tunnel) {
    constexpr s32 ASIDE = HALF_SQUARE / 2;
    const s32 x = middle_x(a_tunnel), z = middle_z(a_tunnel);
    const StackRoom place(c, position::SIZE);
    const auto height_at = [&](s32 at_x, s32 at_z) {
        position::x.set(place.address(), at_x);
        position::z.set(place.address(), at_z);
        return ground_height(c, place.address());
    };
    const s32 east = height_at(x + ASIDE, z), west = height_at(x - ASIDE, z);
    const s32 south = height_at(x, z + ASIDE), north = height_at(x, z - ASIDE);
    if (std::max(north, south) < std::max(west, east)) return east < west ? tunnel::WEST : tunnel::EAST;
    return south < north ? tunnel::NORTH : tunnel::SOUTH;
}

// ENG 80082D08
void read_tunnel(CPU* c, u32 a_tunnel, u32 in_file) {
    for (u32 offset = 0; offset < tunnel::FROM_FILE; offset += 4) mem_write32(a_tunnel + offset, mem_read32(in_file + offset));
    tunnel::word_16.set(a_tunnel, 0);
    tunnel::word_20.set(a_tunnel, 0);
    tunnel::half_24.set(a_tunnel, 1);
    for (s32 x = tunnel::left(a_tunnel); x <= tunnel::right(a_tunnel); x++) {
        for (s32 z = tunnel::top(a_tunnel); z <= tunnel::bottom(a_tunnel); z++) {
            c->r[6] = 1;
            call_game(c, ROUTINE_MARK_GROUND, x * HALF_SQUARE - (s32)MAP_HX, z * HALF_SQUARE - (s32)MAP_HZ);
        }
    }
    tunnel::mouth.set(a_tunnel, side_of_mouth(c, a_tunnel));
}

}  // namespace

// ENG 80081DDC (the level's edges of the land)
void level_outlines_read(CPU* c) {
    const u32 lands_in_file = c->r[4];
    const u32 part = part_of_level(c, level_part::OUTLINES);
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
    call_game(c, ra(0x80081ED0u));
    call_game(c, ra(0x80081F60u), lands_in_file);
}

// ENG 80081ED0 (): the rounds
void level_rounds_read(CPU* c) {
    constexpr u32 KIND_BYTES = 4;
    const u32 part = part_of_level(c, level_part::ROUNDS);
    const u32 count = level_part::count(part);
    mem_write32(ROUND_COUNT, count);
    u32 in_file = part + level_part::RECORDS;
    for (u32 i = 0; i < count; i++) {
        route::kind.set(round_at(i), mem_read32(in_file));
        in_file = read_route(round_at(i), in_file + KIND_BYTES);
    }
}

// ENG 80081F60 (the level's edges of the land)
void level_lands_read(CPU* c) {
    const u32 part = c->r[4];
    const u32 count = level_part::count(part);
    mem_write32(LAND_COUNT, count);
    const u32 lands = count ? battle_storage::take(count * land::SIZE) : 0;
    mem_write32(LANDS, lands);
    u32 in_file = part + level_part::RECORDS;
    for (u32 i = 0; i < count; i++) in_file = read_land(c, lands + i * land::SIZE, in_file, i);
}

// ENG 80082054 (a number from 1 on, 0 none) -> that round, 0 none
u32 level_round_numbered(CPU* c) {
    const u32 number = c->r[4] & 0xFF;
    return number ? round_at(number - 1) : 0;
}

// ENG 80082088 (-> a place) -> the round whose first point is nearest to it, 0 when the level has none
u32 level_round_nearest(CPU* c) {
    const u32 place = c->r[4];
    u32 nearest = 0, least = NOTHING_NEARER;
    for (u32 i = 0; i < mem_read32(ROUND_COUNT); i++) {
        const u32 first = route::points(round_at(i));
        const s32 off_x = shots::apart(position::x(place), (s16)route_point::x(first));
        // the port made only x ready for a larger map
        const s32 off_z = (s16)(position::z(place) - (s16)route_point::z(first));
        const u32 distance = (u32)(off_x * off_x) + (u32)(off_z * off_z);
        if (distance >= least) continue;
        least = distance;
        nearest = round_at(i);
    }
    return nearest;
}

// ENG 800826CC (land_lines, -> a place, -> the way from it, -> where to write x and z of the crossing, land_crossing,
// 1: note a crossing further on too) -> the share of the way up to the nearest line it crosses from outside, NONE; 0 when one
// further on was noted after it. The caller has filled in the crossing.
u32 level_land_crossed(CPU* c) {
    constexpr s32 NONE = 0x7FFFFFFF;
    constexpr u32 FIFTH_ARGUMENT = 16, SIXTH_ARGUMENT = 20;
    const u32 lines = c->r[4], where_to_write = c->r[7], crossing = mem_read32(c->r[29] + FIFTH_ARGUMENT);
    const Vector place = shots::vector_at(c->r[5]), way = shots::vector_at(c->r[6]);
    const bool notes_far_line = mem_read32(c->r[29] + SIXTH_ARGUMENT) != 0;
    const u32 a_land = mem_read32(LANDS) + land_lines::land(lines) * land::SIZE;
    const auto corner_at = [&](u32 number) { return shots::vector_at(land::corners(a_land) + number * land::CORNER_SIZE); };
    land_crossing::land.set(crossing, a_land);
    s32 answer = NONE;
    for (u32 i = 0; i < land_lines::count(lines); i++) {
        const u32 line = lines + land_lines::LINES + i * land_lines::LINE_SIZE;
        const Vector corner = corner_at(land_lines::from(line));
        const Vector side = physics::way_between(corner, corner_at(land_lines::to(line)));
        Crossing found;
        if (!find_crossing(place, way, corner, side, found)) continue;
        if (found.way < land_crossing::way(crossing)) {
            const Vector outward = shots::vector_at(land::outward(a_land) + land_lines::from(line) * land::CORNER_SIZE);
            const bool comes_from_outside = product(way.x, outward.x) + product(way.z, outward.z) < 0;
            if (!comes_from_outside) continue;
            position::x.set(where_to_write, corner.x + part_of(side.x, found.along));
            position::z.set(where_to_write, corner.z + part_of(side.z, found.along));
            land_crossing::way.set(crossing, found.way);
            land_crossing::along.set(crossing, found.along);
            land_crossing::line.set(crossing, line);
            answer = found.way;
        } else if (notes_far_line && found.way > land_crossing::far_way(crossing)) {
            land_crossing::far_way.set(crossing, found.way);
            land_crossing::far_along.set(crossing, found.along);
            land_crossing::far_line.set(crossing, line);
            answer = 0;
        }
    }
    return (u32)answer;
}

// ENG 80082AB4 (): the tunnels
void level_tunnels_read(CPU* c) {
    const u32 part = part_of_level(c, level_part::TUNNELS);
    const u32 count = level_part::count(part);
    mem_write32(TUNNEL_COUNT, count);
    mem_write32(TUNNELS, count ? battle_storage::take(count * tunnel::SIZE) : 0);
    for (u32 i = 0; i < count; i++) read_tunnel(c, tunnel_at(i), part + level_part::RECORDS + i * tunnel::FROM_FILE);
}

// ENG 80082B88 (x, z of a half square) -> the open tunnel there, 0 none
u32 level_tunnel_at(CPU* c) {
    const u32 x = (u16)c->r[4], z = (u16)c->r[5];
    return tunnel_among(x, z, x, z);
}

// ENG 80082C28 (x and z of a half square, x and z of another) -> an open tunnel in the box between them, 0 none
u32 level_tunnel_between(CPU* c) {
    const u32 x = (u16)c->r[4], z = (u16)c->r[5], other_x = (u16)c->r[6], other_z = (u16)c->r[7];
    return tunnel_among(std::min(x, other_x), std::min(z, other_z), std::max(x, other_x), std::max(z, other_z));
}

// ENG 80082FB8 (tunnel, where to write): the middle of the side its mouth is on, on the ground
void level_tunnel_mouth(CPU* c) {
    const u32 a_tunnel = c->r[4], place = c->r[5];
    const auto edge_x = [&](s32 half_square) { return half_square * HALF_SQUARE - (s32)MAP_HX; };
    const auto edge_z = [&](s32 half_square) { return half_square * HALF_SQUARE - (s32)MAP_HZ; };
    s32 x = middle_x(a_tunnel), z = middle_z(a_tunnel);
    switch (tunnel::mouth(a_tunnel)) {
        case tunnel::EAST: x = edge_x(tunnel::right(a_tunnel) + 1); break;
        case tunnel::WEST: x = edge_x(tunnel::left(a_tunnel)); break;
        case tunnel::SOUTH: z = edge_z(tunnel::bottom(a_tunnel) + 1); break;
        default: z = edge_z(tunnel::top(a_tunnel)); break;
    }
    position::x.set(place, x);
    position::z.set(place, z);
    position::y.set(place, ground_height(c, place));
}

// ENG 800830C4 (tunnel, where to write): its middle, at height 0
void level_tunnel_middle(CPU* c) {
    const u32 a_tunnel = c->r[4], place = c->r[5];
    position::x.set(place, middle_x(a_tunnel));
    position::y.set(place, 0);
    position::z.set(place, middle_z(a_tunnel));
}

// ENG 80083100 (place) -> the open tunnel whose middle is the nearest, 0 none
u32 level_tunnel_nearest(CPU* c) {
    const u32 place = c->r[4];
    u32 nearest = 0, least = ~0u;
    for (u32 i = 0; i < mem_read32(TUNNEL_COUNT); i++) {
        const u32 a_tunnel = tunnel_at(i);
        if (!tunnel::open(a_tunnel)) continue;
        const s32 x = (s16)(position::x(place) - middle_x(a_tunnel)), z = (s16)(position::z(place) - middle_z(a_tunnel));
        const u32 distance = (u32)(x * x) + (u32)(z * z);   // squared
        if (distance >= least) continue;
        least = distance;
        nearest = a_tunnel;
    }
    return nearest;
}
