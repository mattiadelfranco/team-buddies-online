// ai_walk.cpp - what the goals share to get somewhere: which way to press the pad, whether something is near, faced or in
// the way, and where to stand beside it (ai.h). A place is the address of a `position`; the ground is x and z.
#include "ai.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 ANGLE_OF = ra(0x80022E5Cu);           // x, z: the angle of that direction
constexpr u32 SECTOR_OF = ra(0x8006C3B8u);          // place, 0: the sector it is in, 0 when that is none
constexpr u32 SECTORS_AROUND = ra(0x8006C948u);     // sector, where to list them: how many
constexpr u32 BODIES_TOUCHED = ra(0x8006CD34u);     // kinds, body, where to list them, 1: how many the body is in
constexpr u32 FIRST_IN_LINE = ra(0x8006E238u);      // kinds, from, to, a thing to ignore, height: the first thing between
constexpr u32 LEDGE_IN_LINE = ra(0x8006E4C4u);      // from, to: looks at where the ground ends
constexpr u32 PLACE_IN_BODY = ra(0x800808ACu);      // body, place, 1: a bit for each axis along which it is within
constexpr u32 ON_THE_MAP = ra(0x800ABCBCu);         // place
constexpr u32 BRING_ONTO_THE_MAP = ra(0x800ABE48u); // place
constexpr u32 GROUND_KIND = ra(0x800AC6C4u);        // place: the kind of ground there, with flags above it
constexpr u32 PAD_SQUARE_MIDDLE = ra(0x800E939Cu);  // pad, where to write it, which square
// where to write what it found, place, ...: the nearest, and how far it is
constexpr u32 NEAREST_CRATE = ra(0x800E4CA8u);
constexpr u32 NEAREST_TOY = ra(0x80072C18u);
constexpr u32 NEAREST_SCENERY = ra(0x800ABD20u);
// two bodies, by their shapes, whether they touch
constexpr u32 BALL_AND_BALL = ra(0x8007CC2Cu);
constexpr u32 BALL_AND_PILLAR = ra(0x8007F7BCu);
constexpr u32 BALL_AND_TWO = ra(0x8007D0C8u);
constexpr u32 BALL_AND_BOX = ra(0x8007FA10u);
constexpr u32 PILLAR_AND_PILLAR = ra(0x8007CCD0u);
constexpr u32 PILLAR_AND_TWO = ra(0x8007FCB8u);
constexpr u32 PILLAR_AND_BOX = ra(0x8007DFC0u);
constexpr u32 TWO_AND_BOX = ra(0x8007D318u);
constexpr u32 BOX_AND_BOX = ra(0x8007E664u);
}

constexpr u32 SINE_AND_COSINE = ra(0x80014E9Cu);    // for each angle two s16, 4096 = 1
constexpr u32 FACED_FROM = ra(0x800153EEu);         // s16, a cosine: a thing is faced when it is no further off than that
constexpr u32 LEDGE_CROSSED = ra(0x800BE7DCu);      // not 0: FIRST_IN_LINE met where the ground ends
constexpr u32 GROUND_IN_THE_WAY = ra(0x80119AF0u);  // 1: it was the ground, in the last thing_at

constexpr u32 GROUND_IS_A_WALL = 0x10;              // a flag of GROUND_KIND
constexpr s16 FULL = 127;                           // a stick pushed as far as it goes

constexpr u32 kind_bit(u32 kind) { return 1u << kind; }

// ------------------------------------------------------------------ on the ground
struct Flat { s32 x, z; };

// The console keeps the low 32 bits of a product
s32 product(s32 a, s32 b) { return (s32)((u32)a * (u32)b); }
s32 dot(Flat a, Flat b) { return (s32)((u32)product(a.x, b.x) + (u32)product(a.z, b.z)); }

Flat flat_at(u32 place) { return {position::x(place), position::z(place)}; }

// From one place to another, in the 16 bits the game keeps. On a map larger than the game's own the first form stops at
// their ends (map_sub16, rec.h); the port did not change every routine, so some have the second.
Flat way_between(Flat from, Flat to) {
    return {(s16)map_sub16((u32)to.x, (u32)from.x), (s16)map_sub16((u32)to.z, (u32)from.z)};
}
Flat way_between_on_a_small_map(Flat from, Flat to) { return {(s16)(to.x - from.x), (s16)(to.z - from.z)}; }

Flat direction_at(u32 angle) {
    const u32 ANGLES = 4096;
    const u32 entry = SINE_AND_COSINE + (angle % ANGLES) * 4;
    return {(s16)mem_read16(entry), (s16)mem_read16(entry + 2)};
}

Flat facing_of(u32 who) { return direction_at(thing::facing(who)); }
u32 place_of(u32 who) { return who + thing::POSITION; }

s32 size_of(s32 a) { return a < 0 ? -a : a; }

// The length of a way without a root, a few hundredths off
s32 rough_length(Flat way) {
    const s32 x = size_of(way.x);
    const s32 z = size_of(way.z);
    const s32 longer = x < z ? z : x;
    const s32 shorter = x < z ? x : z;
    const s32 half_more = shorter + shorter / 2;
    return longer - longer / 32 - longer / 128 + half_more / 4 + half_more / 64;
}

// GAME 800D09EC: whether a unit looks along this way, more or less
bool faces(u32 who, Flat way) {
    const s32 ONE = 4096;
    const s32 length = rough_length(way);
    if (length == 0) return false;
    const Flat direction = {(s16)(way.x * ONE / length), (s16)(way.z * ONE / length)};
    return (dot(facing_of(who), direction) >> 12) > (s16)mem_read16(FACED_FROM);
}

// GAME 800D1784
bool within(u32 radius_squared, u32 a, u32 b) {
    const Flat way = way_between(flat_at(b), flat_at(a));
    return (u32)dot(way, way) < radius_squared;
}

// GAME 800D1938: how many thoughts it is given to walk from one place to the other: one for each unit of the way, along x
// and then along z
s16 time_to_walk(u32 from, u32 to) {
    const s32 LEAST = 30, MOST = 32767;
    const Flat way = way_between(flat_at(to), flat_at(from));
    const s32 time = size_of(way.x) + size_of(way.z) + LEAST;
    return (s16)(time < MOST ? time : MOST);
}

// ------------------------------------------------------------------ the pad
void push_stick(u32 buddy, Flat direction, s32 from) {
    if (direction.x > from) unit::walk_x.set(buddy, FULL);
    if (direction.x < -from) unit::walk_x.set(buddy, -FULL);
    if (direction.z > from) unit::walk_z.set(buddy, FULL);
    if (direction.z < -from) unit::walk_z.set(buddy, -FULL);
}

// GAME 800D0D88 with 800D0E6C: the stick in the one of its eight directions that is nearest to a way
void walk_along(CPU* c, u32 buddy, Flat way) {
    const u32 ANGLES = 4096, EIGHTH = ANGLES / 8;
    static const Flat k_directions[8] = {{0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}};
    const u32 angle = call(c, routine::ANGLE_OF, (u32)way.x, (u32)way.z) % ANGLES;
    const u32 nearest = (angle + EIGHTH / 2) / EIGHTH % 8;
    unit::word_580.set(buddy, FULL);
    push_stick(buddy, k_directions[nearest], 0);
}

// In the air, right above where it is to be, there is nothing to press
bool hangs_over(u32 buddy, Flat way, s32 height) {
    const s32 NEAR_SQUARED = 32 * 32;
    if (!(unit::body_flags(buddy) & unit::IN_AIR)) return false;
    return (s32)((u32)dot(way, way) + (u32)product(height, height)) < NEAR_SQUARED;
}

// GAME 800D0B50: walks to a thing, or away from it
void walk_to(CPU* c, u32 buddy, u32 to, bool away) {
    const u32 from = away ? to : buddy;
    const u32 until = away ? buddy : to;
    const Flat way = way_between(flat_at(place_of(from)), flat_at(place_of(until)));
    const s32 height = (s16)map_sub16((u32)thing::y(until), (u32)thing::y(from));
    if (!hangs_over(buddy, way, height)) walk_along(c, buddy, way);
}

// GAME 800D1758: the middle of a square of its team's pad
void pad_square_middle(CPU* c, u32 to, u32 buddy, u32 square) {
    call(c, routine::PAD_SQUARE_MIDDLE, team::pad(unit::team(buddy)), to, square);
}

// GAME 800D0C3C: walks to the square of the pad it has in mind
void walk_to_pad_square(CPU* c, u32 of_goal, u32 buddy) {
    const StackRoom square(c, position::SIZE);
    pad_square_middle(c, square.address(), buddy, mind::pad_square(goal::mind(of_goal)));
    const Flat way = way_between_on_a_small_map(flat_at(place_of(buddy)), flat_at(square.address()));
    const s32 height = (s16)(position::y(square.address()) - unit::y(buddy));
    if (!hangs_over(buddy, way, height)) walk_along(c, buddy, way);
}

// GAME 800D188C: steps back from a thing it stands too near to
void step_away_from(u32 of_goal, u32 other) {
    const s32 NEARLY_LEVEL = 42;
    const u32 buddy = mind::unit(goal::mind(of_goal));
    unit::buttons_held.set(buddy, 0);
    push_stick(buddy, way_between(flat_at(place_of(other)), flat_at(place_of(buddy))), NEARLY_LEVEL);
}

// ------------------------------------------------------------------ what is around
// GAME 800D1558: the first thing of these kinds in the line between two places, 0 none. `ignored`: one that doesn't
// count; when it is 0, the crate the mind keeps apart. Where the ground ends on the way the answer is 0 as well.
u32 first_in_line(CPU* c, u32 of_goal, u32 from, u32 to, u32 kinds, u32 height, u32 ignored) {
    const u32 passed_over = ignored ? ignored : mind::other_crate(goal::mind(of_goal));
    const u32 found = call_with_six(c, routine::FIRST_IN_LINE, kinds, from, to, passed_over, height, 0);
    if (!mem_read32(LEDGE_CROSSED)) return found;
    call(c, routine::LEDGE_IN_LINE, from, to);
    return 0;
}

// GAME 800D15D8: a thing of these kinds that stands over a place, 0 none; neither the unit, nor its vehicle, nor
// `ignored`. A kind asks for the ground instead: when that is a wall, nothing more is looked for and it is written down.
u32 thing_at(CPU* c, u32 buddy, u32 place, u32 kinds, u32 ignored) {
    const u32 THE_GROUND = 9;
    const u32 WITHIN_ON_THE_GROUND = 5; // along x and along z
    const u32 MOST_SECTORS = 10;
    const u32 EACH_PART_OF_IT = 1;
    mem_write32(GROUND_IN_THE_WAY, 0);
    const u32 sector_there = call(c, routine::SECTOR_OF, place, 0);
    if (!sector_there) return 0;
    const u32 its_vehicle = unit::vehicle(buddy);
    const StackRoom sectors(c, 4 * MOST_SECTORS);
    for (u32 i = call(c, routine::SECTORS_AROUND, sector_there, sectors.address()); i > 0; i--) {
        const u32 here = word_at(sectors.address(), i - 1);
        for (u32 kind = 0; kinds >> kind; kind++) {
            if (!(kinds & kind_bit(kind))) continue;
            if (kind == THE_GROUND) {
                if (!(call(c, routine::GROUND_KIND, place) & GROUND_IS_A_WALL)) continue;
                mem_write32(GROUND_IN_THE_WAY, 1);
                return 0;
            }
            for (u32 one = sector::first(here, kind); one; one = thing::next_in_sector(one)) {
                if (one == ignored || one == buddy || one == its_vehicle) continue;
                const u32 within_it = call(c, routine::PLACE_IN_BODY, one + thing::BODY, place, EACH_PART_OF_IT);
                if ((within_it & WITHIN_ON_THE_GROUND) == WITHIN_ON_THE_GROUND) return one;
            }
        }
    }
    return 0;
}

// Whether a thing would be in something if it stood at this place
bool would_touch(CPU* c, u32 who, u32 place) {
    const u32 SOLID = kind_bit(KIND_CRATE) | kind_bit(KIND_SCENERY);
    const u32 LIST_BYTES = 128;
    const u32 EACH_PART_OF_THEM = 1;
    const u32 its_body = who + thing::BODY;
    const u32 its_place = its_body + body::POSITION;
    const u32 first_half = position::first_half(its_place);
    const u32 second_half = position::second_half(its_place);
    position::first_half.set(its_place, position::first_half(place));
    position::second_half.set(its_place, position::second_half(place));
    const StackRoom touched(c, LIST_BYTES);
    const u32 count = call(c, routine::BODIES_TOUCHED, SOLID, its_body, touched.address(), EACH_PART_OF_THEM);
    position::first_half.set(its_place, first_half);
    position::second_half.set(its_place, second_half);
    return count != 0;
}

void copy_place(u32 to, u32 from) {
    const u32 first_half = position::first_half(from);
    const u32 second_half = position::second_half(from);
    position::first_half.set(to, first_half);
    position::second_half.set(to, second_half);
}

// What stand_beside looks for
struct Beside {
    u32 who;          // is to stand there
    u32 target;       // -> the place of what it is to stand beside
    s32 distance;     // from it
    u32 ignored;      // -> a thing that may be in the way, 0 none
    u32 half_size;    // -> how wide (x) and how deep (z) the target is, to keep that much further, 0: it has no size
};

// Whether that place will do: on the map, with nothing between it and the target, and room for the one to stand there
bool can_stand_at(CPU* c, u32 of_goal, u32 place, const Beside& wanted) {
    const u32 THE_GROUND = 9;
    const u32 IN_THE_WAY = kind_bit(KIND_CRATE) | kind_bit(KIND_SCENERY) | kind_bit(THE_GROUND);
    const u32 EYES = (u32)-512; // so high above the ground, up is negative
    const u32 NONE_IGNORED = 0;
    if (!call(c, routine::ON_THE_MAP, place)) return false;
    const u32 between = first_in_line(c, of_goal, place, wanted.target, IN_THE_WAY, EYES, wanted.ignored);
    if (between && between != wanted.ignored) return false;
    if (mem_read32(LEDGE_CROSSED)) return false;
    if (call(c, routine::GROUND_KIND, place) & GROUND_IS_A_WALL) return false;
    const u32 buddy = mind::unit(goal::mind(of_goal));
    if (thing_at(c, buddy, place, kind_bit(KIND_SCENERY), NONE_IGNORED)) return false;
    return !would_touch(c, wanted.who, place);
}

// GAME 800D0F20: the best of the four places beside a target, one on each side, nearest first: writes it to `to`. When
// none will do it is the last one tried and the answer is false. In any case it is brought onto the map.
bool stand_beside(CPU* c, u32 of_goal, u32 to, const Beside& wanted) {
    const u32 SIDES = 4;
    const u32 NONE_YET = ~0u;
    const s32 distance_x = wanted.distance + (wanted.half_size ? position::x(wanted.half_size) : 0);
    const s32 distance_z = wanted.distance + (wanted.half_size ? position::z(wanted.half_size) : 0);
    const u32 stands_now = place_of(wanted.who);
    Flat way = way_between(flat_at(stands_now), flat_at(wanted.target));
    if (way.x == 0) way.x = 1;
    if (way.z == 0) way.z = 1;

    u32 best = NONE_YET;
    bool found = true;
    const StackRoom room(c, position::SIZE);
    const u32 place = room.address();
    for (u32 side = 0; side < SIDES; side++) {
        copy_place(place, wanted.target);
        if (size_of(way.z) < size_of(way.x))
            position::x.set(place, (s16)(position::x(place) + (way.x > 0 ? -distance_x : distance_x)));
        else
            position::z.set(place, (s16)(position::z(place) + (way.z > 0 ? -distance_z : distance_z)));

        if (can_stand_at(c, of_goal, place, wanted)) {
            const Flat walk = way_between_on_a_small_map(flat_at(stands_now), flat_at(place));
            const s32 height = (s16)(position::y(place) - thing::y(wanted.who));
            const u32 far_squared = (u32)dot(walk, walk) + (u32)product(height, height);
            if (far_squared < best) {
                best = far_squared;
                copy_place(to, place);
            }
        }

        // the opposite side, then one of the two others, then its opposite
        const bool last = side == SIDES - 1;
        if (last && best == NONE_YET) {
            copy_place(to, place);
            found = false;
        } else if (side == 1) {
            way = {way.z, way.x};
        } else {
            way = {(s16)-way.x, (s16)-way.z};
        }
    }
    if (!call(c, routine::ON_THE_MAP, to)) call(c, routine::BRING_ONTO_THE_MAP, to);
    return found;
}

// GAME 800D1434: the nearest thing of these kinds to a unit, 0 none; `first` and `second` are for the game's search.
// The game's fault: it does not keep how far a piece of scenery is, and takes it to be as far as the last crate or toy
// looked for, or, when it asks for scenery alone, as whatever its caller had in `distance`.
u32 nearest_thing(CPU* c, u32 buddy, u32 kinds, u32 first, u32 second, u32 distance) {
    const StackRoom room(c, 4);
    const u32 found_at = room.address();
    u32 nearest = 0;
    u32 least = ~0u;
    for (u32 kind = 0; kinds >> kind; kind++) {
        if (!(kinds & kind_bit(kind))) continue;
        mem_write32(found_at, 0);
        if (kind == KIND_CRATE) distance = call(c, routine::NEAREST_CRATE, found_at, place_of(buddy), first, second);
        if (kind == KIND_TOY) distance = call(c, routine::NEAREST_TOY, found_at, place_of(buddy), first, second);
        if (kind == KIND_SCENERY) call(c, routine::NEAREST_SCENERY, found_at, place_of(buddy), first, second);
        const u32 found = mem_read32(found_at);
        if (!found || distance >= least) continue;
        nearest = found;
        least = distance;
    }
    return nearest;
}

// ------------------------------------------------------------------ a vehicle and its way
// Where it goes: one with four wheels goes where its front is turned
u32 heading_of(u32 its_vehicle) {
    const u32 facing = thing::facing(its_vehicle);
    return vehicle::species(its_vehicle) == vehicle::FOUR_WHEELS ? facing + vehicle::front_turned(its_vehicle) : facing;
}

s32 no_more_than_one(s32 share) {
    const s32 ONE = 4096;
    return share > ONE ? ONE : share < -ONE ? -ONE : share;
}

// GAME 800D1A2C: how much of a way is to the side of where it goes, below 0 on the one and above on the other, 4096 = 1
s32 share_aside(u32 its_vehicle, u32 way) {
    const Flat ahead = direction_at(heading_of(its_vehicle));
    const Flat aside = {ahead.z, (s16)-ahead.x};
    return no_more_than_one(dot(flat_at(way), aside) >> 12);
}

// GAME 800D1B08: how much of it is ahead
s32 share_ahead(u32 its_vehicle, u32 way) {
    return no_more_than_one(dot(flat_at(way), direction_at(heading_of(its_vehicle))) >> 12);
}

// The game's routine that says whether a body of the first shape touches one of the second, 0: they never do. Shape 2
// has no name of its own: nothing is known to have it.
u32 touch_routine(u32 first, u32 second) {
    const u32 SHAPE_TWO = 2;
    switch (first) {
    case body::BALL:
        if (second == body::BALL) return routine::BALL_AND_BALL;
        if (second == body::PILLAR) return routine::BALL_AND_PILLAR;
        if (second == SHAPE_TWO) return routine::BALL_AND_TWO;
        return second == body::BOX ? routine::BALL_AND_BOX : 0;
    case body::PILLAR:
        if (second == body::BALL) return routine::BALL_AND_PILLAR;
        if (second == body::PILLAR) return routine::PILLAR_AND_PILLAR;
        if (second == SHAPE_TWO) return routine::PILLAR_AND_TWO;
        return second == body::BOX ? routine::PILLAR_AND_BOX : 0;
    case SHAPE_TWO:
        if (second == body::BALL) return routine::BALL_AND_TWO;
        if (second == body::PILLAR) return routine::PILLAR_AND_TWO;
        return second == body::BOX ? routine::TWO_AND_BOX : 0;
    case body::BOX:
        if (second == body::BALL) return routine::BALL_AND_BOX;
        if (second == body::PILLAR) return routine::PILLAR_AND_BOX;
        if (second == SHAPE_TWO) return routine::TWO_AND_BOX;
        return second == body::BOX ? routine::BOX_AND_BOX : 0;
    default: return 0;
    }
}

// GAME 800D1BE0: whether a body would touch another if it were at this place
u32 would_touch_body(CPU* c, u32 moved, u32 other, u32 place) {
    const u32 touch = touch_routine(body::shape(moved), body::shape(other));
    if (!touch) return 0;
    const u32 its_place = moved + body::POSITION;
    const u32 first_half = position::first_half(its_place);
    const u32 second_half = position::second_half(its_place);
    copy_place(its_place, place);
    const u32 touches = call(c, touch, moved, other);
    position::first_half.set(its_place, first_half);
    position::second_half.set(its_place, second_half);
    return touches;
}

} // namespace

// GAME 800D08D8: the stick where it looks
void walk_ahead(u32 buddy) { push_stick(buddy, facing_of(buddy), 0); }

// GAME 800D0818 (1) and 800D0878 (-1): the stick to one of its sides, looking ahead all the same
void walk_aside(u32 buddy, s32 quarter_turn) {
    const Flat ahead = facing_of(buddy);
    const bool pushes_x = (ahead.z > 0) == (quarter_turn > 0);
    const bool pushes_z = (ahead.x > 0) != (quarter_turn > 0);
    unit::buttons_held.set(buddy, unit::buttons_held(buddy) | unit::KEEP_FACING);
    unit::walk_x.set(buddy, pushes_x ? FULL : -FULL);
    unit::walk_z.set(buddy, pushes_z ? FULL : -FULL);
}

} // namespace ai

// ------------------------------------------------------------------ in the game's place (recomp/ai.inc)
// The game gives all of them the goal in a0, also those that have no use for it.
using namespace ai;

namespace {
// the arguments after the fourth are on the stack
u32 stack_argument(CPU* c, u32 number) { return word_at(c->r[29], number); }
}

void ai_walk_ahead(CPU* c) { walk_ahead(c->r[5]); }

// GAME 800D0950: whether a unit faces a thing, or, turned about, whether it faces away from it
u32 ai_faces_thing(CPU* c) {
    const u32 who = c->r[5];
    const u32 other = c->r[6];
    const bool away = c->r[7] != 0;
    const Flat its_place = flat_at(place_of(who));
    const Flat other_place = flat_at(place_of(other));
    return faces(who, away ? way_between(other_place, its_place) : way_between(its_place, other_place));
}

// GAME 800D0AFC. The port made only x of this one ready for a larger map.
u32 ai_faces_place(CPU* c) {
    const u32 who = c->r[5];
    const u32 place = c->r[6];
    const Flat from = flat_at(place_of(who));
    const Flat to = flat_at(place);
    return faces(who, {way_between(from, to).x, way_between_on_a_small_map(from, to).z});
}

void ai_walk_to(CPU* c) {
    const u32 buddy = c->r[5];
    const u32 to = c->r[6];
    const bool away = c->r[7] != 0;
    walk_to(c, buddy, to, away);
}

void ai_walk_to_pad_square(CPU* c) {
    const u32 of_goal = c->r[4];
    const u32 buddy = c->r[5];
    walk_to_pad_square(c, of_goal, buddy);
}

void ai_walk_along(CPU* c) {
    const u32 of_goal = c->r[4];
    const u32 way = c->r[5];
    walk_along(c, mind::unit(goal::mind(of_goal)), flat_at(way));
}

// GAME 800D0EDC: where a unit looks, as a direction of length 4096
void ai_facing_of(CPU* c) {
    const u32 to = c->r[4];
    const u32 who = c->r[5];
    const Flat facing = facing_of(who);
    position::x.set(to, (s16)facing.x);
    position::y.set(to, 0);
    position::z.set(to, (s16)facing.z);
}

u32 ai_stand_beside(CPU* c) {
    const u32 of_goal = c->r[4];
    const u32 to = c->r[5];
    const Beside wanted = {c->r[6], c->r[7], (s32)stack_argument(c, 4), stack_argument(c, 5), stack_argument(c, 6)};
    return stand_beside(c, of_goal, to, wanted);
}

u32 ai_nearest_thing(CPU* c) {
    const u32 buddy = c->r[5];
    const u32 kinds = c->r[6];
    const u32 first = c->r[7];
    const u32 second = stack_argument(c, 4);
    const u32 left_by_caller = c->r[16];
    return nearest_thing(c, buddy, kinds, first, second, left_by_caller);
}

u32 ai_first_in_line(CPU* c) {
    const u32 of_goal = c->r[4];
    const u32 from = c->r[5];
    const u32 to = c->r[6];
    const u32 kinds = c->r[7];
    const u32 height = stack_argument(c, 4);
    const u32 ignored = stack_argument(c, 5);
    return first_in_line(c, of_goal, from, to, kinds, height, ignored);
}

u32 ai_thing_at(CPU* c) {
    const u32 buddy = c->r[5];
    const u32 place = c->r[6];
    const u32 kinds = c->r[7];
    const u32 ignored = stack_argument(c, 4);
    return thing_at(c, buddy, place, kinds, ignored);
}

void ai_pad_square_middle(CPU* c) {
    const u32 to = c->r[5];
    const u32 buddy = c->r[6];
    const u32 square = c->r[7];
    pad_square_middle(c, to, buddy, square);
}

u32 ai_places_within(CPU* c) {
    const u32 radius_squared = c->r[5];
    const u32 a = c->r[6];
    const u32 b = c->r[7];
    return within(radius_squared, a, b);
}

// GAME 800D17E0
u32 ai_unit_within(CPU* c) {
    const u32 who = c->r[5];
    const u32 radius_squared = c->r[6];
    const u32 place = c->r[7];
    return within(radius_squared, place, place_of(who));
}

// GAME 800D180C: whether it has come to the next place of its path; without a path it is where it should be
u32 ai_next_step_within(CPU* c) {
    const u32 of_mind = goal::mind(c->r[4]);
    const u32 who = c->r[5];
    const u32 radius_squared = c->r[6];
    if (mind::path_top(of_mind) < 0) return true;
    return within(radius_squared, place_of(who), path_next(of_mind));
}

void ai_step_away_from(CPU* c) {
    const u32 of_goal = c->r[4];
    const u32 other = c->r[5];
    step_away_from(of_goal, other);
}

// GAME 800D19B4: the time to walk from where its unit is
u32 ai_time_to_place(CPU* c) {
    const u32 of_mind = goal::mind(c->r[4]);
    const u32 place = c->r[5];
    return (u32)time_to_walk(place_of(mind::unit(of_mind)), place);
}

// GAME 800D19E0: ... to the next place of its path
u32 ai_time_to_next_step(CPU* c) {
    const u32 of_mind = goal::mind(c->r[4]);
    return (u32)time_to_walk(place_of(mind::unit(of_mind)), path_next(of_mind));
}

u32 ai_share_aside(CPU* c) {
    const u32 its_vehicle = c->r[5];
    const u32 way = c->r[6];
    return (u32)share_aside(its_vehicle, way);
}

u32 ai_share_ahead(CPU* c) {
    const u32 its_vehicle = c->r[5];
    const u32 way = c->r[6];
    return (u32)share_ahead(its_vehicle, way);
}

u32 ai_would_touch_body(CPU* c) {
    const u32 moved = c->r[5];
    const u32 other = c->r[6];
    const u32 place = c->r[7];
    return would_touch_body(c, moved, other, place);
}
