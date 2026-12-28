// view_ground.cpp - the rewrite, family OURS_VIEW: the ground as a camera has to do with it. How high it is under a place,
// whether a place is on the map at all, and whether the ground stands between two places.
//
// The ground is a net of squares 512 wide with a height at each corner, down is more. A square is flat, or folded along
// one of its two diagonals.
#include "view_camera.h"
#include "view_frame.h"
#include "units.h"

namespace view_ours {
namespace {

using shots::Vector;

const u32 CORNERS = ra(0x800BB3E4u);            // -> 8 bytes each, row by row, a row has one more than squares: first the height, s16
const u32 SQUARES = ra(0x800BB3F4u);            // -> 16 bytes each, row by row
constexpr u32 CORNER_BYTES = 8, SQUARE_BYTES = 16;
constexpr u32 FOLD_OF_SQUARE = 10;              // u16 in a square: how it is folded, one of these,
constexpr u32 FOLD_BITS = 3;                    // and other bits
constexpr u32 IS_FOLDED = 1, FOLDED_FROM_FAR_X_TO_FAR_Z = 2;    // without the second: from its first corner to its last
constexpr s32 WIDE = 512, SQUARE_BITS = 9;

// The square under a place, and how far into it the place is
struct Square {
    u32 fold;
    s32 first, far_x, far_z, last;              // the heights of its corners: `last` is far along both
    s32 into_x, into_z;
};

Square square_under(const Vector& place) {
    const u32 x = (u16)(place.x + (s32)MAP_HX);
    const u32 z = (u16)(place.z + (s32)MAP_HZ);
    const u32 column = x >> SQUARE_BITS;
    const u32 row = z >> SQUARE_BITS;
    const u32 corner = mem_read32(CORNERS) + (u16)(row * (MAP_W + 1) + column) * CORNER_BYTES;
    const u32 below = corner + (MAP_W + 1) * CORNER_BYTES;
    const auto height = [](u32 at) { return (s32)(s16)mem_read16(at); };
    const u32 square = mem_read32(SQUARES) + (row * MAP_W + column) * SQUARE_BYTES;
    return {mem_read16(square + FOLD_OF_SQUARE) & FOLD_BITS,
            height(corner), height(corner + CORNER_BYTES), height(below), height(below + CORNER_BYTES),
            (s32)(x % WIDE), (s32)(z % WIDE)};
}

s32 height_in(const Square& of) {
    // How much it goes down along x and along z, each over a whole square
    const auto slope = [&](s32 along_x, s32 along_z) { return (along_x * of.into_x + along_z * of.into_z) / WIDE; };
    if (!(of.fold & IS_FOLDED)) return of.first + slope(of.far_x - of.first, of.far_z - of.first);
    if (of.fold & FOLDED_FROM_FAR_X_TO_FAR_Z) {
        if (of.into_x + of.into_z < WIDE) return of.first + slope(of.far_x - of.first, of.far_z - of.first);
        return of.far_z + of.far_x - of.last + slope(of.last - of.far_z, of.last - of.far_x);
    }
    if (of.into_z < of.into_x) return of.first + slope(of.far_x - of.first, of.last - of.far_x);
    return of.first + slope(of.last - of.far_z, of.far_z - of.first);
}

// ---------------------------------------------------------------- a line that must not go through the ground
// Between its folds the ground is even, so it is enough to look where the line crosses the squares' borders and
// diagonals: one kind of these after the other.
enum Crossing : u32 { BORDER_ACROSS_X, BORDER_ACROSS_Z, FOLD_ACROSS_SUM, FOLD_ACROSS_DIFFERENCE, CROSSINGS };

// How far along the way it crosses them a place is: such lines are all 512 apart
s32 way_across(Crossing kind, const Vector& place) {
    switch (kind) {
    case BORDER_ACROSS_X: return place.x;
    case BORDER_ACROSS_Z: return place.z;
    case FOLD_ACROSS_SUM: return place.x + place.z;
    default: return place.x - place.z;
    }
}

constexpr s32 HEAD_ROOM = 256;                  // so far over the first place the line begins

// The ground's height on the border or the fold itself. A square that is not folded there has none.
std::optional<s32> height_on(Crossing kind, const Square& of) {
    switch (kind) {
    case BORDER_ACROSS_X: return of.first + (of.far_z - of.first) * of.into_z / WIDE;
    case BORDER_ACROSS_Z: return of.first + (of.far_x - of.first) * of.into_x / WIDE;
    case FOLD_ACROSS_SUM:
        if (of.fold != (IS_FOLDED | FOLDED_FROM_FAR_X_TO_FAR_Z)) return std::nullopt;
        return of.far_z + (of.far_x - of.far_z) * of.into_x / WIDE;
    default:
        if (of.fold != IS_FOLDED) return std::nullopt;
        return of.first + (of.last - of.first) * of.into_x / WIDE;
    }
}

// Where the ground is that a place on such a line is in or under
std::optional<Vector> ground_at(Crossing kind, const Vector& place) {
    const std::optional<s32> height = height_on(kind, square_under(place));
    if (!height || place.y < *height) return std::nullopt;
    return Vector{place.x, (s16)*height, place.z};
}

Vector moved(const Vector& place, const Vector& way) {
    return {(s16)(place.x + way.x), (s16)(place.y + way.y), (s16)(place.z + way.z)};
}

std::optional<Vector> ground_at_crossings(Crossing kind, const Vector& from, const Vector& to) {
    const s32 begin = way_across(kind, from), end = way_across(kind, to);
    if (begin == end) return std::nullopt;
    const s32 past_last_line = begin & (WIDE - 1);
    const bool goes_up = begin < end;
    const s32 to_first_line = goes_up ? WIDE - past_last_line : past_last_line;
    const s32 length = abs(end - begin);
    if (length < to_first_line) return std::nullopt;
    const s32 lines = (length - to_first_line) / WIDE + 1;

    const Vector way = {shots::apart(to.x, from.x), shots::apart(to.y, from.y), shots::apart(to.z, from.z)};
    const auto part_of_way = [&](s32 part) { return Vector{way.x * part / length, way.y * part / length, way.z * part / length}; };
    const Vector step = part_of_way(WIDE);
    Vector place = moved({from.x, from.y - HEAD_ROOM, from.z}, part_of_way(to_first_line));
    for (s32 line = 0; line < lines; line++) {
        if (const std::optional<Vector> ground = ground_at(kind, place)) return ground;
        place = moved(place, step);
    }
    return std::nullopt;
}

} // namespace

s32 height_under(const Vector& place) { return (s16)height_in(square_under(place)); }

std::optional<Vector> ground_between(const Vector& from, const Vector& to) {
    for (u32 kind = 0; kind < CROSSINGS; kind++)
        if (const std::optional<Vector> ground = ground_at_crossings((Crossing)kind, from, to)) return ground;
    return std::nullopt;
}

// Two pictures the game puts where the ground is in the way: a dark red one on the line, a white one on the ground there
void show_ground_in_way(CPU* c, const Vector& ground) {
    const u32 ROUTINE_SHOW_PICTURE = ra(0x8008F188u);   // (-> a place, how big, which picture, its colours or OWN_COLOURS, a tint)
    const u32 SIZE = 128, PICTURE = 5, OWN_COLOURS = ~0u, RED = 0x0000FF, WHITE = 0xFFFFFF;
    const shots::StackRoom room(c, position::SIZE);
    const auto show = [&](s32 height, u32 tint) {
        shots::write_vector(room.address(), {ground.x, height, ground.z});
        shots::call_game(c, ROUTINE_SHOW_PICTURE, {room.address(), SIZE, PICTURE, OWN_COLOURS, tint});
    };
    show(ground.y, RED);
    show(height_under(ground), WHITE);
}

// ---------------------------------------------------------------- the game's routines
// ENG 800AB6B0 (-> a place)
u32 ground_height(CPU* c) { return (u32)height_under(shots::vector_at(c->r[4])); }

// ENG 800ABCBC (-> a place): whether it is on the map, whose very edge does not count
u32 is_on_map(CPU* c) {
    const Vector place = shots::vector_at(c->r[4]);
    return abs(place.x) < (s32)MAP_HX && abs(place.z) < (s32)MAP_HZ;
}

// ENG 800AC7B8 (-> a place, -> another): whether the ground is in the way
u32 is_ground_between(CPU* c) {
    const std::optional<Vector> ground = ground_between(shots::vector_at(c->r[4]), shots::vector_at(c->r[5]));
    if (ground) show_ground_in_way(c, *ground);
    return ground.has_value();
}

// ENG 800ACABC (-> a place on such a line, Crossing): whether it is in the ground; it is then put on it
u32 is_in_ground(CPU* c) {
    const u32 at = c->r[4];
    const std::optional<Vector> ground = ground_at((Crossing)c->r[5], shots::vector_at(at));
    if (!ground) return 0;
    show_ground_in_way(c, *ground);
    position::y.set(at, (s16)height_under(*ground));
    return 1;
}

} // namespace view_ours
