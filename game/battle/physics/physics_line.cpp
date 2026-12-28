// physics_line.cpp - the rewrite, family OURS_PHYSICS: the first thing on the straight way from one place to another, and where
// the high ground ends on it. With these the computer sees whether it can walk or shoot somewhere, and a ray finds what it strikes.
// Each routine here stands for one of the game's (recomp/physics.inc) and leaves the same memory, the game's mistakes
// included: online play and the recorded results depend on what is found.
// The game also asks ENG 80091C64 for a list of scenery to look at whatever sector it is in. Nothing ever puts anything in
// that list, so it is not here.
#include "physics.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <bitset>
#include <cstdlib>
#include <optional>

namespace physics {
namespace {

using shots::vector_at;

constexpr s32 WHOLE = 512;                                       // of a way, or of a line at which the ground ends
constexpr u32 FARTHEST = ~0u;

// What the last way asked for in first_on_way met of the ends of the ground: the computer goes along them
const u32 GROUND_END_MET = ra(0x800BE7DCu);                      // 1 it did
const u32 GROUND_SHAPE_MET = ra(0x800BE7E0u);                    // -> ground_shape
const u32 GROUND_END = ra(0x800BE7E4u);                          // ground_end
const u32 GROUND_SHAPES = ra(0x800BFED8u);                       // -> the level's

struct Search {
    u32 kinds;                                                   // a bit for each ThingKind, and LINES_ONLY
    Vector from, to;
    u32 ignored;                                                 // a thing that does not count, or 0
    std::optional<s32> height;                                   // the way is level, so much over where each thing stands
};

u32 shape_of(u32 ground_line) { return mem_read32(GROUND_SHAPES) + ground_line::shape(ground_line) * ground_shape::SIZE; }

// ---------------------------------------------------------------- the ends of the ground
// ground_end, while it is being found
struct GroundEnd {
    u32 shape = 0, from = 0, to = 0;
    s32 from_share = 0xFFFF, to_share = 0;
    u32 from_side = 0, to_side = 0;
    Vector place = {0, 0, 0};                                    // where the way goes off the high ground; y is not worked out
};

// Where a way crosses the line between two corners: the share of each that lies before that
struct Crossing { s32 of_way, of_line; };

// The larger number is first brought down, or the smaller one up, so that the console's 32 bits hold both
s32 share_of_way(s32 before, s32 whole) {
    constexpr s32 LARGE = 4096, LARGEST_TO_SHIFT = 0x3FFFFF;
    if (whole > LARGE) whole >>= 9;
    else if (before <= LARGEST_TO_SHIFT) before <<= 9;
    return std::min(before / whole, WHOLE);
}

std::optional<Crossing> crossing_of(const Vector& from, const Vector& way, const Vector& corner, const Vector& next_corner) {
    const Vector line = way_between(corner, next_corner);
    const s32 whole = product(way.x, line.z) - product(way.z, line.x);
    if (!whole) return std::nullopt;                             // they run side by side
    const Vector start = way_between(corner, from);
    const s32 before = product(line.x, start.z) - product(line.z, start.x);
    const bool is_on_way = whole < 0 ? before < 0 && before >= whole : before > 0 && before <= whole;
    if (!is_on_way) return std::nullopt;

    const s32 of_way = share_of_way(abs(before), abs(whole));
    const bool along_x = abs(line.z) < abs(line.x);
    const s32 of_line = along_x ? (product(of_way, way.x) + start.x * WHOLE) / line.x : (product(of_way, way.z) + start.z * WHOLE) / line.z;
    if (of_line < 0 || of_line > WHOLE) return std::nullopt;
    return Crossing{of_way, of_line};
}

// ENG 800826CC: looks at one ground_line. True if the way goes off the high ground there before the place that `met` has, or
// (when asked for the last one too) crosses it after the last one that `met` has
enum Wanted { THE_FIRST, FIRST_AND_LAST };
bool look_at_ground_line(u32 ground_line, const Vector& from, const Vector& way, GroundEnd& met, Wanted wanted) {
    const u32 shape = shape_of(ground_line);
    const u32 points = ground_shape::points(shape);
    bool found = false;
    for (u32 i = 0; i < ground_line::count(ground_line); i++) {
        const u32 corner = ground_line + ground_line::CORNERS + i * ground_corner::SIZE;
        const Vector here = vector_at(points + ground_corner::point(corner) * position::SIZE);
        const Vector there = vector_at(points + ground_corner::next_point(corner) * position::SIZE);
        const std::optional<Crossing> crossing = crossing_of(from, way, here, there);
        if (!crossing) continue;
        if (crossing->of_way < met.from_share) {
            const Vector outwards = vector_at(ground_shape::outwards(shape) + ground_corner::point(corner) * position::SIZE);
            if (product(way.x, outwards.x) + product(way.z, outwards.z) >= 0) continue;
            const Vector line = way_between(here, there);
            met.place = {(s16)(here.x + (line.x * crossing->of_line >> 9)), 0, (s16)(here.z + (line.z * crossing->of_line >> 9))};
            met.shape = shape;
            met.from = corner;
            met.from_share = crossing->of_way;
            met.from_side = (u32)crossing->of_line;
        } else if (wanted == FIRST_AND_LAST && crossing->of_way > met.to_share) {
            met.to = corner;
            met.to_share = crossing->of_way;
            met.to_side = (u32)crossing->of_line;
        } else {
            continue;
        }
        found = true;
    }
    return found;
}

GroundEnd read_ground_end() {
    GroundEnd met;
    met.shape = ground_end::shape(GROUND_END);
    met.from = ground_end::from(GROUND_END);
    met.to = ground_end::to(GROUND_END);
    met.from_share = ground_end::from_share(GROUND_END);
    met.to_share = ground_end::to_share(GROUND_END);
    met.from_side = ground_end::from_side(GROUND_END);
    met.to_side = ground_end::to_side(GROUND_END);
    return met;
}

void write_ground_end(const GroundEnd& met) {
    ground_end::shape.set(GROUND_END, met.shape);
    ground_end::from.set(GROUND_END, met.from);
    ground_end::to.set(GROUND_END, met.to);
    ground_end::from_share.set(GROUND_END, (u16)met.from_share);
    ground_end::to_share.set(GROUND_END, (u16)met.to_share);
    ground_end::from_side.set(GROUND_END, (u16)met.from_side);
    ground_end::to_side.set(GROUND_END, (u16)met.to_side);
}

// ENG 8006F124: the ground_line of a sector that the way goes off first, 0 none
struct GroundLineMet { u32 line = 0, distance_squared = 0; };
GroundLineMet first_ground_line(u32 the_sector, const Vector& from, const Vector& to) {
    const Vector way = way_between(from, to);
    GroundEnd met;
    GroundLineMet first;
    for (u32 link = list_ends::first(the_sector + sector::LINES); link; link = line_link::next(link))
        if (look_at_ground_line(line_link::line(link), from, way, met, THE_FIRST)) first.line = line_link::line(link);
    if (!first.line) return first;
    write_ground_end(met);
    ground_end::followed.set(GROUND_END, 0);
    Vector there = way_between_on_a_small_map(from, met.place);
    there.y = 0;
    first.distance_squared = squared(there);
    return first;
}

// ---------------------------------------------------------------- things
bool line_touches_thing(CPU* c, const Line& line, u32 one) {
    const u32 whole = one + thing::BODY;
    if (!line_touches(c, line, whole)) return false;
    if (!body::next(whole)) return true;
    for (u32 part = body::next(whole); part; part = body::next(part))
        if (line_touches(c, line, part)) return true;
    return false;
}

// ENG 8006EE2C: the nearest of what a sector has on the way, 0 nothing. An end of the ground can be the nearest, and the answer
// is then its ground_line. Near is by the middle of a thing. The game can also be told to look for one sort of thing among the
// kinds, and never is.
u32 nearest_in_sector(CPU* c, u32 the_sector, const Search& search) {
    u32 nearest = 0, distance_squared = FARTHEST;
    const auto look_at_thing = [&](u32 one) {
        if (one == search.ignored) return;
        Vector from = search.from, to = search.to;
        if (search.height) from.y = to.y = (s16)(position::y(one + thing::POSITION) + *search.height);
        const u32 distance_of_this = squared(way_between_on_a_small_map(search.from, middle_of(one + thing::BODY)));
        if (distance_of_this >= distance_squared || !line_touches_thing(c, line_between(c, from, to), one)) return;
        nearest = one;
        distance_squared = distance_of_this;
    };
    const u32 before_lines = (1u << LINES_ONLY) - 1;
    for_each_in(the_sector, search.kinds & before_lines, look_at_thing);
    if (search.kinds & 1u << LINES_ONLY) {
        const GroundLineMet met = first_ground_line(the_sector, search.from, search.to);
        if (met.line && met.distance_squared < distance_squared) {
            nearest = met.line;
            distance_squared = met.distance_squared;
            mem_write32(GROUND_END_MET, 1);
            mem_write32(GROUND_SHAPE_MET, shape_of(met.line));
        }
    }
    for_each_in(the_sector, search.kinds & ~before_lines & ~(1u << LINES_ONLY), look_at_thing);
    return nearest;
}

// Gives `look` each sector on the way from one place to another, until it says true
template <class Look> void for_each_sector_on_way(const Vector& from, const Vector& to, const Vector& way, Look look) {
    const u32 last = sector_at(to);
    Vector place = from;
    for (u32 here = sector_at(from); here;) {
        if (look(here)) return;
        const u32 next = next_sector_along(place, way);
        if (next == here || here == last) return;
        here = next;
    }
}

}  // namespace

// ---------------------------------------------------------------- the game's routines
// ENG 8006E120 (kinds, -> from, -> to, a thing to ignore or 0): -> the nearest thing on the way in the first sector that has
// one, 0 none. It looks in the sector where the way begins and those next to it only. A mistake of the game's, kept: when that
// is off the map it takes what is at the address 0 for a sector
u32 thing_on_line(CPU* c) {
    const Search search = {c->r[4], vector_at(c->r[5]), vector_at(c->r[6]), c->r[7], std::nullopt};
    const Sectors around = sectors_around(sector_at(search.from));
    for (u32 i = 0; i < around.count; i++)
        if (const u32 found = nearest_in_sector(c, around.at[i], search)) return found;
    return 0;
}

// ENG 8006E238 (kinds, -> from, -> to, a thing to ignore or 0, how high over the things it runs unless the kinds say
// AS_HIGH_AS_IT_IS): -> the nearest thing on the way in the first sector that has one, 0 none. It goes along the way sector by sector, with those next to each. What it met
// of the ends of the ground is noted for the computer (GROUND_END)
u32 first_on_way(CPU* c) {
    constexpr u32 FIFTH = 4;                                     // the fifth argument is on the stack
    Search search = {c->r[4], vector_at(c->r[5]), vector_at(c->r[6]), c->r[7], (s32)mem_read32(c->r[29] + 4 * FIFTH)};
    if (search.kinds & AS_HIGH_AS_IT_IS) search.height.reset();
    mem_write32(GROUND_END_MET, 0);
    mem_write32(GROUND_SHAPE_MET, 0);
    ground_end::shape.set(GROUND_END, 0);
    ground_end::from.set(GROUND_END, 0);
    ground_end::to.set(GROUND_END, 0);
    ground_end::from_share.set(GROUND_END, 0x7FFF);
    ground_end::to_share.set(GROUND_END, 0x8000);
    ground_end::followed.set(GROUND_END, 0);

    constexpr u32 MOST_SECTORS = 256;                            // of the largest map
    std::bitset<MOST_SECTORS> looked_at;
    u32 found = 0;
    for_each_sector_on_way(search.from, search.to, way_between(search.from, search.to), [&](u32 here) {
        const Sectors around = sectors_around(here);
        for (u32 i = around.count; i > 0 && !found; i--) {
            const u32 number = sector::number(around.at[i - 1]);
            if (looked_at[number]) continue;
            looked_at[number] = true;
            found = nearest_in_sector(c, around.at[i - 1], search);
        }
        return found != 0;
    });
    return found;
}

// ENG 8006E4C4 (-> from, -> to): follows the way past the end of the ground that first_on_way met, to find where it comes to
// the last end of the same high ground
void ground_ends_on_way(CPU* c) {
    const Vector from = vector_at(c->r[4]), to = vector_at(c->r[5]);
    const Vector way = way_between(from, to);
    for_each_sector_on_way(from, to, way, [&](u32 here) {
        for (u32 link = list_ends::first(here + sector::LINES); link; link = line_link::next(link)) {
            const u32 line = line_link::line(link);
            GroundEnd met = read_ground_end();
            if (shape_of(line) != met.shape || !look_at_ground_line(line, from, way, met, FIRST_AND_LAST)) continue;
            write_ground_end(met);
            break;
        }
        return false;
    });
}

}  // namespace physics
