// ground_squares.cpp - the rewrite, family OURS_GROUND: what is asked of the ground (ground.h): which way it leans, whether it is
// too steep to stand on, of what kind it is, and what stands nearest.
#include "ground.h"
#include "units.h"
#include <algorithm>

namespace terrain {

Heights heights_of(Cell of) {
    using ground_corner_point::height;
    const u32 first = corner(of), below = corner({of.column, of.row + 1});
    return {height(first), height(first + ground_corner_point::SIZE), height(below), height(below + ground_corner_point::SIZE)};
}

// ---------------------------------------------------------------- the two triangles of a square
Triangle triangle_under(u32 the_square, s32 x, s32 z) {
    const u32 shape = ground_square::shape(the_square);
    if (!(shape & ground_square::FOLDED)) return FIRST;
    const s32 into_x = from_edge_x(x) & (SQUARE - 1), into_z = from_edge_z(z) & (SQUARE - 1);
    const bool in_second = shape & ground_square::OTHER_FOLD ? into_x + into_z >= SQUARE : into_z < into_x;
    return in_second ? SECOND : FIRST;
}

constexpr s32 UPRIGHT_UNIT = 16;                // what one of ground_square::upright is, of 4096
constexpr s32 STRAIGHT_UP = 255 * UPRIGHT_UNIT; // the most it can say: then the direction leans nowhere
constexpr u32 ANGLES = 1 << ground_square::ANGLE_BITS, ANGLE_UNIT = 4096 / ANGLES;

Vector square_to(CPU* c, u32 the_square, Triangle which) {
    const s32 up = ground_square::upright(the_square, which) * UPRIGHT_UNIT;
    if (up == STRAIGHT_UP) return {0, -up, 0};
    const u32 ROUTINE_SQUARE_ROOT = ra(0x80023180u);   // (a number)
    const s32 aside = (s32)shots::call_game(c, ROUTINE_SQUARE_ROOT, (u32)(shots::ONE * shots::ONE - up * up));
    const s32 angle = (s32)((u32)(ground_square::shape(the_square) >> ground_square::ANGLE_SHIFT[which]) % ANGLES * ANGLE_UNIT);
    return {shots::sine(angle) * aside >> 12, -up, shots::cosine(angle) * aside >> 12};
}

void keep_direction(CPU* c, u32 the_square, Triangle which, s32 upwards, s32 x, s32 z) {
    const u32 most = shots::ONE - 1;
    ground_square::upright.set(the_square, which, (u8)(std::min((u32)upwards, most) / UPRIGHT_UNIT));
    if (!x && !z) return;
    const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);      // (x, z) -> the angle of that direction
    const u32 angle = shots::call_game(c, ROUTINE_ANGLE_OF, (u32)x, (u32)z) / ANGLE_UNIT % ANGLES;
    const u32 shift = ground_square::ANGLE_SHIFT[which];
    ground_square::shape.set(the_square, (u16)((ground_square::shape(the_square) & ~((ANGLES - 1) << shift)) | angle << shift));
}

IntoGround directions_into(const Heights& heights, u32 shape) {
    const auto into = [](s32 up_along_x, s32 up_along_z) {
        return Vector{up_along_x * SQUARE >> 12, SQUARE * SQUARE >> 12, up_along_z * SQUARE >> 12};
    };
    const s32 near_x = heights.first - heights.far_x, far_x = heights.far_z - heights.last;    // along x, at each end of z
    const s32 near_z = heights.first - heights.far_z, far_z = heights.far_x - heights.last;    // along z, at each end of x
    const bool other_fold = (shape & ground_square::FOLD) == ground_square::FOLD;
    return {{into(other_fold ? near_x : far_x, near_z), into(other_fold ? far_x : near_x, far_z)}};
}

// ---------------------------------------------------------------- the kinds of ground
// Four to a square, row by row from the map's least x and z
u32 kind_at(const Vector& place) {
    const u32 KINDS = ra(0x800BB3F8u);                 // -> a byte each
    const s32 column = from_edge_x(place.x) / HALF_SQUARE, row = from_edge_z(place.z) / HALF_SQUARE;
    if (column < 0 || column >= (s32)MAP_W * 2 || row < 0 || row >= (s32)MAP_H * 2) return 0;
    return mem_read8(mem_read32(KINDS) + (u32)row * MAP_W * 2 + (u32)column);
}

namespace {

// ---------------------------------------------------------------- the part of the map that is in use
const u32 LEAST_X = ra(0x800BE008u), LEAST_Z = ra(0x800BE010u), END_X = ra(0x800BE01Cu), END_Z = ra(0x800BE024u);

s32 kept_between(s32 place, u32 least_at, u32 end_at) {
    const s32 least = (s16)mem_read16(least_at), end = (s16)mem_read16(end_at);
    if (place <= least) return least + 1;
    return place < end ? place : end - 1;
}

// No one can stand on a triangle the corners of which are further apart in height
constexpr s32 TOO_STEEP = 880;

} // namespace

// ---------------------------------------------------------------- the game's routines
// ENG 800A9794 (x, z, -> where to): the direction square to the ground there
void direction_at(CPU* c) {
    const s32 x = (s32)c->r[4], z = (s32)c->r[5];
    const u32 the_square = square(square_with(x, z));
    write_vector(c->r[6], square_to(c, the_square, triangle_under(the_square, x, z)));
}

// ENG 800A9858 (x, z): whether no one can stand there
u32 is_too_steep(CPU* c) {
    const s32 x = (s32)c->r[4], z = (s32)c->r[5];
    constexpr s32 SQUARE_BITS = 9;
    const Cell at = {from_edge_x(x) >> SQUARE_BITS, from_edge_z(z) >> SQUARE_BITS};
    const u32 the_square = square(at), shape = ground_square::shape(the_square);
    Heights of = heights_of(at);
    // of a folded square only the triangle it is in counts: the corner that is not in it is taken to be as high as another
    if (shape & ground_square::FOLDED) {
        const Triangle which = triangle_under(the_square, x, z);
        if (shape & ground_square::OTHER_FOLD) {
            if (which == SECOND) of.first = of.last;
            else of.last = of.first;
        } else {
            if (which == SECOND) of.far_z = of.far_x;
            else of.far_x = of.far_z;
        }
    }
    const auto [highest, lowest] = std::minmax({of.first, of.far_x, of.far_z, of.last});
    return highest < lowest - TOO_STEEP;
}

// ENG 800AC6C4 (-> a place)
u32 kind_of_ground(CPU* c) { return kind_at(vector_at(c->r[4])); }

// ENG 800ABE48 (-> a place): it is brought back to half a square from the map's edge
void keep_on_map(CPU* c) {
    const Vector place = vector_at(c->r[4]);
    const s32 most_x = (s32)MAP_HX - HALF_SQUARE, most_z = (s32)MAP_HZ - HALF_SQUARE;
    write_vector(c->r[4], {std::clamp(place.x, -most_x, most_x), place.y, std::clamp(place.z, -most_z, most_z)});
}

// ENG 800AB26C (column, row, end column, end row): the part of the map in use from now on, in blocks of 8 squares
void set_part_in_use(CPU* c) {
    constexpr s32 BLOCK = 8 * SQUARE;
    const auto edge = [&](u32 argument, u32 half_the_map) { return (s16)c->r[argument] * BLOCK - (s32)half_the_map; };
    const s32 least_x = edge(4, MAP_HX), least_z = edge(5, MAP_HZ), end_x = edge(6, MAP_HX), end_z = edge(7, MAP_HZ);
    mem_write16(LEAST_X, (u16)least_x);
    mem_write16(LEAST_Z, (u16)least_z);
    mem_write16(END_X, (u16)end_x);
    mem_write16(END_Z, (u16)end_z);
    // units stay half a square within it
    const u32 ROUTINE_KEEP_UNITS_WITHIN = ra(0x800E3EC0u);   // (least x, least z, most x, most z)
    const auto within = [](s32 place) { return (u32)(s32)(s16)place; };
    shots::call_game(c, ROUTINE_KEEP_UNITS_WITHIN, within(least_x + HALF_SQUARE), within(least_z + HALF_SQUARE), within(end_x - HALF_SQUARE),
                     within(end_z - HALF_SQUARE));
}

// ENG 800AB83C (a thing, -> where to, an angle): the place beside it that way, a quarter of a square off its body. Its height is
// not known: it is 0
void place_beside(CPU* c) {
    const u32 one = c->r[4], to = c->r[5], the_body = one + thing::BODY;
    const s32 angle = thing::facing(one) + (s16)c->r[6];
    constexpr s32 AWAY = 128;
    Vector from = vector_at(one + thing::POSITION);
    s32 distance = AWAY;
    if (body::shape(the_body) == body::BOX) from = vector_at(body::front_x.at(the_body));
    else {
        const u32 ROUTINE_BODY_EDGE = ra(0x80080F24u);   // (a body, an angle): how far its outline is from its middle
        distance = (s16)(shots::call_game(c, ROUTINE_BODY_EDGE, the_body, 0) + AWAY);
    }
    const s32 x = (s16)(from.x + (shots::sine(angle) * distance >> 12)), z = (s16)(from.z + (shots::cosine(angle) * distance >> 12));
    write_vector(to, {kept_between(x, LEAST_X, END_X), 0, kept_between(z, LEAST_Z, END_Z)});
}

// ENG 800ABD04 (a part of the level's file): -> what it says there
u32 part_of_level_at(CPU* c) {
    const u32 LEVEL = ra(0x800BE004u);                 // -> the file, which begins with how far each part is into it
    const u32 file = mem_read32(LEVEL);
    return file + mem_read32(file + c->r[4]);
}

// ENG 800ABD20 (-> where to, -> a place, a square of a distance, another): the scenery nearest to the place that can be aimed at, not
// nearer than the first and nearer than the second, unless that is 0. -> the square of its distance; nothing is written without one
u32 nearest_scenery(CPU* c) {
    const u32 FIRST_SCENERY = ra(0x800BB40Cu), SCENERY_COUNT = ra(0x800BE000u);
    const u32 to = c->r[4], least = c->r[6], end = c->r[7];
    const Vector place = vector_at(c->r[5]);
    u32 nearest = ~0u;
    u32 one = mem_read32(FIRST_SCENERY);
    for (u32 left = mem_read16(SCENERY_COUNT); left > 0; left--, one += scenery::SIZE) {
        if (scenery::flags(one) & scenery::NO_TARGET || watcher::number(one) == watcher::NO_NUMBER) continue;
        const Vector stands = vector_at(one + thing::POSITION);
        const s32 x = shots::apart(stands.x, place.x), y = shots::apart(stands.y, place.y), z = shots::apart(stands.z, place.z);
        const u32 distance = (u32)(x * x) + (u32)(y * y) + (u32)(z * z);
        if (distance >= nearest || distance < least || (end && distance >= end)) continue;
        mem_write32(to, one);
        nearest = distance;
    }
    return nearest;
}

// ENG 800A79F4 (x, z, whether): the corners of the square there keep their colour and their height, or do not
void keep_square(CPU* c) {
    constexpr u32 KEEPS = ground_corner_point::KEEPS_COLOUR | ground_corner_point::KEEPS_HEIGHT;
    const Cell at = square_with((s16)c->r[4], (s16)c->r[5]);
    for (s32 row = at.row; row <= at.row + 1; row++)
        for (s32 column = at.column; column <= at.column + 1; column++) {
            const u32 one = corner({column, row}), others = ground_corner_point::flags(one) & ~KEEPS;
            ground_corner_point::flags.set(one, (u16)(others | (c->r[6] ? KEEPS : 0)));
        }
}

} // namespace terrain
