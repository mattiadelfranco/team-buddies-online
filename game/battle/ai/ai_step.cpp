// ai_step.cpp - the goal that does the walking (sorts 41, 49 to 53, 71, 72, 199 to 205, 216 and 220; ai.h). The goals to go
// somewhere (ai_go.cpp) have a way found, and that makes one of these for each of its legs: straight to the next place of
// the mind's path, until it is near enough. The sorts differ in what near enough is, and a few in how it walks.
//
// They too come in two kinds: one takes a place along and puts it on the path, and takes it off when it is over.
#include "ai.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 AREA_AHEAD = ra(0x8005D96Cu);         // unit, distance: the area it would come into, 0 none
constexpr u32 STEP_LENGTH = ra(0x80075F88u);        // unit: how far its last step took it, along x and z together
constexpr u32 MEMBER_AT_POINT = ra(0x80079EB8u);    // team, place, unit: another member that has this place in mind, 0 none
constexpr u32 PLACE_IN_BODY = ra(0x800808ACu);      // body, place, 0: a bit for each axis along which it is within
constexpr u32 HAS_SHAPE = ra(0x80081124u);          // body, shape: it, or a part of it, has that shape
constexpr u32 AREA_MIDDLE = ra(0x800830C4u);        // area, where to write it
constexpr u32 GROUND_IS_STEEP = ra(0x800A9858u);    // x, z
}

constexpr u32 NO_POINT = ra(0x8010E674u);           // a place, what a mind's point is when it has none
constexpr u32 TOO_NEAR_TO_AIM = ra(0x8010E698u);    // 1: the last asked stands too near to its enemy. One for them all

// The sorts, by what they walk to
enum Sort : u32 {
    TO_WHERE_IT_HITS = 41,
    LANDS = 49,                                     // jumps off what it is on, if need be, and comes down
    INTO_ZONE = 50,
    TO_CRATE = 51,
    TO_A_POINT_OF_ITS_OWN = 53,                     // which no friend has in mind
    AHEAD = 71,                                     // one step
    TO_FRIEND = 72,
    INTO_ENEMY = 199,
    OUT_OF_BLAST = 200,                             // that is still within reach
    SOMEWHAT_NEAR_PLACE = 201, NEAR_PLACE = 202, TO_PLACE_EXACTLY = 203, SLOWLY = 204,
    ROLLS_ON = 205,
    TO_VEHICLE = 216,
    AT_RANDOM = 220                                 // for some time; turns where it can't go on
};

constexpr u32 HALF_A_SQUARE = 256, QUARTER_SQUARED = 128 * 128, HALF_SQUARED = HALF_A_SQUARE * HALF_A_SQUARE;
constexpr u32 ANGLES = 4096, EIGHTH_TURN = ANGLES / 8;

// The goal at work, with whom and what it is about
struct Walk {
    CPU* c;
    u32 of_goal;
    u32 of_mind = goal::mind(of_goal);
    u32 buddy = mind::unit(of_mind);
    u32 enemy = mind::enemy(of_mind);
    u32 sort() const { return order_row::sort(goal::order_row(of_goal)); }
};

struct StraightOn : Goal {
    using Goal::Goal;
    void begin(CPU* c, u32 made, u32 order, u32 of_mind) const override;
    bool is_possible(const Job& job) const override;
    bool is_done(const Job& job) const override;
    bool begin_to_act(const Job& job) const override;
    bool act(const Job& job) const override;
    bool is_stuck(const Job& job) const override;
};

struct StraightToPlace final : StraightOn {
    using StraightOn::StraightOn;
    bool finish(const Job& job, bool well) const override { return finish_with_place(job.c, job.of_goal, well); }
};

bool in_air(u32 buddy) { return (unit::body_flags(buddy) & unit::IN_AIR) != 0; }
s32 step_length(const Walk& walk) { return (s32)call_game(walk.c, routine::STEP_LENGTH, walk.buddy); }

// Seen from above, whether a place is inside a thing's body
bool is_inside(CPU* c, u32 what, u32 place) {
    const u32 ALONG_X_AND_Z = 5;
    return (call_game(c, routine::PLACE_IN_BODY, what + thing::BODY, place) & ALONG_X_AND_Z) == ALONG_X_AND_Z;
}

// ------------------------------------------------------------------ walking
// What it steps into next does something to it: it jumps over, unless the place it goes to is right there
bool jumps_over_area(const Walk& walk, u32 area) {
    const s32 RIGHT_THERE = 128;
    const StackRoom middle(walk.c, position::SIZE);
    call_game(walk.c, routine::AREA_MIDDLE, area, middle.address());
    const Flat off = way_between_on_a_small_map(flat_at(path_next(walk.of_mind)), flat_at(middle.address()));
    return size_of(off.x) > RIGHT_THERE || size_of(off.z) > RIGHT_THERE;
}

// The ground where it will be in a step is too steep to walk up, and it stands on the ground: it hops
bool hops_up_slope(const Walk& walk) {
    const u32 STEP_SHIFT = 6, GHOST = 34;
    const u32 buddy = walk.buddy;
    const StackRoom next(walk.c, position::SIZE);
    position::x.set(next.address(), (u32)(unit::x(buddy) + (unit::speed_x(buddy) >> STEP_SHIFT)));
    position::z.set(next.address(), (u32)(unit::z(buddy) + (unit::speed_z(buddy) >> STEP_SHIFT)));
    if (!on_the_map(walk.c, next.address())) return false;
    const Flat there = flat_at(next.address());
    if (!call_game(walk.c, routine::GROUND_IS_STEEP, (u32)there.x, (u32)there.z)) return false;
    if (unit::stands_on(buddy) || unit::body_flags(buddy) & (unit::IN_AIR | unit::JUMPED)) return false;
    return unit_type::number(unit::type(buddy)) != GHOST;
}

// On two kinds of ground it hops all the time, if its type springs up well enough
bool should_jump(const Walk& walk) {
    const u32 HOPPED_ON = 4, HOPPED_ON_TOO = 7, SPRINGS_WELL = 3975;
    const u32 area = call_game(walk.c, routine::AREA_AHEAD, walk.buddy, HALF_A_SQUARE);
    if (area && unit::effect_flags(walk.buddy) & unit::MAY_GO_IN) return jumps_over_area(walk, area);
    const u32 ground = unit::ground(walk.buddy);
    if (ground == HOPPED_ON || ground == HOPPED_ON_TOO) return unit_type::warmth_kept(unit::type(walk.buddy)) >= SPRINGS_WELL;
    return hops_up_slope(walk);
}

// GAME 800D725C: the stick in the one of its eight directions that is nearest to a way, and a jump if there is need of one
void walk_straight(const Walk& walk, Flat way) {
    const s32 across = size_of(way.x), along = size_of(way.z);
    const bool only_across = across > 2 * along, only_along = along > 2 * across;
    unit::buttons_held.set(walk.buddy, 0);
    push_stick(walk.buddy, {only_along ? 0 : way.x, only_across ? 0 : way.z}, HARDLY_ANY_WAY);
    if (should_jump(walk)) press(walk.buddy, unit::JUMP_BUTTON);
}

// GAME 800D63D8
void walk_to_next_place(const Walk& walk) {
    walk_straight(walk, way_between(flat_at(place_of(walk.buddy)), flat_at(path_next(walk.of_mind))));
}

// GAME 800D6370. The port made only x of this one ready for a larger map.
void walk_to_thing(const Walk& walk, u32 what) {
    const Flat from = flat_at(place_of(walk.buddy)), to = flat_at(place_of(what));
    walk_straight(walk, way_between(from, to));
}

// GAME 800D62D4: what the stick says is meant as seen by its unit, who looks at its enemy: turned to be so on the map
void turn_stick_with_unit(u32 buddy) {
    const u32 ONE_SHIFT = 12;
    const Flat ahead = direction_at((u32)unit::facing(buddy));
    const Flat stick = {unit::walk_x(buddy), unit::walk_z(buddy)};
    press(buddy, unit::KEEP_FACING);
    unit::walk_x.set(buddy, (u32)((product(ahead.z, stick.x) - product(ahead.x, stick.z)) >> ONE_SHIFT));
    unit::walk_z.set(buddy, (u32)((product(ahead.x, stick.x) + product(ahead.z, stick.z)) >> ONE_SHIFT));
}

// To where it can hit its enemy. When it is too near it turns to it, fires and steps back.
void walk_to_where_it_hits(const Walk& walk) {
    const u32 WHOLE_REACH = 0, TOO_NEAR = ~0u;
    if (mem_read32(TOO_NEAR_TO_AIM)) {
        walk_to(walk.buddy, walk.enemy);
        if (!faces_thing(walk.buddy, walk.enemy)) return;
        press(walk.buddy, unit::FIRE_BUTTON | unit::KEEP_FACING);
        unit::walk_z.set(walk.buddy, -FULL);
        return;
    }
    walk_to_next_place(walk);
    if (can_hit(walk.c, walk.of_mind, WHOLE_REACH) == TOO_NEAR) turn_stick_with_unit(walk.buddy);
}

void come_down(const Walk& walk) {
    if (!in_air(walk.buddy)) {
        const bool slides = (unit::state_flags(walk.buddy) & unit::SLIDING) != 0;
        if (!slides) press(walk.buddy, unit::JUMP_BUTTON);
        return;
    }
    const bool falls = unit::speed_y(walk.buddy) >= 0;
    if (falls) walk_straight(walk, facing_of(walk.buddy));
}

// GAME 800D7510: whether something it does not touch yet, or the end of the ground, is half a square further that way
bool is_blocked(const Walk& walk, u32 direction) {
    const u32 HALF_SQUARE_SHIFT = 3, KINDS = kind_bit(KIND_SCENERY) | kind_bit(9), HEIGHT = (u32)-512, NOTHING_IGNORED = 0;
    const StackRoom room(walk.c, position::SIZE);
    const u32 there = room.address(), here = place_of(walk.buddy);
    position::x.set(there, (u32)(position::x(here) + (position::x(direction) >> HALF_SQUARE_SHIFT)));
    position::y.set(there, (u32)(position::y(here) + (position::y(direction) >> HALF_SQUARE_SHIFT)));
    position::z.set(there, (u32)(position::z(here) + (position::z(direction) >> HALF_SQUARE_SHIFT)));
    if (!on_the_map(walk.c, there)) return true;
    const u32 what = first_in_line(walk.c, walk.of_goal, here, there, KINDS, HEIGHT, NOTHING_IGNORED);
    if (what && !touches(walk.c, walk.buddy, what)) return true;
    return mem_read32(LEDGE_CROSSED) != 0;
}

void write_direction(u32 to, u32 angle) {
    const Flat direction = direction_at(angle);
    position::x.set(to, (u32)direction.x);
    position::y.set(to, 0);
    position::z.set(to, (u32)direction.z);
    position::half_6.set(to, angle % ANGLES);
}

// Its path is a single direction here, with the angle of it. Where that way is blocked it turns an eighth to the one side,
// or if that is free, and the first is not, to the other.
void walk_at_random(const Walk& walk) {
    const StackRoom room(walk.c, 2 * position::SIZE);
    const u32 one_side = room.address(), other_side = one_side + position::SIZE;
    if (mind::path_top(walk.of_mind) == -1) {
        const u32 ALONG_X = 4096;
        position::first_half.set(one_side, ALONG_X);
        position::second_half.set(one_side, 0);
        path_add(walk.of_mind, one_side);
    }
    const u32 direction = path_next(walk.of_mind);
    walk_straight(walk, flat_at(direction));
    if (!is_blocked(walk, direction)) return;
    const u32 angle = position::half_6(direction);
    write_direction(one_side, angle + EIGHTH_TURN);
    u32 chosen = one_side;
    if (is_blocked(walk, one_side)) {
        write_direction(other_side, angle - EIGHTH_TURN);
        if (!is_blocked(walk, other_side)) chosen = other_side;
    }
    path_drop(walk.of_mind);
    path_add(walk.of_mind, chosen);
}

// GAME 800D652C: one thought's worth of it
void do_a_bit(const Walk& walk) {
    switch (walk.sort()) {
    case TO_WHERE_IT_HITS: return walk_to_where_it_hits(walk);
    case LANDS: return come_down(walk);
    case INTO_ZONE: case TO_CRATE: case TO_A_POINT_OF_ITS_OWN: case INTO_ENEMY: case TO_PLACE_EXACTLY: case NEAR_PLACE:
    case SOMEWHAT_NEAR_PLACE: case TO_VEHICLE:
        return walk_to_next_place(walk);
    case SLOWLY:
        if (within(HALF_SQUARED, path_next(walk.of_mind), place_of(walk.buddy))) press(walk.buddy, unit::WALK_SLOWLY);
        return walk_to_next_place(walk);
    case AHEAD:
        walk_straight(walk, facing_of(walk.buddy));
        goal_finish_well(walk.c, walk.of_goal);
        return;
    case TO_FRIEND: return walk_to_thing(walk, mind::friend_unit(walk.of_mind));
    case OUT_OF_BLAST: return walk_straight(walk, flat_at(path_next(walk.of_mind)));   // its path is a direction
    case ROLLS_ON:
        unit::pace.set(walk.buddy, 0);
        return walk_ahead(walk.buddy);
    case AT_RANDOM: return walk_at_random(walk);
    }
}

bool StraightOn::act(const Job& job) const { return always_done(Walk{job.c, job.of_goal}, do_a_bit); }

// ------------------------------------------------------------------ whether it is there
// Within reach of the place, and no more where its own shots burst. The game's fault: it takes how wide they burst for the
// square of that, so any distance is enough.
bool is_out_of_blast(const Walk& walk) {
    const u32 next = path_next(walk.of_mind), here = place_of(walk.buddy);
    const u32 reach = attack_reach(walk.of_mind);
    if (!within(reach * reach - HALF_SQUARED, next, here)) return false;
    return !within(blast_radius(walk.of_mind), path_next(walk.of_mind), here);
}

// It touches the crate, or what it bumps into is standing in it
bool touches_crate(const Walk& walk) {
    const u32 touched = unit::touched(walk.buddy), its_crate = mind::crate(walk.of_mind);
    if (!touched || !its_crate) return false;
    return touched == its_crate || is_inside(walk.c, its_crate, place_of(touched));
}

bool can_hit_from_here(const Walk& walk) {
    const u32 MOST_OF_ITS_REACH = 12, NO = 0, TOO_NEAR = ~0u;
    const u32 answer = can_hit(walk.c, walk.of_mind, MOST_OF_ITS_REACH);
    if (answer == NO) return next_step_within(walk.of_mind, QUARTER_SQUARED);
    if (answer != TOO_NEAR) return true;
    mem_write32(TOO_NEAR_TO_AIM, 1);
    return false;
}

bool has_rolled_out(const Walk& walk) {
    const u32 ANYWHERE_NEAR = 28900 * 28900;
    if (!next_step_within(walk.of_mind, ANYWHERE_NEAR)) return false;
    unit::pace.set(walk.buddy, 0);
    return true;
}

// Most sorts are there as well when what they bump into stands on the place they go to
bool counts_what_it_bumps_into(u32 sort) {
    switch (sort) {
    case TO_CRATE: case TO_A_POINT_OF_ITS_OWN: case TO_FRIEND: case OUT_OF_BLAST: case TO_PLACE_EXACTLY: case NEAR_PLACE:
    case SOMEWHAT_NEAR_PLACE: case SLOWLY: case TO_VEHICLE:
        return true;
    default: return false;
    }
}

// GAME 800D6A44. One that was just sent somewhere by a teleport or a launching pad goes on from there.
bool StraightOn::is_done(const Job& job) const {
    const Walk walk{job.c, job.of_goal};
    const u32 TWO_AND_A_HALF_SQUARED = 1280 * 1280, A_LITTLE_OFF_SQUARED = 640 * 640, EXACTLY_SQUARED = 16 * 16;
    if (unit::effect_flags(walk.buddy) & unit::JUST_SENT) return true;
    const u32 sort = walk.sort(), touched = unit::touched(walk.buddy);
    if (touched && counts_what_it_bumps_into(sort) && is_inside(walk.c, touched, path_next(walk.of_mind))) return true;
    switch (sort) {
    case TO_WHERE_IT_HITS: return can_hit_from_here(walk);
    case INTO_ZONE: {
        const s32 reach = zone::reach(mind::zone(walk.of_mind));
        return next_step_within(walk.of_mind, (u32)product(reach, reach));
    }
    case TO_CRATE: return next_step_within(walk.of_mind, QUARTER_SQUARED) || touches_crate(walk);
    case TO_A_POINT_OF_ITS_OWN: case SLOWLY: return next_step_within(walk.of_mind, QUARTER_SQUARED);
    case AHEAD: return (u32)step_length(walk);
    case TO_FRIEND: return within(A_LITTLE_OFF_SQUARED, place_of(mind::friend_unit(walk.of_mind)), place_of(walk.buddy));
    case INTO_ENEMY: return touched == walk.enemy || next_step_within(walk.of_mind, QUARTER_SQUARED);
    case OUT_OF_BLAST: return is_out_of_blast(walk);
    case TO_PLACE_EXACTLY: return next_step_within(walk.of_mind, EXACTLY_SQUARED);
    case NEAR_PLACE: return next_step_within(walk.of_mind, TWO_AND_A_HALF_SQUARED);
    case SOMEWHAT_NEAR_PLACE: return next_step_within(walk.of_mind, A_LITTLE_OFF_SQUARED);
    case ROLLS_ON: return has_rolled_out(walk);
    case TO_VEHICLE: return next_step_within(walk.of_mind, HALF_SQUARED) || touched == mind::vehicle(walk.of_mind);
    case AT_RANDOM: return goal::time(walk.of_goal) == 1;
    default: return false;
    }
}

// ------------------------------------------------------------------ whether it can, and whether it gets on
bool can_go_to_crate(const Walk& walk) {
    if (!(unit::effect_flags(walk.buddy) & unit::TELEPORTS)) return true;
    watch_crate(walk.of_mind, 0);
    return false;
}

bool has_point_to_itself(const Walk& walk) {
    const u32 point = walk.of_mind + mind::POINT;
    if (!call_game(walk.c, routine::MEMBER_AT_POINT, unit::team(walk.buddy), point, walk.buddy)) return true;
    set_point(walk.of_mind, NO_POINT);
    return false;
}

// GAME 800D6FF8
bool StraightOn::is_possible(const Job& job) const {
    const Walk walk{job.c, job.of_goal};
    switch (walk.sort()) {
    case TO_WHERE_IT_HITS:
        mem_write32(TOO_NEAR_TO_AIM, 0);
        return walk.enemy != 0;
    case INTO_ENEMY: return walk.enemy != 0;
    case INTO_ZONE: return mind::zone(walk.of_mind) != 0;
    case TO_CRATE: return can_go_to_crate(walk);
    case TO_A_POINT_OF_ITS_OWN: return has_point_to_itself(walk);
    case TO_FRIEND: return mind::friend_unit(walk.of_mind) != 0;
    default: return true;
    }
}

// Its last step was much shorter than its pace. The port's: once it has begun to step aside (ai_goals.cpp) hardly moving
// counts too, because one that pressed against a thing slowed down so much that it seemed not to mean to walk.
bool makes_no_way(const Walk& walk) {
    const u32 STEPS_ASIDE_FROM = 30, HARDLY_MOVES = 40;
    const u32 three_quarters = (u32)(3 * unit::pace(walk.buddy)) << 10 >> 12;   // a pace below 0 is taken for a very long one
    const bool steps_aside = mind::stuck(walk.of_mind) >= STEPS_ASIDE_FROM;
    const u32 least = steps_aside && three_quarters < HARDLY_MOVES ? HARDLY_MOVES : three_quarters;
    return (u32)step_length(walk) < least;
}

bool bumps_into_box(const Walk& walk) {
    const u32 touched = unit::touched(walk.buddy);
    return touched && call_game(walk.c, routine::HAS_SHAPE, touched + thing::BODY, body::BOX);
}

// GAME 800D6F00: while it gets nowhere the goal's time stands still. ai_walks: the port's own count of how long it has
// been at one place (ai_detour.cpp).
bool StraightOn::is_stuck(const Job& job) const {
    const Walk walk{job.c, job.of_goal};
    const bool slides = (unit::state_flags(walk.buddy) & unit::SLIDING) != 0;
    if (!makes_no_way(walk) && !bumps_into_box(walk) && !slides) {
        mind::stuck.set(walk.of_mind, ai_walks(walk.buddy, 0));
        return false;
    }
    goal::time.set(walk.of_goal, (u32)(goal::time(walk.of_goal) + 1));
    mind::stuck.set(walk.of_mind, ai_walks(walk.buddy, mind::stuck(walk.of_mind) + 1));
    return true;
}

// GAME 800D64CC: who sits in a vehicle gets out first
bool StraightOn::begin_to_act(const Job& job) const {
    const Walk walk{job.c, job.of_goal};
    const u32 GET_OUT = 214;                        // an order
    if (unit::vehicle(walk.buddy)) goal_make(walk.c, walk.of_goal, GET_OUT);
    else goal_started(walk.of_goal);
    return true;
}

// GAME 800D6464
void StraightOn::begin(CPU*, u32 made, u32 order, u32 of_mind) const {
    const u32 THOUGHT = 40;                         // thousandths of a second
    goal_begin(made, order, of_mind);
    const u32 row = goal::order_row(made);
    if (order_row::sort(row) == AT_RANDOM) goal::time.set(made, order_row::time(row) / THOUGHT);
}

} // namespace

const Goal& WALK = StraightOn{ra(0x800C505Cu), Layout::BEHIND_A_POINTER};
const Goal& WALK_TO_PLACE = StraightToPlace{ra(0x800C4FFCu), Layout::BEHIND_A_POINTER};

// GAME 800D7750 with 800D7968
u32 step_make_to_place(CPU* c, u32 memory, u32 order, u32 of_mind, u32 place) {
    const u32 LEAST_TIME = 60;
    return make_with_place(c, memory, WALK_TO_PLACE, order, of_mind, place, LEAST_TIME);
}

} // namespace ai

// ------------------------------------------------------------------ still called by their addresses (recomp/ai.inc)
// The game gives them the address where the goal's address is.
using namespace ai;

void ai_step_begin(CPU* c) { WALK.begin(c, goal_at(c->r[4]), c->r[5], c->r[6]); }      // GAME 800D6464
u32 ai_step_begin_to_act(CPU* c) { return WALK.begin_to_act({c, goal_at(c->r[4])}); }  // GAME 800D64CC
u32 ai_step_act(CPU* c) { return WALK.act({c, goal_at(c->r[4])}); }                    // GAME 800D652C
u32 ai_step_is_done(CPU* c) { return WALK.is_done({c, goal_at(c->r[4])}); }            // GAME 800D6A44
u32 ai_step_is_possible(CPU* c) { return WALK.is_possible({c, goal_at(c->r[4])}); }    // GAME 800D6FF8
u32 ai_step_is_stuck(CPU* c) { return WALK.is_stuck({c, goal_at(c->r[4])}); }          // GAME 800D6F00

// GAME 800D7750
u32 ai_step_make_to_place(CPU* c) { return step_make_to_place(c, c->r[4], c->r[6], c->r[7], argument_on_stack(c, 4)); }
