// ai.h - how the computer's Buddies decide what to do, as the port's own code (the rewrite, family OURS_AI).
//
// Every unit has a mind (a record inside the unit's own). A mind is always in a state ("on guard", "looking for a
// crate"...), and a state is a list of ways out of it. Each way has three numbers: a sense, which asks one question
// about the world and answers with points ("the enemy is near": 80), an order, and the state that follows. Many times
// a second the mind puts all the ways to the vote (ai_senses.cpp) and, when one has enough points, it changes state and
// gives itself that way's order (ai_mind.cpp). An order becomes a goal, and a goal may make smaller goals of its own.
//
// A goal hangs from the one that made it, beside its brothers, so what a mind is at is a tree. The mind goes down it:
// it starts the first goal that nothing was done for yet, which makes smaller ones, until one of them does something by
// itself; that one is asked for a bit more of it at every thought, and when it is done the next begins (ai_goals.cpp).
//
// The states, the senses and the orders are tables on the disc (ATTITUDE, PERCEPT and ACTION). Everything lives in the
// game's memory in the game's own layout, so each routine here can stand in for the game's while others are still its.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/lists.h"
#include "game/recompiled/game_call.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "game/battle/memory/stack_room.h"
#include "ai_routines.h"
#include "minds.h"

namespace ai {

// ------------------------------------------------------------------ the game's data
constexpr u32 CLOCK = ra(0x800BDF9Cu);          // the battle's clock, in thousandths of a second

constexpr u32 STEERED_WEAPON = ra(0x8011A68Cu); // -> the weapon whose shots their gunner steers, 0 none in this battle

inline u32 now() { return mem_read32(CLOCK); }
// a routine's argument after its first four, which are in registers
inline u32 argument_on_stack(CPU* c, u32 number) { return mem_read32(c->r[29] + 4 * number); }
inline u32 half_at(u32 table, u32 i) { return mem_read16(table + 2 * i); }
inline u32 word_at(u32 table, u32 i) { return mem_read32(table + 4 * i); }

// goes through a team's members, in the order of its list, for as long as visit(unit) says true
template <class Visit> void each_member(u32 of_team, Visit visit) {
    const u32 in_use = team::members.at(of_team);
    for (u32 i = game_list::first(in_use); i != game_list::END; i = game_list::next(in_use, i))
        if (!visit(team::units(of_team, i))) return;
}

// ------------------------------------------------------------------ calling the game's routines (game_call.h)
// Calls a method of an object, whose table of them it names at `methods_at`
inline u32 method(CPU* c, u32 object, u32 methods_at, u32 number, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0) {
    return call_method(c, mem_read32(object + methods_at), number, object, a1, a2, a3);
}

// What a thing answers through its own table: a ThingKind, and a thing::Sort
inline u32 kind_of(CPU* c, u32 what) { return method(c, what, thing::routines.offset, thing::KIND); }
inline u32 sort_of(CPU* c, u32 what) { return method(c, what, thing::routines.offset, thing::SORT); }

// Routines of the game's that more than one of the files asks
inline u32 what_it_carries(CPU* c, u32 buddy) { return call_game(c, ra(0x800546F8u), buddy); }                    // 0 nothing
inline void take_target(CPU* c, u32 buddy, u32 what) { call_game(c, ra(0x800592ECu), buddy, what); }              // aims at it from now on
inline bool stands_at_square(CPU* c, u32 buddy, u32 square) { return call_game(c, ra(0x8005A31Cu), buddy, square) != 0; }   // of its pad, in front of it
inline bool touches(CPU* c, u32 buddy, u32 what) { return call_game(c, ra(0x800760A4u), buddy, what) != 0; }      // stands so near that they touch
inline u32 half_width(CPU* c, u32 what) { return call_game(c, ra(0x80080F24u), what + thing::BODY, 0) & 0xFFFF; }          // how far it reaches from its middle
inline bool on_the_map(CPU* c, u32 place) { return call_game(c, ra(0x800ABCBCu), place) != 0; }
inline u32 scenery_left(CPU* c, u32 mark) { return call_game(c, ra(0x80093158u), mark); }                         // how much with that mark still stands

using ::StackRoom;

// Whether a mind that asks if it can hit its enemy (can_hit, ai_aim.cpp) also hears that the enemy is too near for its
// weapon. The game means to look at that for every unit on foot, but looks at a register that has something else in it:
// it does so only in a vote, for as long as the first way out is the best. Kept as it is.
enum class TooNear { ASKED, IGNORED };

// ------------------------------------------------------------------ what the files of the family give one another
// ai_senses.cpp
u32 sense_ask(CPU* c, u32 sense, u32 of_mind, TooNear too_near);        // the points of a sense's answer
u32 sense_vote(CPU* c, u32 sense_number, u32 of_mind, u32 to_beat, TooNear too_near);   // ... 0 at once if not more than to_beat
u32 sense_most(CPU* c, u32 sense);                                      // the most points it can ever give
u32 points_for(u32 sense, u32 answer);                                  // what a number is worth on a sense's line
u32 distance_squared(u32 from, u32 to);                                 // between two places, on the ground

// ai_questions.cpp: what the sense with this routine of the game's asks; the points go to `points`. False: not one of them
bool question_ask(CPU* c, u32 routine, u32 sense, u32 of_mind, TooNear too_near, u32& points);
u32 measured_from(u32 buddy);                           // -> the place its distances are measured from
u32 frozen_percent(u32 buddy);                          // how far the cold has got with it, 0 not at all

// ai_mind.cpp; the rest of it is in minds.h
void enemy_forget(u32 of_mind);
bool enemy_in_sight(CPU* c, u32 of_mind);               // it has one; one that hides from it is forgotten
void watch_crate(u32 of_mind, u32 what);                // the crate it is after, 0 none
void watch_item(u32 of_mind, u32 what);
void set_point(u32 of_mind, u32 at);                    // the place it has in mind
void forget_point(u32 of_mind);
bool has_point(u32 of_mind);
void walk_past(u32 of_mind, u32 what);                  // a thing that is not in its way: it is going there
void release_pad(u32 of_mind);
void path_clear(u32 of_mind);                   // the places to walk through:
u32 path_next(u32 of_mind);
bool path_add(u32 of_mind, u32 at);             // one to go through before the others
u32 path_take(u32 of_mind, u32 to);             // the next one, off the path and to `to`. -> the same
void path_drop(u32 of_mind);                    // the next one, off the path
bool path_goes_through(u32 of_mind, u32 at);
u32 attack_reach(u32 of_mind);                  // from how far it attacks
u32 blast_radius(u32 of_mind);                  // how wide its shots burst
u32 weapon_word_184(u32 of_mind);

// ai_nearest.cpp: the unit nearest to a buddy, 0 none
inline constexpr u32 ANY_SORT = ~0u, ANY_TYPE = ~0u;
u32 nearest_of_all(CPU* c, u32 buddy, u32 sort, u32 type);              // of the battle, friend or not
u32 nearest_of_teams(CPU* c, u32 buddy, u32 row, u32 list, u32 sort);   // of the teams in a row, whose places in use `list` has
u32 nearest_of_units(CPU* c, u32 buddy, u32 row, u32 list);             // of the units in one
u32 nearest_treasured(CPU* c, u32 own_team, u32 place);                 // of those another team has to guard or to bring home

// ai_pad.cpp
void build_next_item(CPU* c, u32 of_team, u32 buddy);   // what comes after the one its team builds; the buddy says it

// ai_goals.cpp: a goal's life
inline u32 goal_method(CPU* c, u32 of_goal, u32 number, u32 a1 = 0) { return method(c, of_goal, goal::ROUTINES, number, a1); }
u32 goal_take_memory();
u32 goal_construct(u32 made);                   // -> the same
void goal_begin(u32 made, u32 order, u32 of_mind);
void goal_begin_with_time(u32 made, u32 order, u32 of_mind, s16 (*time_for)(u32 order));     // 0: as long as any goal
void goal_put_under(u32 parent, u32 made);
void goal_put_before(u32 waiting, u32 made);    // beside another, to be carried out first
u32 goal_to_start(u32 from);                    // the one at or below a goal that is to be started, 0 none
u32 goal_acting(u32 from);                      // ... that does something by itself now
s32 goals_depth(u32 from);                      // how many goals deep it goes
void goals_let_go(CPU* c, u32 below);
void goal_destroy(u32 gone, bool free_memory);
bool goal_finish(CPU* c, u32 one, bool well);    // it is over, and what hangs together with it may be too
inline u32 goal_finish_well(CPU* c, u32 one) { return goal_method(c, one, goal::FINISH, 1); }   // through its own table
bool goal_get_free(CPU* c, u32 one);            // it is stuck; false when nothing helped

// The goal at work, with whom it is about
struct Job {
    CPU* c;
    u32 of_goal;
    u32 of_mind = goal::mind(of_goal);
    u32 buddy = mind::unit(of_mind);
    u32 enemy = mind::enemy(of_mind);
    u32 order() const { return order_row::number(goal::order_row(of_goal)); }
    u32 sort() const { return order_row::sort(goal::order_row(of_goal)); }
};

// For the orders that are over with their first bit: does it, and ends the goal
template <class Deed> u32 over_at_once(const Job& job, Deed deed) {
    deed(job);
    return goal_finish_well(job.c, job.of_goal);
}

// For the orders whose bits are never refused: does it, and tells the game that it did
template <class Work, class Deed> u32 always_done(const Work& work, Deed deed) {
    deed(work);
    return true;
}

inline void goal_started(u32 one) { goal::flags.set(one, goal::flags(one) & ~goal::TO_START); }
inline void goal_to_start_again(u32 one) { goal::flags.set(one, goal::flags(one) | goal::TO_START); }
s16 top_of(u32 its_body);                       // how high it is; up is negative

// ai_goal_make.cpp: from an order to its goal
inline u32 goal_at(u32 memory) { return mem_read32(memory); }   // the goal of a sort whose memory begins with a pointer to it
u32 behind_two_pointers(u32 memory);            // -> the goal there: writes the pointers to it that the sorts with vehicles begin with
inline u32 goal_behind(u32 memory) { return goal_at(goal_at(memory)); }         // the goal behind those
u32 goal_make(CPU* c, u32 parent, u32 order);
u32 goal_make_before(CPU* c, u32 waiting, u32 order);
u32 goal_make_about(u32 parent, u32 order, u32 about);
u32 make_on_the_way(CPU* c, u32 parent, u32 order, u32 place, bool marked = false);

// How the goals of some sorts begin: what they do beyond goal_begin is mostly to have more time. ai_goal_make.cpp has which
// sort begins with which. `c` is for the few that ask the game something.
void carry_begin(CPU* c, u32 made, u32 order, u32 of_mind);
void fight_begin(CPU* c, u32 made, u32 order, u32 of_mind);
void fly_begin(CPU* c, u32 made, u32 order, u32 of_mind);
void plane_begin(CPU* c, u32 made, u32 order, u32 of_mind);
void play_begin(CPU* c, u32 made, u32 order, u32 of_mind);
void skill_begin(CPU* c, u32 made, u32 order, u32 of_mind);
void step_begin(CPU* c, u32 made, u32 order, u32 of_mind);
void turn_begin(CPU* c, u32 made, u32 order, u32 of_mind);
void vehicle_begin(CPU* c, u32 made, u32 order, u32 of_mind);
void vehicle_turn_begin(CPU* c, u32 made, u32 order, u32 of_mind);
void take_over_begin(u32 made, u32 order, u32 of_mind, u32 about);

// ... and how those that go to a place are made in a single go: the place comes on their mind's path. -> the same memory
u32 go_make_to_place(CPU* c, u32 memory, u32 order, u32 of_mind, u32 place);
u32 step_make_to_place(CPU* c, u32 memory, u32 order, u32 of_mind, u32 place);
u32 vehicle_make_to_place(CPU* c, u32 memory, u32 order, u32 of_mind, u32 place);
u32 fly_make_to_place(CPU* c, u32 memory, u32 order, u32 of_mind, u32 place);

// ai_go.cpp: the goal to go somewhere (sort 19)
u32 go_make(u32 memory, u32 order, u32 of_mind);         // -> the same memory
u32 make_with_place(CPU* c, u32 memory, u32 methods, u32 order, u32 of_mind, u32 place, u32 least_time);    // -> the same memory
bool finish_with_place(CPU* c, u32 one, bool well);      // over, and its place is off the path
void go_beside_pad(CPU* c, u32 of_goal, u32 buddy);      // makes the goal to step off its team's pad

// ai_route.cpp: the point of a route to go to first, 0 none
u32 join_round(CPU* c, u32 of_route, u32 from, u32 to, u32 what, u32 near, u32 away);
u32 join_along(CPU* c, u32 of_route, u32 from, u32 along, u32 near, u32 away);
inline constexpr u32 LAST_BUT_ONE = 0xFFFF;              // as the number of a point
bool place_of_point(u32 of_route, u32 number, u32 to);   // writes where a point is; false when there is no such point

// ai_walk.cpp: what the goals share to get somewhere. A place is the address of a `position`.
inline constexpr u32 LEDGE_CROSSED = ra(0x800BE7DCu);   // not 0: the last first_in_line met where the ground ends
inline constexpr u32 GROUND_IS_A_WALL = 0x10;           // a flag of the kind of ground the game answers with
inline constexpr u32 kind_bit(u32 kind) { return 1u << kind; }

struct Flat { s32 x, z; };                              // a way on the ground
s32 product(s32 a, s32 b);
s32 dot(Flat a, Flat b);
Flat flat_at(u32 place);
Flat way_between(Flat from, Flat to);
Flat way_between_on_a_small_map(Flat from, Flat to);
Flat direction_at(u32 angle);
Flat facing_of(u32 who);
u32 place_of(u32 who);
s32 size_of(s32 a);                                      // without its sign
void copy_place(u32 to, u32 from);

bool within(u32 radius_squared, u32 a, u32 b);
void pad_square_middle(CPU* c, u32 to, u32 buddy, u32 square);
u32 first_in_line(CPU* c, u32 of_goal, u32 from, u32 to, u32 kinds, u32 height, u32 ignored);
u32 thing_at(CPU* c, u32 buddy, u32 place, u32 kinds, u32 ignored);
inline constexpr u32 GROUND_IN_THE_WAY = ra(0x80119AF0u);  // 1: it was the ground, in the last thing_at

// What stand_beside looks for
struct Beside {
    u32 who;          // is to stand there
    u32 target;       // -> the place of what it is to stand beside
    s32 distance;     // from it
    u32 ignored;      // -> a thing that may be in the way, 0 none
    u32 half_size;    // -> how wide (x) and how deep (z) the target is, to keep that much further, 0: it has no size
};

bool stand_beside(CPU* c, u32 of_goal, u32 to, const Beside& wanted);
s16 time_to_walk(u32 from, u32 to);                      // from one place to the other, in thoughts
bool would_touch_body(CPU* c, u32 moved, u32 other, u32 place);  // two bodies, if the first were at that place
s32 share_aside(u32 its_vehicle, Flat way);              // how much of a way is to the side of where a vehicle goes, 4096 = 1
s32 share_ahead(u32 its_vehicle, Flat way);              // ... and ahead

u32 nearest_thing(CPU* c, u32 buddy, u32 kinds, u32 first, u32 second, u32 distance);
bool next_step_within(u32 of_mind, u32 radius_squared);  // whether it has come to the next place of its path

inline constexpr s16 FULL = 127;                         // a stick pushed as far as it goes
inline constexpr s32 HARDLY_ANY_WAY = 42;                // less than that is not worth pushing it
void push_stick(u32 buddy, Flat direction, s32 from);    // along each axis it goes further than `from`
void walk_along(u32 buddy, Flat way);
void walk_to(u32 buddy, u32 to, bool away = false);
bool faces_thing(u32 who, u32 other, bool away = false);
bool faces_place(u32 who, u32 place);
inline void press(u32 buddy, u32 buttons) { unit::buttons_held.set(buddy, unit::buttons_held(buddy) | buttons); }
void walk_to_pad_square(CPU* c, u32 of_goal, u32 buddy); // the one it has in mind
void step_away_from(u32 of_goal, u32 other);
void walk_ahead(u32 buddy);
void walk_aside(u32 buddy, s32 quarter_turn);

// ai_way.cpp: finds the way: makes the goals to walk it, below `of_goal`. False when there is none.
bool find_way(CPU* c, u32 of_goal, u32 buddy, u32 from, u32 to);
struct Sides { u32 left, right; };              // the two places beside a thing in the way
Flat direction_of(Flat way);             // the same way 4096 long
bool two_sides(CPU* c, u32 what, const Sides& sides, u32 from, Flat direction);
bool take_side(u32 from, const Sides& sides, bool left_free, bool right_free, u32 to);
bool stands_inside(CPU* c, u32 buddy, u32 what);
void clear_place(u32 place);
void write_place(u32 to, s32 x, s32 y, s32 z);
u32 join_ledge(CPU* c, u32 buddy, u32 from, u32 near, u32 away);   // the point to go to first along where the ground ends, 0 none

// ai_vehicle_way.cpp: the same in a vehicle
bool find_way_to_drive(const Job& job, u32 to);

// ai_aim.cpp: how it fires, and whether it could hit its enemy from here
void choose_firing(CPU* c, u32 of_mind);
void press_to_fire(CPU* c, u32 of_mind);
u32 can_hit(CPU* c, u32 of_mind, u32 sixteenths, TooNear too_near = TooNear::IGNORED);

// ai_drive.cpp: how a vehicle is driven. Who sits at its wheel has the same pad as on foot.
inline constexpr s32 WHOLE = 4096;                       // a share of all there is
inline constexpr u32 AT_THE_STEP = 256 * 256;            // so near (squared) it has come to a place of its path
inline s32 pace_of(u32 its_vehicle) { return (s16)vehicle::pace(its_vehicle); }
struct Shares { s32 aside, ahead; };                     // of a way, as share_aside and share_ahead
Flat made_whole(Flat way);                               // the same way WHOLE long
Shares shares_of(u32 its_vehicle, Flat way, s32 up = 0);
Flat way_to_step(u32 of_mind);                           // from its unit to the next place of its path
void hold_gas(u32 buddy);
void let_go_of_gas(u32 buddy);
void push_back(u32 buddy);                               // the stick: it brakes, goes back; one that flies climbs
void drive_along(const Job& job, Flat way);
void drive_to_step(const Job& job);
void drive_to(const Job& job, u32 what);
void drive_and_stop_at_step(const Job& job, bool at_once);
void drive_and_stop_by(const Job& job, u32 what, bool at_once);
void turn_on_the_spot(const Job& job, Flat way);
bool points_to(const Job& job, u32 place);               // its vehicle does

// ai_fly.cpp: the same for one that flies, which never stops
void fly_to(const Job& job, u32 place);
void fly_round(const Job& job, u32 what);                // 0 nothing: just round
bool turn_to_angle(u32 buddy, u32 its_vehicle, s32 angle, s32 pitch);    // pushes the stick; true when it looks there

} // namespace ai
