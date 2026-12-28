// ai_way.cpp - how a unit finds its way: from where it is and where it wants to be to the goals that walk it there (ai.h).
//
// The game knows no map of ways. It looks at the straight line between the two places. When something is in the way it
// makes two goals: to a place beside that thing first, and from there to where it wanted to go, which then looks at the
// line again. Between two areas of the ground it asks a table of the level for the area to go through.
//
// Goals are carried out newest first, so the last leg is made before the first. A leg takes an order that depends on the
// one it is made for: the numbers below are rows of the disc's ACTION table, which gives the sort of goal and how it
// moves. A place is the address of a `position`.
#include "ai.h"
#include <initializer_list>

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 ANGLE_OF = ra(0x80022E5Cu);           // z, x: here the angle from the other axis
constexpr u32 PLACE_IN_BODY = ra(0x800808ACu);      // body, place, 1: a bit for each axis along which it is within
constexpr u32 HALF_WIDTH = ra(0x80080F24u);         // body, angle: how far it reaches from its middle
constexpr u32 MIDDLE_OF_AREA = ra(0x800830C4u);     // area, where to write it
constexpr u32 AREA_BETWEEN = ra(0x800A8B6Cu);       // area, area: the one to go through, NO_LINK
constexpr u32 GROUND_KIND = ra(0x800AC6C4u);        // place: the kind of ground there, with flags above it
}

constexpr u32 AREAS = ra(0x800BFEE8u), AREA_SIZE = 28;   // -> the level's areas of the ground
constexpr u32 ROUTE_AT_LEDGE = ra(0x800BE7E0u);     // -> what stands at the end of the ground that first_in_line met
constexpr Field<u32> ROUTE_OF{16};                  // -> its route
constexpr u32 LEDGE = ra(0x800BE7E4u);              // that end of the ground, a ground_end
constexpr u32 WAY_FOUND = ra(0x8010E694u);          // the last answer of find_way

constexpr u32 IN_THE_WAY = kind_bit(KIND_SCENERY) | kind_bit(9);   // 9: the lines where the ground ends
constexpr u32 EYES = (u32)-512;                     // so high above the ground, up is negative
constexpr u32 NONE_IGNORED = 0;

s16 half_of(s32 a) { return (s16)(a >> 1); }

} // namespace

void write_place(u32 to, s32 x, s32 y, s32 z) {
    position::x.set(to, (s16)x);
    position::y.set(to, (s16)y);
    position::z.set(to, (s16)z);
}

void clear_place(u32 place) {
    position::first_half.set(place, 0);
    position::second_half.set(place, 0);
}

namespace {

// ------------------------------------------------------------------ the orders of the legs
// GAME 800D3484: the order for a leg to a place beside something
u32 order_beside(u32 order) {
    switch (order) {
    case 1: case 134: return 1;
    case 110: case 611: return 611;
    case 628: case 629: return 629;
    case 655: case 656: return 656;
    default: return 98; // for 113 and 125 the port's: the game took 125 (region_pal.inc)
    }
}

// GAME 800D354C: the order for a leg along one of the map's directions
u32 order_along(u32 order) {
    switch (order) {
    case 1: case 134: return 129;
    case 106: return 598;
    case 110: case 611: return 610;
    case 113: case 125: return 128;
    case 130: return 210;
    case 655: case 656: return 657;
    default: return 122;
    }
}

// The order for a way that needs no legs. The game goes by the number in the order's row here.
u32 order_for_all_of_it(u32 of_goal) {
    switch (order_row::number(goal::order_row(of_goal))) {
    case 97: return 123;
    case 101: return 126;
    case 102: case 103: return 122;
    case 106: return 598;
    case 111: return 132;
    case 112: case 114: case 115: case 116: return 133;
    default: return order_along(goal::order(of_goal));
    }
}

// ------------------------------------------------------------------ past a thing, on one of its sides
// The two corners of a box that are farthest to its sides as seen along `direction`: of those on the left the one that is
// farthest ahead, of those on the right the nearest. A side without a corner is left as it is.
void corners_of_box(u32 its_body, const Sides& sides, u32 from, Flat direction) {
    const Flat aside = {direction.z, (s16)-direction.x};
    const s32 half_width = body::box_width(its_body) / 2;
    const s32 half_depth = body::box_depth(its_body) / 2;
    const s16 up = (s16)map_sub16((u32)body::y(its_body), (u32)position::y(from));
    s32 farthest_left = (s32)0x80000000;
    s32 nearest_right = 0x7FFFFFFF;
    for (const s32 z : {-half_depth, half_depth}) {
        for (const s32 x : {-half_width, half_width}) {
            const Flat corner = {body::x(its_body) + x, body::z(its_body) + z};
            const Flat way = {(s16)(corner.x - position::x(from)), (s16)(corner.z - position::z(from))};
            const s32 ahead = dot(way, direction);
            const bool is_left = dot(way, aside) > 0;
            if (is_left ? ahead <= farthest_left : ahead >= nearest_right) continue;
            (is_left ? farthest_left : nearest_right) = ahead;
            write_place(is_left ? sides.left : sides.right, corner.x, position::y(from) + up, corner.z);
        }
    }
}

// The same of a ball or a pillar: to each side as far as it is wide
void sides_of_round(CPU* c, u32 its_body, const Sides& sides, Flat direction) {
    const u32 NO_ANGLE = 0;
    const Flat aside = {direction.z, (s16)-direction.x};
    const s32 half_width = (s16)call(c, routine::HALF_WIDTH, its_body, NO_ANGLE);
    const auto put = [&](u32 side, s32 by) {
        const s32 x = body::x(its_body) + (product(aside.x, by) >> 12);
        const s32 z = body::z(its_body) + (product(aside.z, by) >> 12);
        write_place(side, x, body::y(its_body), z);
    };
    put(sides.left, half_width);
    put(sides.right, (s16)-half_width);
}

} // namespace

// GAME 800D427C: the places to the left and to the right of a thing for one that comes from `from` along `direction`, a
// little away from it. False for a thing without a shape.
bool two_sides(CPU* c, u32 what, const Sides& sides, u32 from, Flat direction) {
    const u32 SIXTEENTH = 4; // to shift by: of the direction, which is 8 squares long, half a square
    const u32 its_body = what + thing::BODY;
    switch (body::shape(its_body)) {
    case body::BALL: case body::PILLAR: sides_of_round(c, its_body, sides, direction); break;
    case body::BOX: corners_of_box(its_body, sides, from, direction); break;
    default: return false;
    }
    const s32 away_x = direction.z >> SIXTEENTH;
    const s32 away_z = (s16)-direction.x >> SIXTEENTH;
    const auto move = [](u32 side, s32 x, s32 z) {
        write_place(side, position::x(side) + x, position::y(side), position::z(side) + z);
    };
    move(sides.right, -away_x, -away_z);
    move(sides.left, away_x, away_z);
    return true;
}

namespace {

// Whether a unit can stand at a side and has not planned to go there already
bool side_is_free(CPU* c, u32 of_goal, u32 buddy, u32 side) {
    const u32 SOLID = kind_bit(KIND_CRATE) | kind_bit(KIND_VEHICLE) | kind_bit(KIND_SCENERY);
    if (thing_at(c, buddy, side, SOLID, NONE_IGNORED)) return false;
    if (path_goes_through(goal::mind(of_goal), side)) return false;
    return on_the_map(c, side);
}

u32 product_of_places(u32 a, u32 b) {
    return (u32)product(position::x(a), position::x(b)) + (u32)product(position::y(a), position::y(b)) +
           (u32)product(position::z(a), position::z(b));
}

} // namespace

// Copies the side to go to to `to`; false when neither will do. The game's fault: when both will, it multiplies the places
// themselves, as if they were ways from the unit, so the choice depends on where on the map this happens and not on which
// side is nearer.
bool take_side(u32 from, const Sides& sides, bool left_free, bool right_free, u32 to) {
    if (!left_free && !right_free) return false;
    const bool both = left_free && right_free;
    const bool left = both ? product_of_places(from, sides.left) >= product_of_places(from, sides.right) : left_free;
    copy_place(to, left ? sides.left : sides.right);
    return true;
}

namespace {

// GAME 800D4018: chooses the side to go to
bool free_side(CPU* c, u32 of_goal, u32 buddy, u32 from, const Sides& sides, u32 to) {
    const u32 ONLY_LINES = kind_bit(9);
    bool left = side_is_free(c, of_goal, buddy, sides.left);
    bool right = side_is_free(c, of_goal, buddy, sides.right);
    if (first_in_line(c, of_goal, from, sides.left, ONLY_LINES, EYES, NONE_IGNORED)) left = false;
    if (first_in_line(c, of_goal, from, sides.right, ONLY_LINES, EYES, NONE_IGNORED)) right = false;
    return take_side(from, sides, left, right, to);
}

// ------------------------------------------------------------------ straight there
// Nothing in the way, neither a thing nor where the ground ends
bool line_is_free(CPU* c, u32 of_goal, u32 from, u32 to) {
    return !first_in_line(c, of_goal, from, to, IN_THE_WAY, EYES, NONE_IGNORED) && !mem_read32(LEDGE_CROSSED);
}

// Goes by way of a corner, if the unit can get there
bool go_by_corner(CPU* c, u32 of_goal, u32 from, u32 corner, u32 to) {
    if (!line_is_free(c, of_goal, from, corner)) return false;
    if (call(c, routine::GROUND_KIND, corner) & GROUND_IS_A_WALL) return false;
    const u32 order = goal::order(of_goal);
    const u32 rest = line_is_free(c, of_goal, corner, to) ? order_along(order) : order;
    make_on_the_way(c, of_goal, rest, to);
    make_on_the_way(c, of_goal, ai_passes(order_along(order)), corner);
    return true;
}

// GAME 800D3B24: a unit walks only in the pad's eight directions, so a way in any other is made of two legs, one along
// the map and one aslant: that first, or the other first; when neither can be walked it goes half the way as it is.
void go_straight(CPU* c, u32 of_goal, u32 from, u32 to) {
    const s32 NEARLY = 128;
    const Flat way = way_between(flat_at(from), flat_at(to));
    const s32 up = (s16)(position::y(to) - position::y(from));
    const s32 far_x = (s16)size_of(way.x);
    const s32 far_z = (s16)size_of(way.z);
    if (size_of(far_x - far_z) < NEARLY || far_x < NEARLY || far_z < NEARLY) {
        make_on_the_way(c, of_goal, order_for_all_of_it(of_goal), to);
        return;
    }
    const Flat aslant = far_x > far_z ? Flat{way.x > 0 ? far_z : -far_z, way.z} : Flat{way.x, way.z > 0 ? far_x : -far_x};
    const Flat along = {way.x - aslant.x, way.z - aslant.z};

    const StackRoom room(c, position::SIZE);
    const u32 corner = room.address();
    for (const Flat first : {along, aslant}) {
        write_place(corner, position::x(from) + first.x, position::y(from), position::z(from) + first.z);
        if (go_by_corner(c, of_goal, from, corner, to)) return;
    }
    make_on_the_way(c, of_goal, goal::order(of_goal), to);
    write_place(corner, position::x(from) + half_of(way.x), position::y(from) + half_of(up), position::z(from) + half_of(way.z));
    make_on_the_way(c, of_goal, order_beside(goal::order(of_goal)), corner);
}

// ------------------------------------------------------------------ what is in the way
// To `to` by way of `first`
void go_by(CPU* c, u32 of_goal, u32 first, u32 to, bool marked = false) {
    make_on_the_way(c, of_goal, goal::order(of_goal), to);
    make_on_the_way(c, of_goal, order_beside(goal::order(of_goal)), first, marked);
}

constexpr u32 NEAR_A_POINT = 128 * 128; // so near a route's point (squared) it goes on to the next

} // namespace

// Whether a unit is in the middle of a thing, seen from above
bool stands_inside(CPU* c, u32 buddy, u32 what) {
    const u32 SORT_WITHOUT_INSIDE = 9;  // nothing is known to be of that sort
    const u32 WITHIN_ON_THE_GROUND = 5; // along x and along z
    const u32 EACH_PART_OF_IT = 1;
    if (sort_of(c, what) == SORT_WITHOUT_INSIDE) return false;
    const u32 within_it = call(c, routine::PLACE_IN_BODY, what + thing::BODY, place_of(buddy), EACH_PART_OF_IT);
    return (within_it & WITHIN_ON_THE_GROUND) == WITHIN_ON_THE_GROUND;
}

namespace {

// Past a thing: from point to point of the line round it, or, when it has none, to one of its two sides
bool go_round(CPU* c, u32 of_goal, u32 buddy, u32 from, u32 to, u32 what, Flat direction) {
    const u32 ON_THE_LINE = 0;
    if (stands_inside(c, buddy, what)) {
        go_straight(c, of_goal, from, to);
        return true;
    }
    const StackRoom room(c, 3 * position::SIZE);
    const u32 place = room.address();
    clear_place(place);
    if (const u32 outline = thing::outline(what)) {
        const u32 point = join_round(c, outline, from, to, what, NEAR_A_POINT, ON_THE_LINE);
        if (!point) return false;
        write_place(place, route_point::x(point), 0, route_point::z(point));
        make_on_the_way(c, of_goal, goal::order(of_goal), to);
        go_straight(c, of_goal, from, place);
        return true;
    }
    const Sides sides = {place + position::SIZE, place + 2 * position::SIZE};
    clear_place(sides.left);
    clear_place(sides.right);
    if (!two_sides(c, what, sides, from, direction)) return false;
    if (!free_side(c, of_goal, buddy, from, sides, place)) return false;
    go_by(c, of_goal, place, to);
    return true;
}

} // namespace

// The point to go to first along where the ground ends, 0 none. The unit keeps which end it follows, and how far it is.
u32 join_ledge(CPU* c, u32 buddy, u32 from, u32 near, u32 away) {
    const u32 of_route = ROUTE_OF(mem_read32(ROUTE_AT_LEDGE));
    const u32 followed = buddy + unit::FOLLOWS;
    if (ground_end::number(LEDGE) == ground_end::number(followed))
        return method(c, of_route, route::routines.offset, route::FOLLOW, followed);
    for (u32 i = 0; i < ground_end::SIZE; i += 4) mem_write32(followed + i, mem_read32(LEDGE + i));
    return join_along(c, of_route, from, followed, near, away);
}

namespace {

bool go_along_ledge(CPU* c, u32 of_goal, u32 buddy, u32 from, u32 to) {
    const u32 ON_THE_LINE = 0;
    const u32 point = join_ledge(c, buddy, from, NEAR_A_POINT, ON_THE_LINE);
    if (!point) return false;
    const StackRoom place(c, position::SIZE);
    clear_place(place.address());
    write_place(place.address(), route_point::x(point), 0, route_point::z(point));
    const bool MARKED = true;
    go_by(c, of_goal, place.address(), to, MARKED);
    return true;
}

// ------------------------------------------------------------------ from area to area
constexpr u32 NO_AREA = 255;

u32 area_of_ground(u32 ground) {
    const u32 AREA_SHIFT = 5; // the kind of ground is below it
    return ((ground >> AREA_SHIFT) - 1) & 0xFF;
}

// Two kinds of ground only some units go to on foot
bool may_go_on(u32 buddy, u32 ground) {
    if (ground != 4 && ground != 7) return true;
    if (unit::vehicle(buddy)) return true;
    const u32 number = (u16)unit_type::number(unit::type(buddy));
    return number == 31 || number == 38 || number == 52;
}

// The area to go through to get from one to another, 0 none needed or none known
u32 area_on_the_way(CPU* c, u32 from, u32 to) {
    const u32 NO_LINK = 0xFFFF;
    if (from == NO_AREA || to == NO_AREA || from == to) return 0;
    const u32 between = call(c, routine::AREA_BETWEEN, from, to);
    return between == NO_LINK ? 0 : mem_read32(AREAS) + AREA_SIZE * (between & 0xFF);
}

} // namespace

Flat direction_of(CPU* c, Flat way) {
    const Flat turned = direction_at(call(c, routine::ANGLE_OF, (u32)way.z, (u32)way.x));
    return {turned.z, turned.x};
}

namespace {

// GAME 800D36A4
bool plan(CPU* c, u32 of_goal, u32 buddy, u32 from, u32 to) {
    const Flat direction = direction_of(c, way_between(flat_at(from), flat_at(to)));

    const StackRoom room(c, position::SIZE);
    const u32 first = room.address();
    clear_place(first);
    const u32 area_here = area_of_ground(call(c, routine::GROUND_KIND, from));
    if (area_here != NO_AREA) {
        const u32 ground_there = call(c, routine::GROUND_KIND, to);
        if (!may_go_on(buddy, ground_there)) return false;
        if (const u32 through = area_on_the_way(c, area_here, area_of_ground(ground_there))) {
            call(c, routine::MIDDLE_OF_AREA, through, first);
            go_by(c, of_goal, first, to);
            return true;
        }
    }
    const u32 what = first_in_line(c, of_goal, from, to, IN_THE_WAY, EYES, NONE_IGNORED);
    // the port's: a unit that got stuck looks closer (ai_detour.cpp)
    if (ai_detour(buddy, from, to, first)) {
        make_on_the_way(c, of_goal, goal::order(of_goal), to);
        make_on_the_way(c, of_goal, ai_passes(order_along(goal::order(of_goal))), first);
        return true;
    }
    if (what) return go_round(c, of_goal, buddy, from, to, what, direction);
    if (mem_read32(LEDGE_CROSSED)) return go_along_ledge(c, of_goal, buddy, from, to);
    go_straight(c, of_goal, from, to);
    return true;
}

} // namespace

// GAME 800D3624. The game's own moves its stack to the console's fast memory for this.
bool find_way(CPU* c, u32 of_goal, u32 buddy, u32 from, u32 to) {
    const bool found = plan(c, of_goal, buddy, from, to);
    mem_write32(WAY_FOUND, found);
    return found;
}

} // namespace ai

// ------------------------------------------------------------------ in the game's place (recomp/ai.inc)
// The game's take the goal as an address where its address is.
using namespace ai;

u32 ai_way_find(CPU* c) {
    const u32 of_goal = mem_read32(c->r[4]);
    const u32 buddy = c->r[5];
    const u32 from = c->r[6];
    const u32 to = c->r[7];
    return find_way(c, of_goal, buddy, from, to);
}

u32 ai_way_order_beside(CPU* c) { return order_beside(goal::order(mem_read32(c->r[4]))); }
u32 ai_way_order_along(CPU* c) { return order_along(goal::order(mem_read32(c->r[4]))); }

u32 ai_way_go_straight(CPU* c) {
    const u32 of_goal = mem_read32(c->r[4]);
    const u32 from = c->r[6];
    const u32 to = c->r[7];
    go_straight(c, of_goal, from, to);
    return 1;
}

u32 ai_way_free_side(CPU* c) {
    const u32 of_goal = mem_read32(c->r[4]);
    const u32 buddy = c->r[5];
    const u32 from = c->r[6];
    const Sides sides = {c->r[7], argument_on_stack(c, 4)};
    const u32 to = argument_on_stack(c, 5);
    return free_side(c, of_goal, buddy, from, sides, to);
}

u32 ai_way_two_sides(CPU* c) {
    const u32 what = c->r[5];
    const Sides sides = {c->r[6], c->r[7]};
    const u32 from = argument_on_stack(c, 4);
    const u32 direction = argument_on_stack(c, 5);
    return two_sides(c, what, sides, from, flat_at(direction));
}
