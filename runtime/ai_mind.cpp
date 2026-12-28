// ai_mind.cpp - a mind: what it remembers, the order it carries out, and the moment it chooses another (ai.h).
//
// ai::think is what the game calls for every unit, step after step. The rest are the small routines the orders use to
// look into the mind and to change it.
#include "ai.h"

namespace ai {
namespace {

namespace routine {
// the game's routines a mind calls: what each takes, and what it answers
constexpr u32 MAKE_GOAL = ra(0x800CF2DCu);          // root goal, order: the goal made from it
constexpr u32 MAKE_GOAL_ABOUT = ra(0x800CEFB0u);    // ... and about what
constexpr u32 FINISHED_GOAL = ra(0x800D0774u);      // root goal: a goal below it that is over, 0 none
constexpr u32 WORKING_GOAL = ra(0x800D06ECu);       // root goal: the deepest one, the one to carry on with
constexpr u32 GOAL_DEPTH = ra(0x8005460Cu);         // goal, 0: how many goals deep it goes
constexpr u32 LET_GO_GOALS = ra(0x800544B0u);       // goal: lets go of all below it
constexpr u32 GOAL_MEMORY = ra(0x800CED34u);        // memory for a goal
constexpr u32 GOAL_CONSTRUCT = ra(0x800CEE74u);     // goal
constexpr u32 GOAL_BEGIN = ra(0x800CEE08u);         // goal, order, mind
constexpr u32 WATCHER_CONSTRUCT = ra(0x80074AB0u);  // the part a mind shares with all that watch things
constexpr u32 WATCHER_DESTROY = ra(0x80074AD0u);
constexpr u32 WATCHER_JOIN = ra(0x80074B0Cu);       // gives it a place in the list of who watches what
constexpr u32 WATCH = ra(0x800725A4u);              // watcher, thing: tell it when the thing goes
constexpr u32 UNWATCH = ra(0x80074B50u);            // watcher, thing
constexpr u32 UNWATCH_ALL = ra(0x80074D14u);        // watcher
}

constexpr u32 STATE_TABLES = ra(0x80119968u);   // for each type of mind, -> its states
constexpr u32 NO_STEP = ra(0x8010E66Cu);        // the place that means "no next step"
constexpr u32 NO_POINT = ra(0x8010E674u);       // ... and "no place in mind"
constexpr u32 MIND_METHODS = ra(0x800C46CCu);   // the tables of methods of a mind, and of the goal all others hang from
constexpr u32 ROOT_GOAL_METHODS = ra(0x800C4B9Cu);

// The points an order is carried out with. A way out of the state needs as many to take its place.
const s32 VOTE_AT_START = 75;
const s32 VOTE_LEAST = 25;                  // an order never asks for less than this

// Everything a mind watches: the game clears these links by itself when the thing they name is gone.
const Field<u32> k_watched[] = {
    mind::friend_unit, mind::crate, mind::enemy, mind::item, mind::attacker,
    mind::vehicle, mind::other_crate, mind::thing_244, mind::thing_248,
};

u32 goal_method(CPU* c, u32 of_goal, u32 number, u32 a1 = 0) {
    return method(c, of_goal, goal::ROUTINES, number, a1);
}

bool driven_by_mind(u32 buddy) { return unit::control(buddy) == unit::BY_COMPUTER; }

// ------------------------------------------------------------------ what it has in mind
// GAME 800CD380 and its eight copies, one for each link: puts a thing in the mind and tells the game to clear the link
// should the thing go (ENG 80074B30; 80074B50 takes the old one off).
void watch(CPU* c, u32 of_mind, Field<u32> link, u32 what) {
    const u32 before = link(of_mind);
    if (before) call(c, routine::UNWATCH, of_mind, before);
    if (what) call(c, routine::WATCH, of_mind, what);
    link.set(of_mind, what);
}

// GAME 800CD25C: a thing it watched is gone.
void forget_thing(u32 of_mind, u32 gone) {
    if (mind::unit(of_mind) == gone) mind::unit.set(of_mind, 0);
    for (const Field<u32> link : k_watched)
        if (link(of_mind) == gone) link.set(of_mind, 0);
}

// GAME 800CDB50
void set_point(u32 of_mind, u32 at) {
    const u32 point = of_mind + mind::POINT;
    position::first_half.set(point, position::first_half(at));
    position::second_half.set(point, position::second_half(at));
}

// GAME 800CD96C: it was hurt. Pain within a second of the last adds up, later it starts anew.
void feel_pain(u32 of_mind, u32 how_much) {
    const u32 A_SECOND = 1000;
    const bool still_hurts = now() - mind::hurt_at(of_mind) < A_SECOND;
    mind::pain.set(of_mind, still_hurts ? mind::pain(of_mind) + how_much : how_much);
}

// ------------------------------------------------------------------ the way it walks
// GAME 800CD80C
void path_clear(u32 of_mind) { mind::path_top.set(of_mind, -1); }

u32 path_place(u32 of_mind, s32 i) { return of_mind + mind::PATH + position::SIZE * (u32)i; }

// GAME 800CD72C: the place it walks to now
u32 path_next(u32 of_mind) {
    const s32 top = mind::path_top(of_mind);
    return top < 0 ? NO_STEP : path_place(of_mind, top);
}

// GAME 800CD758: takes that place off the path and copies it to `to`
void path_take(u32 of_mind, u32 to) {
    const s32 top = mind::path_top(of_mind);
    const u32 from = path_next(of_mind);
    const u32 first_half = position::first_half(from);
    const u32 second_half = position::second_half(from);
    position::first_half.set(to, first_half);
    position::second_half.set(to, second_half);
    if (top >= 0) mind::path_top.set(of_mind, top - 1);
}

// GAME 800CD7C8: a place to go through before the others; false when the path is full
bool path_add(u32 of_mind, u32 at) {
    const s32 top = mind::path_top(of_mind) + 1;
    if (top >= (s32)mind::PATH_PLACES) return false;
    mind::path_top.set(of_mind, top);
    const u32 to = path_place(of_mind, top);
    position::first_half.set(to, position::first_half(at));
    position::second_half.set(to, position::second_half(at));
    return true;
}

// GAME 800CD818
bool path_goes_through(u32 of_mind, u32 at) {
    for (s32 i = 0; i <= mind::path_top(of_mind); i++) {
        const u32 step = path_place(of_mind, i);
        if (position::first_half(step) == position::first_half(at) && position::second_half(step) == position::second_half(at)) return true;
    }
    return false;
}

// ------------------------------------------------------------------ its unit and its weapon
// GAME 800CD600: lets go of every button and stick of its unit's pad
void release_pad(u32 of_mind) {
    const u32 buddy = mind::unit(of_mind);
    if (!driven_by_mind(buddy)) return;
    unit::buttons_held.set(buddy, 0);
    unit::walk_x.set(buddy, 0);
    unit::walk_z.set(buddy, 0);
    unit::pad_x.set(buddy, 0);
    unit::pad_z.set(buddy, 0);
    unit::byte_598.set(buddy, 0);
    unit::byte_599.set(buddy, 0);
}

// GAME 800CD66C: from how far it attacks
u32 reach(u32 of_mind) {
    const u32 BARE_HANDS = 272;
    const u32 buddy = mind::unit(of_mind);
    const u32 its_vehicle = unit::vehicle(buddy);
    u32 used = its_vehicle ? vehicle::weapon(its_vehicle) : 0;
    if (!used) used = unit::in_hand(buddy);
    if (!used) return BARE_HANDS;
    const u32 kind = weapon::type(used);
    if (weapon_type::reach(kind)) return weapon_type::reach(kind);
    const u32 of_shot = shot_type::computer_range(weapon_type::shot(kind));
    return of_shot ? of_shot : BARE_HANDS;
}

// GAME 800CD6E4: how wide its shots burst
u32 blast_radius(u32 of_mind) {
    const u32 held = unit::in_hand(mind::unit(of_mind));
    return held ? shot_type::reach(weapon_type::shot(weapon::type(held))) : 0;
}

// GAME 800CDBBC
u32 weapon_word_184(u32 of_mind) {
    const u32 held = unit::in_hand(mind::unit(of_mind));
    return held ? weapon::word_184(held) : 0;
}

// ------------------------------------------------------------------ its goals
// GAME 800CD878
void clear_goals(CPU* c, u32 of_mind, u32 how) { goal_method(c, mind::root_goal(of_mind), goal::CLEAR, how); }

// GAME 800CD5DC: the goal it is at, 0 none
u32 first_goal(u32 of_mind) { return goal::child(mind::root_goal(of_mind)); }

// GAME 800CD4A0
bool has_goals(u32 of_mind) { return first_goal(of_mind) != 0; }

// GAME 800CD1CC (GAME 800D0774): a goal of its that is over, 0 none
u32 finished_goal(CPU* c, u32 of_mind) { return call(c, routine::FINISHED_GOAL, mind::root_goal(of_mind)); }

// GAME 800CD578 (GAME 800D06EC): the goal to carry on with, the deepest one
u32 working_goal(CPU* c, u32 of_mind) { return call(c, routine::WORKING_GOAL, mind::root_goal(of_mind)); }

// GAME 800CD1F0: carries on with its goals; true when they have more to do. ENG 8005460C: how deep they go. Past 16,
// something makes goals without end, and they are given up.
bool run_goals(CPU* c, u32 of_mind) {
    const s32 TOO_DEEP = 16;
    const u32 working = working_goal(c, of_mind);
    if (!working) return false;
    const u32 FROM = 0;
    if ((s32)call(c, routine::GOAL_DEPTH, mind::root_goal(of_mind), FROM) >= TOO_DEEP) return false;
    return goal_method(c, working, goal::RUN) != 0;
}

// GAME 800CD59C: every goal is let go (ENG 800544B0)
void drop_goals(CPU* c, u32 of_mind) {
    path_clear(of_mind);
    call(c, routine::LET_GO_GOALS, mind::root_goal(of_mind));
    mind::word_180.set(of_mind, 1);
    unit::word_860.set(mind::unit(of_mind), 0);
}

// GAME 800CD4B4 (GAME 800CF2DC): makes an order into a goal, in the place of those it has
u32 make_goal(CPU* c, u32 of_mind, u32 order) {
    clear_goals(c, of_mind, 0);
    return call(c, routine::MAKE_GOAL, mind::root_goal(of_mind), order);
}

// GAME 800CD50C (GAME 800CEFB0): the same for an order about something
u32 make_goal_about(CPU* c, u32 of_mind, u32 order, u32 about) {
    clear_goals(c, of_mind, 0);
    return call(c, routine::MAKE_GOAL_ABOUT, mind::root_goal(of_mind), order, about);
}

// ------------------------------------------------------------------ orders and states
const u32 NO_ORDER = 0xFFFF;                // in the table of states: the state changes, the order stays

// GAME 800CCED8: gives up the order it has, and lets go of the pad if it is told to
void drop_order(CPU* c, u32 of_mind, bool and_pad) {
    mind::order.set(of_mind, 0);
    mind::stuck.set(of_mind, 0);
    if (and_pad) release_pad(of_mind);
    drop_goals(c, of_mind);
    clear_goals(c, of_mind, 0);
    mind::goal.set(of_mind, 0);
}

// What is the same in the next two. A player's unit keeps its pad: there the mind only helps.
void begin_order(CPU* c, u32 of_mind, u32 order, s32 vote) {
    const bool players = unit::control(mind::unit(of_mind)) == unit::BY_PLAYER;
    drop_order(c, of_mind, !players);
    mind::vote.set(of_mind, vote);
    mind::order.set(of_mind, (u16)order);
}

// GAME 800CCDB8: gives it an order, held with `vote` points
void give_order(CPU* c, u32 of_mind, u32 order, s32 vote) {
    if (order == NO_ORDER) return;
    begin_order(c, of_mind, order, vote);
    mind::goal.set(of_mind, make_goal(c, of_mind, order));
}

// GAME 800CCE40: the same for an order about something: "get that crate"
void give_order_about(CPU* c, u32 of_mind, u32 order, u32 about, s32 vote) {
    if (order == NO_ORDER) return;
    begin_order(c, of_mind, order, vote);
    mind::goal.set(of_mind, make_goal_about(c, of_mind, order, about));
}

// GAME 800CCD58: puts it in a state. State 0 is that of one with nothing to do: it has no job in the team, and its
// unit holds its head and hands as it likes.
void enter_state(u32 of_mind, u32 state, s32 vote) {
    const u32 LOOK_OF_A_JOB = 0x00780000;
    mind::vote.set(of_mind, vote);
    mind::state.set(of_mind, (u16)state);
    mind::state_row.set(of_mind, word_at(STATE_TABLES, mind::type(of_mind)) + mind_state::SIZE * state);
    if (state != 0) return;
    const u32 buddy = mind::unit(of_mind);
    if (buddy) unit::state_flags.set(buddy, unit::state_flags(buddy) & ~LOOK_OF_A_JOB);
    mind::attitude_given.set(of_mind, 0);
}

// Whether it stays with the goal it is at although another order won the vote: it is the same order and not done, or
// one that no vote interrupts.
bool keeps_goal(u32 current, u32 new_order) {
    const bool done = (goal::flags(current) & goal::DONE) != 0;
    if (goal::order(current) == new_order && !done) return true;
    return order_row::weight(goal::order_row(current)) == order_row::NOT_INTERRUPTED;
}

// GAME 800CCBE4: puts the ways out of its state to the vote. One wins with more points than the ways before it and at
// least as many as the order it has; then it takes that way. Gives the points of the best way, VOTE_LEAST if none won.
s32 choose(CPU* c, u32 of_mind) {
    s32 best = mind::vote(of_mind) - 1;
    s32 winner = -1;
    for (s32 way = 0; way < (s32)mind_state::ways(mind::state_row(of_mind)); way++) {
        const u32 sense = half_at(mind_state::senses(mind::state_row(of_mind)), (u32)way);
        const s32 points = (s32)sense_vote(c, sense, of_mind, (u32)best);
        if (points <= best) continue;
        best = points;
        if (points >= mind::vote(of_mind)) winner = way;
    }
    if (winner < 0) return VOTE_LEAST;

    const u32 new_order = half_at(mind_state::orders(mind::state_row(of_mind)), (u32)winner);
    const u32 current = first_goal(of_mind);
    if (current && keeps_goal(current, new_order)) return best;
    give_order(c, of_mind, new_order, VOTE_AT_START);
    enter_state(of_mind, half_at(mind_state::next_states(mind::state_row(of_mind)), (u32)winner), VOTE_AT_START);
    return best;
}

// GAME 800CCACC: one thought. It chooses, then carries on with what it is at. When a goal is over and has nothing more
// to say, or nothing goes on any more, its order is dropped and the next thought may take any other.
void think(CPU* c, u32 of_mind) {
    // something else moves it now, and holds its buttons
    const u32 NOT_ITS_OWN_MASTER = unit::SPUN | unit::KNOCKED_OFF | unit::PLANTED;
    const u32 buddy = mind::unit(of_mind);
    if (!buddy) return;
    if (driven_by_mind(buddy) && !(unit::body_flags(buddy) & NOT_ITS_OWN_MASTER)) release_pad(of_mind);

    const s32 best = choose(c, of_mind);
    const u32 finished = finished_goal(c, of_mind);
    if (finished) {
        if (goal::time(finished) >= 0 && goal_method(c, finished, goal::STEP) != 0) return;
        mind::last_order.set(of_mind, goal::order(finished));
        drop_order(c, of_mind, true);
        return;
    }
    if (run_goals(c, of_mind)) return;
    mind::vote.set(of_mind, best < VOTE_LEAST ? VOTE_LEAST : best);
    if (has_goals(of_mind)) drop_order(c, of_mind, true);
}

// ------------------------------------------------------------------ its beginning and its end
// GAME 800CD0E8: as if it had seen nothing yet. The links go in this order: each tells the game, which keeps a list.
void forget_all(CPU* c, u32 of_mind) {
    mind::word_252.set(of_mind, 0);
    mind::word_256.set(of_mind, 0);
    mind::word_216.set(of_mind, 0);
    mind::hurt_at.set(of_mind, 0);
    mind::word_20.set(of_mind, ~0u);
    mind::path_top.set(of_mind, 0);
    mind::attitude_given.set(of_mind, 0);
    watch(c, of_mind, mind::crate, 0);
    watch(c, of_mind, mind::friend_unit, 0);
    watch(c, of_mind, mind::enemy, 0);
    watch(c, of_mind, mind::item, 0);
    watch(c, of_mind, mind::attacker, 0);
    watch(c, of_mind, mind::other_crate, 0);
    watch(c, of_mind, mind::vehicle, 0);
    path_clear(of_mind);
    watch(c, of_mind, mind::thing_244, 0);
    watch(c, of_mind, mind::thing_248, 0);
    set_point(of_mind, NO_POINT);
    mind::time_36.set(of_mind, 0);
    mind::area.set(of_mind, 0);
    mind::word_188.set(of_mind, 0);
    if (mind::link(of_mind) == mind::NOT_LINKED) call(c, routine::WATCHER_JOIN, of_mind);
}

// The goal all others hang from: memory for it (GAME 800CED34), made as any goal (800CEE74), told it is no order's
// (800CEE08).
u32 make_root_goal(CPU* c, u32 of_mind) {
    const u32 NO_ORDERS = 0;
    const u32 root = call(c, routine::GOAL_MEMORY);
    call(c, routine::GOAL_CONSTRUCT, root);
    goal::routines.set(root, ROOT_GOAL_METHODS);
    call(c, routine::GOAL_BEGIN, root, NO_ORDERS, of_mind);
    return root;
}

// GAME 800CD024: gives it a unit, a root goal if it has none, and below that a goal to begin with (0 none)
void attach(CPU* c, u32 of_mind, u32 buddy, u32 first) {
    mind::unit.set(of_mind, buddy);
    if (!mind::root_goal(of_mind)) {
        mind::root_goal.set(of_mind, make_root_goal(c, of_mind));
        mind::word_180.set(of_mind, 1);
    }
    if (first) {
        const u32 root = mind::root_goal(of_mind);
        const u32 before = goal::child(root);
        if (before) {
            goal::parent.set(before, 0);
            goal::newer.set(before, first);
        }
        goal::parent.set(first, root);
        goal::older.set(first, before);
        goal::child.set(root, first);
    }
    forget_all(c, of_mind);
}

// GAME 800CCF24: makes the record of a mind (ENG 80074AB0: the part it shares with all that watch things)
void construct(CPU* c, u32 of_mind) {
    call(c, routine::WATCHER_CONSTRUCT, of_mind);
    mind::routines.set(of_mind, MIND_METHODS);
    for (const Field<u32> link : k_watched) link.set(of_mind, 0);
    mind::unit.set(of_mind, 0);
    mind::hurt_at.set(of_mind, 0);
    mind::word_20.set(of_mind, 0);
    mind::root_goal.set(of_mind, 0);
    mind::word_216.set(of_mind, 0);
    mind::word_252.set(of_mind, 0);
    mind::word_256.set(of_mind, 0);
    mind::word_180.set(of_mind, 0);
}

// GAME 800CCF9C: its unit is gone. ENG 80074D14 takes it off all it watched, 80074AD0 ends the part it shares.
void destroy(CPU* c, u32 of_mind, u32 how) {
    const u32 AND_FREE_IT = 3;
    mind::routines.set(of_mind, MIND_METHODS);
    if (mind::root_goal(of_mind)) {
        drop_goals(c, of_mind);
        const u32 root = mind::root_goal(of_mind);
        if (root) goal_method(c, root, goal::DESTROY, AND_FREE_IT);
    }
    call(c, routine::UNWATCH_ALL, of_mind);
    call(c, routine::WATCHER_DESTROY, of_mind, how);
}

// GAME 800CCA78: a unit's mind begins: the first type of mind, in the state of one with nothing to do
void start(CPU* c, u32 of_mind, u32 buddy) {
    const u32 NO_GOAL = 0;
    const u16 COMMON_TYPE = 1;
    attach(c, of_mind, buddy, NO_GOAL);
    mind::type.set(of_mind, COMMON_TYPE);
    mind::order.set(of_mind, 0);
    mind::word_276.set(of_mind, 0);
    enter_state(of_mind, 0, VOTE_AT_START);
    mind::goal.set(of_mind, 0);
    mind::vote.set(of_mind, VOTE_LEAST);
}

} // namespace

// GAME 800CD910: how much it was hurt of late: the pain halves for every second since. It is written back each time it
// is asked, so the more often it is asked the sooner it is gone.
u32 pain_now(u32 of_mind) {
    const u32 MOST_HALVINGS = 8;
    u32 seconds = (now() - mind::hurt_at(of_mind)) / 1000;
    if (seconds > MOST_HALVINGS) seconds = MOST_HALVINGS;
    if (seconds != 0) mind::pain.set(of_mind, (u32)((s32)mind::pain(of_mind) >> seconds));
    return mind::pain(of_mind);
}

void enemy_forget(CPU* c, u32 of_mind) { watch(c, of_mind, mind::enemy, 0); }

} // namespace ai

// ------------------------------------------------------------------ in the game's place (recomp/ai.inc)
// Each takes the mind from a0 and the rest from a1 to a3, as the game's routine does, and leaves its answer in v0.
using namespace ai;

namespace {
bool answer(CPU* c, u32 with) {
    c->r[2] = with;
    return true;
}
}

bool ai_mind_construct(CPU* c) {
    const u32 of_mind = c->r[4];
    construct(c, of_mind);
    return answer(c, of_mind);
}

// GAME 800CCA4C: the same, for a unit that starts without a finished order
bool ai_mind_construct_fresh(CPU* c) {
    const u32 of_mind = c->r[4];
    construct(c, of_mind);
    mind::last_order.set(of_mind, 0);
    return answer(c, of_mind);
}

bool ai_mind_destroy(CPU* c) {
    const u32 of_mind = c->r[4];
    const u32 how = c->r[5];
    destroy(c, of_mind, how);
    return true;
}

bool ai_mind_start(CPU* c) {
    const u32 of_mind = c->r[4];
    const u32 buddy = c->r[5];
    start(c, of_mind, buddy);
    return true;
}

bool ai_mind_attach(CPU* c) {
    const u32 of_mind = c->r[4];
    const u32 buddy = c->r[5];
    const u32 first = c->r[6];
    attach(c, of_mind, buddy, first);
    return true;
}

bool ai_mind_forget_all(CPU* c) {
    const u32 of_mind = c->r[4];
    forget_all(c, of_mind);
    return true;
}

bool ai_mind_think(CPU* c) {
    const u32 of_mind = c->r[4];
    think(c, of_mind);
    return true;
}

bool ai_mind_choose(CPU* c) {
    const u32 of_mind = c->r[4];
    return answer(c, (u32)choose(c, of_mind));
}

bool ai_mind_enter_state(CPU* c) {
    const u32 of_mind = c->r[4];
    const u32 state = c->r[5];
    const s32 vote = (s32)c->r[6];
    enter_state(of_mind, state, vote);
    return true;
}

bool ai_mind_give_order(CPU* c) {
    const u32 of_mind = c->r[4];
    const u32 order = c->r[5] & 0xFFFF;
    const s32 vote = (s32)c->r[6];
    give_order(c, of_mind, order, vote);
    return true;
}

bool ai_mind_give_order_about(CPU* c) {
    const u32 of_mind = c->r[4];
    const u32 order = c->r[5] & 0xFFFF;
    const u32 about = c->r[6];
    const s32 vote = (s32)c->r[7];
    give_order_about(c, of_mind, order, about, vote);
    return true;
}

bool ai_mind_drop_order(CPU* c) {
    const u32 of_mind = c->r[4];
    const bool and_pad = c->r[5] != 0;
    drop_order(c, of_mind, and_pad);
    return true;
}

bool ai_mind_forget_thing(CPU* c) {
    const u32 of_mind = c->r[4];
    const u32 gone = c->r[5];
    forget_thing(of_mind, gone);
    return true;
}

// `link`: which of the mind's links, by where it is in the record
bool ai_mind_watch(CPU* c, u32 link) {
    const u32 of_mind = c->r[4];
    const u32 what = c->r[5];
    watch(c, of_mind, Field<u32>{link}, what);
    return true;
}

bool ai_mind_set_point(CPU* c) {
    const u32 of_mind = c->r[4];
    const u32 at = c->r[5];
    set_point(of_mind, at);
    return true;
}

bool ai_mind_feel_pain(CPU* c) {
    const u32 of_mind = c->r[4];
    const u32 how_much = c->r[5];
    feel_pain(of_mind, how_much);
    return true;
}

bool ai_mind_pain_now(CPU* c) {
    const u32 of_mind = c->r[4];
    return answer(c, pain_now(of_mind));
}

bool ai_mind_release_pad(CPU* c) {
    const u32 of_mind = c->r[4];
    release_pad(of_mind);
    return true;
}

bool ai_mind_reach(CPU* c) {
    const u32 of_mind = c->r[4];
    return answer(c, reach(of_mind));
}

bool ai_mind_blast_radius(CPU* c) {
    const u32 of_mind = c->r[4];
    return answer(c, blast_radius(of_mind));
}

bool ai_mind_weapon_word_184(CPU* c) {
    const u32 of_mind = c->r[4];
    return answer(c, weapon_word_184(of_mind));
}

bool ai_mind_path_clear(CPU* c) {
    const u32 of_mind = c->r[4];
    path_clear(of_mind);
    return true;
}

bool ai_mind_path_next(CPU* c) {
    const u32 of_mind = c->r[4];
    return answer(c, path_next(of_mind));
}

// The game's routines that give back a place take where to write it first
bool ai_mind_path_take(CPU* c) {
    const u32 to = c->r[4];
    const u32 of_mind = c->r[5];
    path_take(of_mind, to);
    return answer(c, to);
}

bool ai_mind_path_add(CPU* c) {
    const u32 of_mind = c->r[4];
    const u32 at = c->r[5];
    return answer(c, path_add(of_mind, at));
}

bool ai_mind_path_goes_through(CPU* c) {
    const u32 of_mind = c->r[4];
    const u32 at = c->r[5];
    return answer(c, path_goes_through(of_mind, at));
}
