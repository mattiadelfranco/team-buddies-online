// ai_fight.cpp - the goals of a Buddy in a fight (sorts 101 to 108, 217, 218 and 227; ai.h): whom it fights and whom it
// helps, and firing until it can't hit any more.
#include "ai.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 OTHER_OF_COMPUTER = ra(0x80079D78u);  // team, unit: another member the computer steers, 0 none
constexpr u32 TAKEN_SEATS = ra(0x800F5A38u);        // vehicle: how many sit in it
}

// The sorts of goals
enum Fight : u32 {
    FIRE_WHILE_IT_HITS = 101,
    FIRE_AT_ENEMY = 102,                            // until that is no more
    GO_UP_AND_AIM = 103,                            // walks to it until it could hit
    HELP_ANOTHER = 104,                             // the friend it goes with is another of the computer's
    GO_WITH_ATTACKER = 105,                         // who hurt it is its friend now
    TURN_ON_ATTACKER = 106,
    FORGET_ENEMY = 107,
    FIGHT_SCENERY = 108,                            // the nearest
    FIRE_FIRST_WEAPON = 217, FIRE_SECOND_WEAPON = 218,   // of its vehicle, as FIRE_AT_ENEMY
    FIRE_GOING_BACK = 227
};
// Orders for the smaller goals these make
constexpr u32 GO_UP_TO_ENEMY = 655, FIRE_ONCE = 136;

void fight(const Job& job, u32 whom) { watch(job.of_mind, mind::enemy, whom); }
void go_with(const Job& job, u32 whom) { watch(job.of_mind, mind::friend_unit, whom); }

// ------------------------------------------------------------------ whether it could hit
void set_in_reach(u32 buddy, bool in_reach) {
    const u32 others = unit::state_flags(buddy) & ~unit::TARGET_IN_REACH;
    unit::state_flags.set(buddy, in_reach ? others | unit::TARGET_IN_REACH : others);
}

bool may_hit_with_bare_hands(const Job& job) {
    const u32 ARMS_REACH_SQUARED = 0x63FFF;
    const bool in_reach = distance_squared(measured_from(job.buddy), job.enemy + thing::POSITION) <= ARMS_REACH_SQUARED;
    set_in_reach(job.buddy, in_reach);
    return in_reach && faces_thing(job.buddy, job.enemy);
}

bool may_hit_with_weapon(const Job& job) {
    const u32 ALL_ITS_REACH = 0, IT_CAN = 1;
    const u16 MISSES_TOO_LONG = 2;
    if (unit::target(job.buddy) == job.enemy)
        return can_hit(job.c, job.of_mind, ALL_ITS_REACH) == IT_CAN && unit::not_hit_steps(job.buddy) < MISSES_TOO_LONG;
    if (!(unit::state_flags(job.buddy) & unit::TARGET_IN_REACH)) return false;
    if (faces_thing(job.buddy, job.enemy)) return true;
    set_in_reach(job.buddy, false);
    return false;
}

// GAME 800D92A4: whether it may hit its enemy if it fires now. From a vehicle it always may.
bool may_hit(const Job& job) {
    if (unit::vehicle(job.buddy)) return true;
    if (!(unit::state_flags(job.buddy) & (unit::TARGET_IN_REACH | unit::AIM_POSSIBLE))) return false;
    return unit::in_hand(job.buddy) ? may_hit_with_weapon(job) : may_hit_with_bare_hands(job);
}

// ------------------------------------------------------------------ a bit of it
// How long it may take, in thoughts; the others as long as any goal. One that fires chooses how
void get_ready(const Job& job) {
    const u32 MS_IN_THOUGHT = 40;
    const u32 TIME_TO_FIRE = 25, TIME_TO_GO_UP = 50;
    switch (job.sort()) {
    case FIRE_WHILE_IT_HITS: case FIRE_AT_ENEMY: case FIRE_FIRST_WEAPON: case FIRE_SECOND_WEAPON:
        goal::time.set(job.of_goal, TIME_TO_FIRE);
        return choose_firing(job.c, job.of_mind);
    case GO_UP_AND_AIM: return goal::time.set(job.of_goal, TIME_TO_GO_UP);
    case FIRE_GOING_BACK: return goal::time.set(job.of_goal, order_row::time(goal::order_row(job.of_goal)) / MS_IN_THOUGHT);
    }
}

// One that is all but frozen breaks at a blow: before it fires on, it goes up to it and strikes. The last made is first.
void fire(const Job& job) {
    const s32 ALL_BUT_FROZEN = 90;
    press_to_fire(job.c, job.of_mind);
    if ((s32)frozen_percent(job.enemy) < ALL_BUT_FROZEN) return;
    goal_make_before(job.c, job.of_goal, GO_UP_TO_ENEMY);
    goal_make_before(job.c, job.of_goal, FIRE_ONCE);
}

void fire_from_vehicle(const Job& job, u16 which) {
    vehicle::which_weapon.set(unit::vehicle(job.buddy), which);
    press_to_fire(job.c, job.of_mind);
}

// What it aims at is what it fights from now on, which need not be what it wanted to
void go_up_and_aim(const Job& job) {
    release_pad(job.of_mind);
    walk_to(job.buddy, job.enemy);
    take_target(job.c, job.buddy, job.enemy);
    fight(job, unit::target(job.buddy));
}

void fire_going_back(u32 buddy) {
    press(buddy, unit::FIRE_BUTTON | unit::KEEP_FACING);
    unit::walk_z.set(buddy, -FULL);
}

struct Fighting final : Goal {
    using Goal::Goal;
    void begin(CPU* c, u32 made, u32 order, u32 of_mind) const override;
    bool is_possible(const Job& job) const override;
    bool is_done(const Job& job) const override;
    bool act(const Job& job) const override;
    bool is_stuck(const Job& job) const override;
    bool get_free(const Job& job) const override;
};

// GAME 800D8900. Those that only choose someone are over right away.
void do_a_bit(const Job& job) {
    const u16 FIRST = 1, SECOND = 2;
    const u32 attacker = mind::attacker(job.of_mind);
    switch (job.sort()) {
    case FIRE_WHILE_IT_HITS: case FIRE_AT_ENEMY: return fire(job);
    case FIRE_FIRST_WEAPON: return fire_from_vehicle(job, FIRST);
    case FIRE_SECOND_WEAPON: return fire_from_vehicle(job, SECOND);
    case FIRE_GOING_BACK: return fire_going_back(job.buddy);
    case GO_UP_AND_AIM:
        go_up_and_aim(job);
        break;
    case HELP_ANOTHER:
        go_with(job, call_game(job.c, routine::OTHER_OF_COMPUTER, unit::team(job.buddy), job.buddy));
        break;
    case GO_WITH_ATTACKER:
        go_with(job, attacker);
        walk_past(job.of_mind, mind::friend_unit(job.of_mind));
        break;
    case TURN_ON_ATTACKER:
        fight(job, attacker);
        walk_past(job.of_mind, mind::enemy(job.of_mind));
        break;
    case FORGET_ENEMY:
        fight(job, 0);
        walk_past(job.of_mind, 0);
        break;
    case FIGHT_SCENERY: {
        const u32 NO_MARK = 0, NO_LIMIT = 0, NO_DISTANCE_YET = 0;
        fight(job, nearest_thing(job.c, job.buddy, kind_bit(KIND_SCENERY), NO_MARK, NO_LIMIT, NO_DISTANCE_YET));
        break;
    }
    default: return;
    }
    goal_finish_well(job.c, job.of_goal);
}

bool Fighting::act(const Job& job) const { return always_done(job, do_a_bit); }

// ------------------------------------------------------------------ whether it is done, and can be
// A vehicle no one sits in any more, a unit that is dead
bool is_beaten(const Job& job) {
    switch (sort_of(job.c, job.enemy)) {
    case thing::VEHICLE: return call_game(job.c, routine::TAKEN_SEATS, job.enemy) == 0;
    case thing::UNIT: return (unit::state_flags(job.enemy) & unit::GONE) != 0;
    default: return false;
    }
}

// With something in its hands it can't fire yet, and goes on until they are empty
bool has_fired_enough(const Job& job) {
    if (!may_hit(job)) return what_it_carries(job.c, job.buddy) == 0;
    if (!is_beaten(job)) return false;
    enemy_forget(job.of_mind);
    return true;
}

// GAME 800D8D14: the others end by themselves
bool Fighting::is_done(const Job& job) const {
    switch (job.sort()) {
    case GO_UP_AND_AIM: return may_hit(job);
    case FIRE_WHILE_IT_HITS: return !may_hit(job);
    case FORGET_ENEMY: return job.enemy == 0;
    case FIRE_AT_ENEMY: case FIRE_FIRST_WEAPON: case FIRE_SECOND_WEAPON: return has_fired_enough(job);
    default: return false;
    }
}

bool may_fire(const Job& job) { return what_it_carries(job.c, job.buddy) || (job.enemy && may_hit(job)); }

// GAME 800D8EA8
bool Fighting::is_possible(const Job& job) const {
    const u32 attacker = mind::attacker(job.of_mind);
    const bool another_hurt_it = attacker && attacker != job.buddy;
    switch (job.sort()) {
    case GO_WITH_ATTACKER: return another_hurt_it && kind_of(job.c, attacker) == KIND_UNIT;
    case TURN_ON_ATTACKER: return another_hurt_it;
    case FIRE_AT_ENEMY: return may_fire(job);
    case FIRE_WHILE_IT_HITS:
        return what_it_carries(job.c, job.buddy) || (job.enemy && kind_of(job.c, job.enemy) == KIND_VEHICLE && may_hit(job));
    case GO_UP_AND_AIM: return enemy_in_sight(job.c, job.of_mind);
    case FIRE_FIRST_WEAPON: case FIRE_SECOND_WEAPON: return unit::vehicle(job.buddy) && may_fire(job);
    default: return true;
    }
}

// ------------------------------------------------------------------ when it gets nowhere
// GAME 800D9148: it has come so near that it only pushes against its enemy
bool Fighting::is_stuck(const Job& job) const {
    mind::stuck.set(job.of_mind, mind::stuck(job.of_mind) + 1);
    if (job.sort() == GO_UP_AND_AIM && (touches(job.c, job.buddy, job.enemy) || touches(job.c, job.enemy, job.buddy))) return true;
    mind::stuck.set(job.of_mind, 0);
    return false;
}

// GAME 800D91E4: it steps back, with a jump when only the enemy touches it and not the other way round
bool Fighting::get_free(const Job& job) const {
    const bool it_touches = touches(job.c, job.buddy, job.enemy);
    if (!it_touches && !touches(job.c, job.enemy, job.buddy)) return goal_get_free(job.c, job.of_goal);
    step_away_from(job.of_goal, job.enemy);
    if (!it_touches) press(job.buddy, unit::JUMP_BUTTON);
    return true;
}

// GAME 800D8834
void Fighting::begin(CPU* c, u32 made, u32 order, u32 of_mind) const {
    goal_begin(made, order, of_mind);
    get_ready({c, made});
}

} // namespace

const Goal& FIGHT = Fighting{ra(0x800C51DCu)};

} // namespace ai

// ------------------------------------------------------------------ still called by their addresses (recomp/ai.inc)
using namespace ai;

void ai_fight_begin(CPU* c) { FIGHT.begin(c, c->r[4], c->r[5], c->r[6]); }    // GAME 800D8834
u32 ai_fight_act(CPU* c) { return FIGHT.act({c, c->r[4]}); }                  // GAME 800D8900
u32 ai_fight_is_done(CPU* c) { return FIGHT.is_done({c, c->r[4]}); }          // GAME 800D8D14
u32 ai_fight_is_possible(CPU* c) { return FIGHT.is_possible({c, c->r[4]}); }  // GAME 800D8EA8
u32 ai_fight_is_stuck(CPU* c) { return FIGHT.is_stuck({c, c->r[4]}); }        // GAME 800D9148
u32 ai_fight_get_free(CPU* c) { return FIGHT.get_free({c, c->r[4]}); }        // GAME 800D91E4
