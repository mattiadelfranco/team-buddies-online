// ai_carry.cpp - the goals about what a Buddy has in its hands (sort 9; ai.h): it goes up to a crate and takes it, puts it
// down on its team's pad, throws it, gets rid of it, looks for something on the ground.
//
// The mind has no hands of its own: it presses the buttons of its unit's pad, as a player does, and sees what comes of it.
#include "ai.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 STEP_LENGTH = ra(0x80075F88u);        // unit: how far its last step took it, along x and z together
constexpr u32 CHOOSE_SQUARE = ra(0x80079370u);      // team, unit, mind: which square to fill, and from where: tells the mind
constexpr u32 GROUND_KIND = ra(0x800AC6C4u);        // place: the kind of ground there, with flags above it
constexpr u32 CRATE_HALF_SIZE = ra(0x800E8B94u);    // crate, where to write it, 1: how far a pile reaches from its middle
constexpr u32 IS_AT_HAND = ra(0x800E91ECu);         // crate, unit: it is the one the unit would take now
constexpr u32 CRATE_ON_PAD = ra(0x800E942Cu);       // pad, square: the crate there, 0 none
}

// The orders of these goals that are something of their own
enum Order : u32 {
    GO_FOR_CRATE = 45,
    CHOOSE_SQUARE = 46,                             // of the pad, for the crate it has
    PUT_DOWN = 47,
    TAKE_CRATE = 48,
    WALK_UP_TO_CRATE = 49,
    THROW_AT_CRATE = 50,
    EMPTY_ITS_HANDS = 51,                           // or its vehicle
    TURN_A_LITTLE = 55, WAIT_A_LITTLE = 56,         // over at once
    FIND_TOY = 58,
    STEP_OFF_PAD = 60,
    GO_TO_SQUARE = 78,                              // that is, to where it puts a crate down from
    JUMP_AND_THROW_FAR = 627,
    JUMP_AND_THROW = 636
};
// Orders for the smaller goals these make
constexpr u32 GO_TO_CRATE = 106, GO_AS_IT_IS = 98, WAIT_TO_LAND = 104, LOOK_ROUND = 612;

constexpr u32 UNLOAD_BUTTON = 0x1000, THROW_BUTTON = 0x2000;   // two of unit::ACT_BUTTONS
constexpr u32 NO_SQUARE = ~0u;

// The goal at work, with whom and what it is about
struct Task {
    CPU* c;
    u32 of_goal;
    u32 of_mind = goal::mind(of_goal);
    u32 buddy = mind::unit(of_mind);
    u32 its_crate = mind::crate(of_mind);
    u32 order() const { return order_row::number(goal::order_row(of_goal)); }
};

bool in_air(u32 buddy) { return (unit::body_flags(buddy) & unit::IN_AIR) != 0; }
bool is_carried(u32 what) { return (crate::state(what) & crate::CARRIED) != 0; }

struct Carry final : Goal {
    using Goal::Goal;
    void begin(CPU* c, u32 made, u32 order, u32 of_mind) const override;
    bool is_possible(const Job& job) const override;
    bool is_done(const Job& job) const override;
    bool begin_to_act(const Job& job) const override;
    bool act(const Job& job) const override;
    bool is_stuck(const Job& job) const override;
    bool get_free(const Job& job) const override;
};

// ------------------------------------------------------------------ into smaller goals
// It stands on the crate it wants, or so near that it has no room to turn to it
bool is_on_crate(const Task& task) {
    const s32 ROOM = 256, ABOVE_ITS_MIDDLE = 128;
    const u32 ONLY_HALF = 1;
    const StackRoom room(task.c, position::SIZE);
    const u32 half = room.address();
    call_game(task.c, routine::CRATE_HALF_SIZE, task.its_crate, half, ONLY_HALF);
    const s32 across = size_of(crate::x(task.its_crate) - unit::x(task.buddy));
    const s32 along = size_of(crate::z(task.its_crate) - unit::z(task.buddy));
    if (across > position::x(half) + ROOM || along > position::z(half) + ROOM) return false;
    return unit::y(task.buddy) <= crate::y(task.its_crate) - ABOVE_ITS_MIDDLE;
}

u32 half_between(s32 a, s32 b) { return (u32)(a + ((b - a) >> 1)); }

// Down from the crate, in two legs: half the way to beside it, then the rest. The goal made last is carried out first.
void step_off_crate(const Task& task) {
    const s32 A_SQUARE = 512;
    const u32 crate_at = task.its_crate + crate::POSITION;
    walk_past(task.of_mind, task.its_crate);
    const StackRoom room(task.c, 3 * position::SIZE);
    const u32 half_size = room.address(), beside = half_size + position::SIZE, half_way = beside + position::SIZE;
    const u32 ONLY_HALF = 1;
    call_game(task.c, routine::CRATE_HALF_SIZE, task.its_crate, half_size, ONLY_HALF);
    stand_beside(task.c, task.of_goal, beside, {task.buddy, crate_at, A_SQUARE, mind::other_crate(task.of_mind), half_size});
    position::x.set(half_way, half_between(position::x(crate_at), position::x(beside)));
    position::y.set(half_way, half_between(position::y(crate_at), position::y(beside)));
    position::z.set(half_way, half_between(position::z(crate_at), position::z(beside)));
    make_on_the_way(task.c, task.of_goal, GO_AS_IT_IS, half_way);
    make_on_the_way(task.c, task.of_goal, GO_AS_IT_IS, beside);
    goal_make(task.c, task.of_goal, WAIT_TO_LAND);
}

void go_for_crate(const Task& task) {
    const u32 crate_at = task.its_crate + crate::POSITION;
    if (call_game(task.c, routine::GROUND_KIND, crate_at) & GROUND_IS_A_WALL) {
        goal_make(task.c, task.of_goal, GO_FOR_CRATE);
        goal_make(task.c, task.of_goal, TURN_A_LITTLE);
        watch_crate(task.of_mind, 0);
        return;
    }
    if (is_on_crate(task)) step_off_crate(task);
    else make_on_the_way(task.c, task.of_goal, GO_TO_CRATE, crate_at);
}

// GAME 800D4AFC: what it does before the first bit
bool Carry::begin_to_act(const Job& job) const {
    const Task task{job.c, job.of_goal};
    switch (task.order()) {
    case GO_FOR_CRATE: go_for_crate(task); break;
    case STEP_OFF_PAD: go_beside_pad(task.c, task.of_goal, task.buddy); break;
    case GO_TO_SQUARE:
        goal_make(task.c, task.of_goal, LOOK_ROUND);
        goal_make(task.c, task.of_goal, WAIT_TO_LAND);
        make_on_the_way(task.c, task.of_goal, GO_AS_IT_IS, task.of_mind + mind::POINT);
        break;
    case WALK_UP_TO_CRATE:
        walk_past(task.of_mind, task.its_crate);
        goal_started(task.of_goal);
        break;
    default: goal_started(task.of_goal);
    }
    return true;
}

// ------------------------------------------------------------------ a bit of it
void find_toy(const Task& task) {
    const u32 WITHIN_SQUARED = 0x02400000, NO_LIMIT_KNOWN = 0;
    const u32 toy = nearest_thing(task.c, task.buddy, kind_bit(KIND_TOY), 0, WITHIN_SQUARED, NO_LIMIT_KNOWN);
    watch_item(task.of_mind, toy);
    walk_past(task.of_mind, mind::item(task.of_mind));
}

// It throws once it is on its way down, or when it has hardly any time left
bool is_time_to_throw(const Task& task) {
    const s16 LAST_CHANCE = 2;
    return unit::speed_y(task.buddy) >= 0 || goal::time(task.of_goal) == LAST_CHANCE;
}

void jump_and_throw(const Task& task, bool towards_its_point) {
    if (!in_air(task.buddy)) return press(task.buddy, unit::JUMP_BUTTON);
    if (!is_time_to_throw(task)) return;
    if (towards_its_point) {
        const Flat to = flat_at(task.of_mind + mind::POINT);
        walk_along(task.buddy, way_between_on_a_small_map(flat_at(place_of(task.buddy)), to));
    }
    press(task.buddy, unit::USE_BUTTON);
}

// GAME 800D4E5C. The orders that are done with one press, or need none, are over right away.
void do_a_bit(const Task& task) {
    const u32 USE_OR_UNLOAD = unit::vehicle(task.buddy) ? UNLOAD_BUTTON : (u32)unit::USE_BUTTON;
    switch (task.order()) {
    case CHOOSE_SQUARE:
        call_game(task.c, routine::CHOOSE_SQUARE, unit::team(task.buddy), task.buddy, task.of_mind);
        break;
    case PUT_DOWN: case EMPTY_ITS_HANDS: return press(task.buddy, USE_OR_UNLOAD);
    case TAKE_CRATE:
        press(task.buddy, unit::USE_BUTTON);
        return walk_past(task.of_mind, task.its_crate);
    case WALK_UP_TO_CRATE:
        release_pad(task.of_mind);
        return walk_to(task.buddy, task.its_crate);
    case THROW_AT_CRATE:
        release_pad(task.of_mind);
        walk_to(task.buddy, task.its_crate);
        press(task.buddy, THROW_BUTTON);
        break;
    case FIND_TOY: find_toy(task); break;
    case JUMP_AND_THROW_FAR: return jump_and_throw(task, true);
    case JUMP_AND_THROW: return jump_and_throw(task, false);
    default: release_pad(task.of_mind);
    }
    goal_finish_well(task.c, task.of_goal);
}

bool Carry::act(const Job& job) const { return always_done(Task{job.c, job.of_goal}, do_a_bit); }

// ------------------------------------------------------------------ whether it is done, and can be
bool has_empty_hands(u32 buddy) {
    const u32 its_vehicle = unit::vehicle(buddy);
    if (its_vehicle) return vehicle::crates(its_vehicle) == 0;
    return !unit::carries(buddy) && !unit::grabbed(buddy);
}

// The crate is out of its hands, or there is one where it was to go
bool has_put_down(const Task& task) {
    if (!unit::carries(task.buddy)) return true;
    const u32 its_pad = team::pad(unit::team(task.buddy));
    return call_game(task.c, routine::CRATE_ON_PAD, its_pad, mind::pad_place(task.of_mind)) != 0;
}

bool has_taken_crate(const Task& task) {
    if (!unit::carries(task.buddy)) return false;
    walk_past(task.of_mind, unit::carries(task.buddy));
    return true;
}

// GAME 800D5134: the other orders end by themselves
bool Carry::is_done(const Job& job) const {
    const Task task{job.c, job.of_goal};
    switch (task.order()) {
    case PUT_DOWN: return has_put_down(task);
    case TAKE_CRATE: return has_taken_crate(task);
    case WALK_UP_TO_CRATE: return call_game(task.c, routine::IS_AT_HAND, task.its_crate, task.buddy);
    case EMPTY_ITS_HANDS: case JUMP_AND_THROW_FAR: case JUMP_AND_THROW: return has_empty_hands(task.buddy);
    default: return false;
    }
}

// A pile, or a crate someone has, is not to be had: it is forgotten
bool can_take_crate(const Task& task) {
    if (crate::sides(task.its_crate) == crate::SINGLE && !is_carried(task.its_crate)) return true;
    watch_crate(task.of_mind, 0);
    return false;
}

// GAME 800D5408
bool Carry::is_possible(const Job& job) const {
    const Task task{job.c, job.of_goal};
    const u32 square = mind::pad_square(task.of_mind);
    const u32 its_vehicle = unit::vehicle(task.buddy);
    switch (task.order()) {
    case GO_FOR_CRATE: case WALK_UP_TO_CRATE: return task.its_crate && !is_carried(task.its_crate);
    case PUT_DOWN: return square != NO_SQUARE && stands_at_square(task.c, task.buddy, square);
    case TAKE_CRATE: return can_take_crate(task);
    case THROW_AT_CRATE: return !unit::carries(task.buddy);
    case EMPTY_ITS_HANDS: return its_vehicle ? vehicle::crates(its_vehicle) : true;
    case GO_TO_SQUARE: return square != NO_SQUARE;
    default: return true;
    }
}

// ------------------------------------------------------------------ when it gets nowhere
// GAME 800D5304: whether it gets nowhere. Each thought takes 1 off the goal's time (ai_goals.cpp): while it is stuck that is
// given back, while it gets on another goes.
bool Carry::is_stuck(const Job& job) const {
    const Task task{job.c, job.of_goal};
    mind::stuck.set(task.of_mind, mind::stuck(task.of_mind) + 1);
    const s16 left = goal::time(task.of_goal);
    switch (task.order()) {
    case PUT_DOWN: return true;
    case WALK_UP_TO_CRATE:
        if (touches(task.c, task.buddy, task.its_crate)) return true;
        mind::stuck.set(task.of_mind, 0);
        return false;
    }
    const bool walks = (s32)call_game(task.c, routine::STEP_LENGTH, task.buddy) >= unit::pace(task.buddy);
    goal::time.set(task.of_goal, (u32)(walks ? left - 1 : left + 1));
    if (walks) mind::stuck.set(task.of_mind, 0);
    return !walks;
}

// GAME 800D5660: the stick away from a place
void walk_away_from(u32 buddy, u32 place) {
    push_stick(buddy, way_between(flat_at(place), flat_at(place_of(buddy))), HARDLY_ANY_WAY);
}

// GAME 800D556C: 0 when it gives up. In front of the pad it takes a step back, looking at it.
bool Carry::get_free(const Job& job) const {
    const Task task{job.c, job.of_goal};
    const s32 STEPS_BACK_FROM = 4, GIVES_UP_AT = 13;
    const s32 stuck = (s32)mind::stuck(task.of_mind);
    if (task.order() == WALK_UP_TO_CRATE && touches(task.c, task.buddy, task.its_crate)) {
        walk_away_from(task.buddy, task.its_crate + crate::POSITION);
        return true;
    }
    if (task.order() == PUT_DOWN && stuck >= STEPS_BACK_FROM) {
        if (stuck >= GIVES_UP_AT) return false;
        press(task.buddy, unit::KEEP_FACING);
        unit::walk_z.set(task.buddy, -FULL);
        return true;
    }
    return goal_get_free(task.c, task.of_goal);
}

// How long it may take, 0: as long as any goal
s16 time_for(u32 order) {
    switch (order) {
    case PUT_DOWN: return 15;
    case WALK_UP_TO_CRATE: return 10;
    case TURN_A_LITTLE: case WAIT_A_LITTLE: return 1;
    case JUMP_AND_THROW_FAR: case JUMP_AND_THROW: return 50;
    default: return 0;
    }
}

// GAME 800D4A68
void Carry::begin(CPU*, u32 made, u32 order, u32 of_mind) const { goal_begin_with_time(made, order, of_mind, time_for); }

} // namespace

const Goal& CARRY = Carry{ra(0x800C4F9Cu)};

} // namespace ai

// ------------------------------------------------------------------ still called by their addresses (recomp/ai.inc)
using namespace ai;

void ai_carry_begin(CPU* c) { CARRY.begin(c, c->r[4], c->r[5], c->r[6]); }      // GAME 800D4A68
u32 ai_carry_begin_to_act(CPU* c) { return CARRY.begin_to_act({c, c->r[4]}); }  // GAME 800D4AFC
u32 ai_carry_act(CPU* c) { return CARRY.act({c, c->r[4]}); }                    // GAME 800D4E5C
u32 ai_carry_is_done(CPU* c) { return CARRY.is_done({c, c->r[4]}); }            // GAME 800D5134
u32 ai_carry_is_possible(CPU* c) { return CARRY.is_possible({c, c->r[4]}); }    // GAME 800D5408
u32 ai_carry_is_stuck(CPU* c) { return CARRY.is_stuck({c, c->r[4]}); }          // GAME 800D5304
u32 ai_carry_get_free(CPU* c) { return CARRY.get_free({c, c->r[4]}); }          // GAME 800D556C
