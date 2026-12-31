// ai_mind.cpp - a mind: what it remembers, the order it carries out, and the moment it chooses another (ai.h).
//
// ai::think is what the game calls for every unit, step after step. The rest are the small routines the orders use to
// look into the mind and to change it.
#include "ai.h"
#include <limits>

namespace ai {
namespace {

constexpr u32 STATE_TABLES = ra(0x80119968u);   // for each type of mind, -> its states
constexpr u32 NO_STEP = ra(0x8010E66Cu);        // the place that means "no next step"

// The points an order is carried out with. A way out of the state needs as many to take its place.
const s32 VOTE_AT_START = 75;
const s32 VOTE_LEAST = 25;                  // an order never asks for less than this

// Everything a mind watches: the game clears these links by itself when the thing they name is gone.
const Field<u32> k_watched[] = {
    mind::friend_unit, mind::crate, mind::enemy, mind::item, mind::attacker,
    mind::vehicle, mind::other_crate, mind::thing_244, mind::thing_248,
};

bool driven_by_mind(u32 buddy) { return unit::control(buddy) == unit::BY_COMPUTER; }

// ------------------------------------------------------------------ what it has in mind
// GAME 800CD25C: a thing it watched is gone.
void forget_thing(u32 of_mind, u32 gone) {
    if (mind::unit(of_mind) == gone) mind::unit.set(of_mind, 0);
    for (const Field<u32> link : k_watched)
        if (link(of_mind) == gone) link.set(of_mind, 0);
}

// ------------------------------------------------------------------ its goals
// GAME 800CD878: all of them are over, and not because they were done
void finish_goals(CPU* c, u32 of_mind) { goal_over(c, mind::root_goal(of_mind), false); }

// GAME 800CD5DC: the goal it is at, 0 none
u32 first_goal(u32 of_mind) { return goal::child(mind::root_goal(of_mind)); }

// GAME 800CD4A0
bool has_goals(u32 of_mind) { return first_goal(of_mind) != 0; }

// GAME 800CD1F0 (with GAME 800CD578): starts the next of its goals; false when there is none or it can't be. Past 16
// deep something makes goals without end, and they are given up.
bool start_next_goal(CPU* c, u32 of_mind) {
    const s32 TOO_DEEP = 16;
    const u32 next = goal_to_start(mind::root_goal(of_mind));
    if (!next) return false;
    if (goals_depth(mind::root_goal(of_mind)) >= TOO_DEEP) return false;
    return goal_start(c, next);
}

// GAME 800CD59C: every goal is let go
void drop_goals(u32 of_mind) {
    path_clear(of_mind);
    goals_let_go(mind::root_goal(of_mind));
    mind::word_180.set(of_mind, 1);
    ground_end::shape.set(mind::unit(of_mind) + unit::FOLLOWS, 0);
}

// GAME 800CD4B4: makes an order into a goal, in the place of those it has
u32 make_goal(CPU* c, u32 of_mind, u32 order) {
    finish_goals(c, of_mind);
    return goal_make(c, mind::root_goal(of_mind), order);
}

// GAME 800CD50C: the same for an order about something
u32 make_goal_about(CPU* c, u32 of_mind, u32 order, u32 about) {
    finish_goals(c, of_mind);
    return goal_make_about(mind::root_goal(of_mind), order, about);
}

// ------------------------------------------------------------------ orders and states
const u32 NO_ORDER = 0xFFFF;                // in the table of states: the state changes, the order stays

} // namespace

// GAME 800CCED8: gives up the order it has, and lets go of the pad if it is told to
void drop_order(CPU* c, u32 of_mind, bool and_pad) {
    mind::order.set(of_mind, 0);
    mind::stuck.set(of_mind, 0);
    if (and_pad) release_pad(of_mind);
    drop_goals(of_mind);
    finish_goals(c, of_mind);
    mind::goal.set(of_mind, 0);
}

namespace {

// What is the same in the next two. A player's unit keeps its pad: there the mind only helps.
void begin_order(CPU* c, u32 of_mind, u32 order, s32 vote) {
    const bool players = unit::control(mind::unit(of_mind)) == unit::BY_PLAYER;
    drop_order(c, of_mind, !players);
    mind::vote.set(of_mind, vote);
    mind::order.set(of_mind, (u16)order);
}

} // namespace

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

namespace {

// Whether it stays with the goal it is at although another order won the vote: it is the same order and not done, or
// one that no vote interrupts.
bool keeps_goal(u32 current, u32 new_order) {
    const bool done = (goal::flags(current) & goal::DONE) != 0;
    if (goal::order(current) == new_order && !done) return true;
    return order_row::weight(goal::order_row(current)) == order_row::NOT_INTERRUPTED;
}

// The ways that are open in every state, for who has land mines (ai_mines.h); it stays in the state it is in. Who has none gets no points
struct WayOfAnyState { u16 sense, order; };
constexpr WayOfAnyState MINE_WAYS[] = {{854, 679}, {855, 680}, {856, 681}};

// Whether one of them has more points than all the ways of its state
const WayOfAnyState* mine_way(CPU* c, u32 of_mind, s32& best) {
    const WayOfAnyState* found = nullptr;
    for (const WayOfAnyState& way : MINE_WAYS) {
        const s32 points = (s32)sense_vote(c, way.sense, of_mind, (u32)best, TooNear::IGNORED);
        if (points <= best) continue;
        best = points;
        if (points >= mind::vote(of_mind)) found = &way;
    }
    return found;
}

// GAME 800CCBE4: puts the ways out of its state to the vote. One wins with more points than the ways before it and at
// least as many as the order it has; then it takes that way. Gives the points of the best way, VOTE_LEAST if none won.
s32 choose(CPU* c, u32 of_mind) {
    s32 best = mind::vote(of_mind) - 1;
    s32 winner = -1;
    for (s32 way = 0; way < (s32)mind_state::ways(mind::state_row(of_mind)); way++) {
        const u32 sense = half_at(mind_state::senses(mind::state_row(of_mind)), (u32)way);
        const TooNear too_near = winner == 0 ? TooNear::ASKED : TooNear::IGNORED;
        const s32 points = (s32)sense_vote(c, sense, of_mind, (u32)best, too_near);
        if (points <= best) continue;
        best = points;
        if (points >= mind::vote(of_mind)) winner = way;
    }
    const WayOfAnyState* with_mines = mine_way(c, of_mind, best);
    if (winner < 0 && !with_mines) return VOTE_LEAST;

    const u32 new_order = with_mines ? with_mines->order : half_at(mind_state::orders(mind::state_row(of_mind)), (u32)winner);
    const u32 current = first_goal(of_mind);
    if (current && keeps_goal(current, new_order)) return best;
    give_order(c, of_mind, new_order, VOTE_AT_START);
    const u32 next_state = with_mines ? mind::state(of_mind) : half_at(mind_state::next_states(mind::state_row(of_mind)), (u32)winner);
    enter_state(of_mind, next_state, VOTE_AT_START);
    return best;
}

} // namespace

// GAME 800CCACC: one thought. It chooses, then carries on with what it is at: a bit more of the goal that acts now (GAME
// 800CD1CC finds it), or the start of the next. When neither works out its order is dropped, and the next thought may
// take any other.
void think(CPU* c, u32 of_mind) {
    // something else moves it now, and holds its buttons
    const u32 NOT_ITS_OWN_MASTER = unit::SPUN | unit::KNOCKED_OFF | unit::PLANTED;
    const u32 buddy = mind::unit(of_mind);
    if (!buddy) return;
    if (driven_by_mind(buddy) && !(unit::body_flags(buddy) & NOT_ITS_OWN_MASTER)) release_pad(of_mind);

    const s32 best = choose(c, of_mind);
    const u32 acting = goal_acting(mind::root_goal(of_mind));
    if (acting) {
        if (goal::time(acting) >= 0 && goal_step(c, acting)) return;
        mind::last_order.set(of_mind, goal::order(acting));
        drop_order(c, of_mind, true);
        return;
    }
    if (start_next_goal(c, of_mind)) return;
    mind::vote.set(of_mind, best < VOTE_LEAST ? VOTE_LEAST : best);
    if (has_goals(of_mind)) drop_order(c, of_mind, true);
}

// ------------------------------------------------------------------ its beginning and its end
namespace {

// GAME 800CD0E8: as if it had seen nothing yet. The links go in this order: each tells the game, which keeps a list.
void forget_all(u32 of_mind) {
    mind::word_252.set(of_mind, 0);
    mind::word_256.set(of_mind, 0);
    mind::word_216.set(of_mind, 0);
    mind::hurt_at.set(of_mind, 0);
    mind::pad_square.set(of_mind, ~0u);
    mind::path_top.set(of_mind, 0);
    mind::attitude_given.set(of_mind, 0);
    watch(of_mind, mind::crate, 0);
    watch(of_mind, mind::friend_unit, 0);
    watch(of_mind, mind::enemy, 0);
    watch(of_mind, mind::item, 0);
    watch(of_mind, mind::attacker, 0);
    watch(of_mind, mind::other_crate, 0);
    watch(of_mind, mind::vehicle, 0);
    path_clear(of_mind);
    watch(of_mind, mind::thing_244, 0);
    watch(of_mind, mind::thing_248, 0);
    forget_point(of_mind);
    mind::time_36.set(of_mind, 0);
    mind::area.set(of_mind, 0);
    mind::zone.set(of_mind, 0);
    if (mind::link(of_mind) == mind::NOT_LINKED) lists::join_anew(of_mind);
}

// The goal all others hang from: made as any goal, but it is no order's
u32 make_root_goal(u32 of_mind) {
    const u32 NO_ORDERS = 0;
    const u32 root = goal_make_of(goal_take_memory(), ROOT);
    goal_begin(root, NO_ORDERS, of_mind);
    return root;
}

// GAME 800CD024: gives it a unit, a root goal if it has none, and below that a goal to begin with (0 none)
void attach(u32 of_mind, u32 buddy, u32 first) {
    mind::unit.set(of_mind, buddy);
    if (!mind::root_goal(of_mind)) {
        mind::root_goal.set(of_mind, make_root_goal(of_mind));
        mind::word_180.set(of_mind, 1);
    }
    if (first) goal_put_under(mind::root_goal(of_mind), first);
    forget_all(of_mind);
}

// GAME 800CCF24: makes the record of a mind, but for the last order it had. -> the same
u32 make_record(u32 of_mind) {
    lists::make_bare(of_mind);
    mind::routines.set(of_mind, MIND.mark);
    for (const Field<u32> link : k_watched) link.set(of_mind, 0);
    mind::unit.set(of_mind, 0);
    mind::hurt_at.set(of_mind, 0);
    mind::pad_square.set(of_mind, 0);
    mind::root_goal.set(of_mind, 0);
    mind::word_216.set(of_mind, 0);
    mind::word_252.set(of_mind, 0);
    mind::word_256.set(of_mind, 0);
    mind::word_180.set(of_mind, 0);
    return of_mind;
}

} // namespace

// GAME 800CCA4C
u32 mind_make(u32 of_mind) {
    make_record(of_mind);
    mind::last_order.set(of_mind, 0);
    return of_mind;
}

// GAME 800CCF9C
void mind_end(CPU* c, u32 of_mind) {
    mind::routines.set(of_mind, MIND.mark);
    if (mind::root_goal(of_mind)) {
        drop_goals(of_mind);
        const u32 root = mind::root_goal(of_mind);
        if (root) goal_destroy(root, true);
    }
    lists::leave(c, of_mind);
    lists::end_bare(of_mind);
}

namespace {
struct Mind final : Observer {
    using Observer::Observer;
    void end(CPU* c, u32 one, bool) const override { mind_end(c, one); }
    void forget(CPU*, u32 one, u32 gone) const override { forget_thing(one, gone); }
};
} // namespace
const Observer& MIND = Mind{ra(0x800C46CCu)};

// GAME 800CCA78: it is of the first type of mind, in the state of one with nothing to do
void mind_start(u32 of_mind, u32 buddy) {
    const u32 NO_GOAL = 0;
    const u16 COMMON_TYPE = 1;
    attach(of_mind, buddy, NO_GOAL);
    mind::type.set(of_mind, COMMON_TYPE);
    mind::order.set(of_mind, 0);
    mind::word_276.set(of_mind, 0);
    enter_state(of_mind, 0, VOTE_AT_START);
    mind::goal.set(of_mind, 0);
    mind::vote.set(of_mind, VOTE_LEAST);
}

// ------------------------------------------------------------------ its weapon
// GAME 800CD6E4: how wide its shots burst
u32 blast_radius(u32 of_mind) {
    const u32 held = unit::in_hand(mind::unit(of_mind));
    return held ? shot_type::reach(weapon_type::shot(weapon::type(held))) : 0;
}

// GAME 800CDBBC
u32 weapon_word_184(u32 of_mind) {
    const u32 held = unit::in_hand(mind::unit(of_mind));
    return held ? weapon::muzzle_out(held) : 0;
}

// GAME 800CD66C: from how far it attacks
u32 attack_reach(u32 of_mind) {
    const u32 BARE_HANDS = 272;
    const u32 buddy = mind::unit(of_mind);
    const u32 its_vehicle = unit::vehicle(buddy);
    u32 used = its_vehicle ? vehicle::weapon(its_vehicle) : 0;
    if (!used) used = unit::in_hand(buddy);
    if (!used) return BARE_HANDS;
    const u32 kind = weapon::type(used);
    if (weapon_type::reach(kind)) return weapon_type::reach(kind);
    const u32 of_shot = shot_type::seek_distance(weapon_type::shot(kind));
    return of_shot ? of_shot : BARE_HANDS;
}

// ------------------------------------------------------------------ the way it walks
namespace {
u32 path_place(u32 of_mind, s32 i) { return of_mind + mind::PATH + position::SIZE * (u32)i; }
}

// GAME 800CD72C: the place it walks to now
u32 path_next(u32 of_mind) {
    const s32 top = mind::path_top(of_mind);
    return top < 0 ? NO_STEP : path_place(of_mind, top);
}

// GAME 800CD80C
void path_clear(u32 of_mind) { mind::path_top.set(of_mind, -1); }

// GAME 800CD758: takes that place off the path and copies it to `to`
u32 path_take(u32 of_mind, u32 to) {
    const u32 from = path_next(of_mind);
    const u32 first_half = position::first_half(from);
    const u32 second_half = position::second_half(from);
    position::first_half.set(to, first_half);
    position::second_half.set(to, second_half);
    path_drop(of_mind);
    return to;
}

void path_drop(u32 of_mind) {
    const s32 top = mind::path_top(of_mind);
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

// GAME 800CD600: lets go of every button and stick of its unit's pad
void release_pad(u32 of_mind) {
    const u32 buddy = mind::unit(of_mind);
    if (!driven_by_mind(buddy)) return;
    unit::buttons_held.set(buddy, 0);
    unit::walk_x.set(buddy, 0);
    unit::walk_z.set(buddy, 0);
    unit::pad_x.set(buddy, 0);
    unit::pad_z.set(buddy, 0);
    unit::rumble.set(buddy, 0);
    unit::rumble_steps.set(buddy, 0);
}

// ------------------------------------------------------------------ what it feels and what it has in mind
// GAME 800CD96C: pain within a second of the last adds up, later it starts anew
void feel_pain(u32 of_mind, u32 how_much) {
    const u32 A_SECOND = 1000;
    const bool still_hurts = now() - mind::hurt_at(of_mind) < A_SECOND;
    mind::pain.set(of_mind, still_hurts ? mind::pain(of_mind) + how_much : how_much);
}

// GAME 800CD910: how much it was hurt of late: the pain halves for every second since. It is written back each time it
// is asked, so the more often it is asked the sooner it is gone.
u32 pain_now(u32 of_mind) {
    const u32 MOST_HALVINGS = 8;
    u32 seconds = (now() - mind::hurt_at(of_mind)) / 1000;
    if (seconds > MOST_HALVINGS) seconds = MOST_HALVINGS;
    if (seconds != 0) mind::pain.set(of_mind, (u32)((s32)mind::pain(of_mind) >> seconds));
    return mind::pain(of_mind);
}

// GAME 800CDB50
void set_point(u32 of_mind, u32 at) { copy_place(of_mind + mind::POINT, at); }

// A mind without a place in it has one at a height, down, that no place has
constexpr s16 HEIGHT_OF_NO_POINT = std::numeric_limits<s16>::max();

void forget_point(u32 of_mind) {
    const u32 point = of_mind + mind::POINT;
    position::x.set(point, 0);
    position::y.set(point, HEIGHT_OF_NO_POINT);
    position::z.set(point, 0);
    position::half_6.set(point, 0);
}

bool has_point(u32 of_mind) { return position::y(of_mind + mind::POINT) != HEIGHT_OF_NO_POINT; }

// GAME 800CD380 and its eight copies, one for each link: puts a thing in the mind and tells the game to clear the link
// should the thing go.
void watch(u32 of_mind, Field<u32> link, u32 what) {
    const u32 before = link(of_mind);
    if (before) lists::watch_once_less(of_mind, before);
    if (what) lists::start_to_watch(of_mind, what);
    link.set(of_mind, what);
}

void watch_crate(u32 of_mind, u32 what) { watch(of_mind, mind::crate, what); }

void watch_item(u32 of_mind, u32 what) { watch(of_mind, mind::item, what); }

void enemy_forget(u32 of_mind) { watch(of_mind, mind::enemy, 0); }

// Only a unit and a vehicle can hide
bool enemy_in_sight(CPU* c, u32 of_mind) {
    const u32 enemy = mind::enemy(of_mind);
    if (!enemy) return false;
    const u32 kind = kind_of(c, enemy);
    if (kind != KIND_UNIT && kind != KIND_VEHICLE) return true;
    if (!type_of_armed(enemy).hidden_from(enemy, mind::unit(of_mind), false)) return true;
    enemy_forget(of_mind);
    return false;
}

void walk_past(u32 of_mind, u32 what) { watch(of_mind, mind::other_crate, what); }

} // namespace ai

// ------------------------------------------------------------------ as the game called them, with their arguments in the registers (game/tests)
using namespace ai;

u32 ai_mind_construct_fresh(CPU* c) { return mind_make(c->r[4]); }                                            // GAME 800CCA4C
void ai_mind_start(CPU* c) { mind_start(c->r[4], c->r[5]); }                                                  // GAME 800CCA78
void ai_mind_think(CPU* c) { think(c, c->r[4]); }                                                             // GAME 800CCACC
u32 ai_mind_choose(CPU* c) { return (u32)choose(c, c->r[4]); }                                                // GAME 800CCBE4
void ai_mind_enter_state(CPU* c) { enter_state(c->r[4], c->r[5], (s32)c->r[6]); }                             // GAME 800CCD58
void ai_mind_give_order(CPU* c) { give_order(c, c->r[4], (u16)c->r[5], (s32)c->r[6]); }                       // GAME 800CCDB8
void ai_mind_give_order_about(CPU* c) { give_order_about(c, c->r[4], (u16)c->r[5], c->r[6], (s32)c->r[7]); }  // GAME 800CCE40
void ai_mind_drop_order(CPU* c) { drop_order(c, c->r[4], c->r[5] != 0); }                                     // GAME 800CCED8
u32 ai_mind_construct(CPU* c) { return make_record(c->r[4]); }                                                // GAME 800CCF24
void ai_mind_destroy(CPU* c) { mind_end(c, c->r[4]); }                                                        // GAME 800CCF9C
void ai_mind_attach(CPU* c) { attach(c->r[4], c->r[5], c->r[6]); }                                            // GAME 800CD024
void ai_mind_forget_all(CPU* c) { forget_all(c->r[4]); }                                                      // GAME 800CD0E8
void ai_mind_forget_thing(CPU* c) { forget_thing(c->r[4], c->r[5]); }                                         // GAME 800CD25C
void ai_mind_release_pad(CPU* c) { release_pad(c->r[4]); }                                                    // GAME 800CD600
u32 ai_mind_reach(CPU* c) { return attack_reach(c->r[4]); }                                                   // GAME 800CD66C
u32 ai_mind_blast_radius(CPU* c) { return blast_radius(c->r[4]); }                                            // GAME 800CD6E4
u32 ai_mind_path_next(CPU* c) { return path_next(c->r[4]); }                                                  // GAME 800CD72C
u32 ai_mind_path_take(CPU* c) { return path_take(c->r[5], c->r[4]); }                                         // GAME 800CD758
u32 ai_mind_path_add(CPU* c) { return path_add(c->r[4], c->r[5]); }                                           // GAME 800CD7C8
void ai_mind_path_clear(CPU* c) { path_clear(c->r[4]); }                                                      // GAME 800CD80C
u32 ai_mind_path_goes_through(CPU* c) { return path_goes_through(c->r[4], c->r[5]); }                         // GAME 800CD818
u32 ai_mind_pain_now(CPU* c) { return pain_now(c->r[4]); }                                                    // GAME 800CD910
void ai_mind_feel_pain(CPU* c) { feel_pain(c->r[4], c->r[5]); }                                               // GAME 800CD96C
void ai_mind_set_point(CPU* c) { set_point(c->r[4], c->r[5]); }                                               // GAME 800CDB50
u32 ai_mind_weapon_word_184(CPU* c) { return weapon_word_184(c->r[4]); }                                      // GAME 800CDBBC
// 800CD380 and its eight copies; `link`: which of the mind's links, by where it is in the record
void ai_mind_watch(CPU* c, u32 link) { watch(c->r[4], Field<u32>{link}, c->r[5]); }
