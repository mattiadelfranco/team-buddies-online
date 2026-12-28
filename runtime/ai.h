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
#include "game_records.h"
#include "rec.h"
#include "region.h"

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

// ------------------------------------------------------------------ calling the game's routines
// Calls one of the game's routines the way the game does and gives its answer. The stack pointer moves down first, so
// that nothing the routine leaves on the stack falls on what its caller keeps there.
inline u32 call(CPU* c, u32 routine, u32 a0 = 0, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0) {
    const u32 stack = c->r[29];
    const u32 return_to = c->r[31];
    const u32 ARGUMENTS_ROOM = 32;
    c->r[4] = a0;
    c->r[5] = a1;
    c->r[6] = a2;
    c->r[7] = a3;
    c->r[29] = stack - ARGUMENTS_ROOM;
    rt_call(c, routine);
    c->r[29] = stack;
    c->r[31] = return_to;
    return c->r[2];
}

// The same for a routine with more than four arguments: the others go on the stack, each in its place after the first four.
template <class... More> u32 call_with_more(CPU* c, u32 routine, u32 a0, u32 a1, u32 a2, u32 a3, More... more) {
    const u32 STACK_FOR_CALL = 32; // the room ai::call leaves below the stack pointer
    static_assert(4 * (4 + sizeof...(more)) <= STACK_FOR_CALL, "no room on the stack for so many");
    u32 place = c->r[29] - STACK_FOR_CALL + 4 * 4;
    ((mem_write32(place, more), place += 4), ...);
    return call(c, routine, a0, a1, a2, a3);
}

// Calls a method of an object. Its table has 8 bytes for each: what to add to the object's address, and the routine.
inline u32 method(CPU* c, u32 object, u32 methods_at, u32 number, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0) {
    const u32 entry = mem_read32(object + methods_at) + 8 * number;
    const u32 adjusted = object + (u32)(s32)(s16)mem_read16(entry);
    return call(c, mem_read32(entry + 4), adjusted, a1, a2, a3);
}

// What a thing answers through its own table: a ThingKind, and a thing::Sort
inline u32 kind_of(CPU* c, u32 what) { return method(c, what, thing::routines.offset, thing::KIND); }
inline u32 sort_of(CPU* c, u32 what) { return method(c, what, thing::routines.offset, thing::SORT); }

// Routines of the game's that more than one of the files asks
inline u32 what_it_carries(CPU* c, u32 buddy) { return call(c, ra(0x800546F8u), buddy); }                    // 0 nothing
inline void take_target(CPU* c, u32 buddy, u32 what) { call(c, ra(0x800592ECu), buddy, what); }              // aims at it from now on
inline bool stands_at_square(CPU* c, u32 buddy, u32 square) { return call(c, ra(0x8005A31Cu), buddy, square) != 0; }   // of its pad, in front of it
inline bool touches(CPU* c, u32 buddy, u32 what) { return call(c, ra(0x800760A4u), buddy, what) != 0; }      // stands so near that they touch
inline u32 half_width(CPU* c, u32 what) { return call(c, ra(0x80080F24u), what + thing::BODY, 0) & 0xFFFF; }          // how far it reaches from its middle
inline bool on_the_map(CPU* c, u32 place) { return call(c, ra(0x800ABCBCu), place) != 0; }
inline u32 scenery_left(CPU* c, u32 mark) { return call(c, ra(0x80093158u), mark); }                         // how much with that mark still stands

// Memory that is the battle's until it ends; the name is for the game's own lists of what it is for
inline u32 take_battle_memory(CPU* c, u32 bytes, u32 name = 0) { return call(c, ra(0x8003D44Cu), bytes, 0, name); }

// Room on the game's stack for what one of its routines writes, while this lives.
class StackRoom {
public:
    StackRoom(CPU* cpu, u32 bytes) : c(cpu), size(bytes) { c->r[29] -= size; }
    ~StackRoom() { c->r[29] += size; }
    StackRoom(const StackRoom&) = delete;
    StackRoom& operator=(const StackRoom&) = delete;
    u32 address() const { return c->r[29]; }
private:
    CPU* const c;
    const u32 size;
};

// What one of the game's routines keeps in the register s3, while this lives. Only can_hit (ai_aim.cpp) looks at it, by
// a fault of the game's, so only the routines that may ask that further down say what theirs would have there.
class LeftForAim {
public:
    LeftForAim(CPU* cpu, u32 value) : c(cpu), before(c->r[S3]) { c->r[S3] = value; }
    ~LeftForAim() { c->r[S3] = before; }
    LeftForAim(const LeftForAim&) = delete;
    LeftForAim& operator=(const LeftForAim&) = delete;
    static constexpr u32 AN_ADDRESS = 0x80000000; // which one does not matter: it is not 0
private:
    static constexpr u32 S3 = 19;
    CPU* const c;
    const u32 before;
};

// ------------------------------------------------------------------ what the files of the family give one another
// ai_senses.cpp
u32 sense_ask(CPU* c, u32 sense, u32 of_mind);                          // the points of a sense's answer
u32 sense_vote(CPU* c, u32 sense_number, u32 of_mind, u32 to_beat);     // ... 0 at once if they can't be more than to_beat
u32 sense_most(CPU* c, u32 sense);                                      // the most points it can ever give
void senses_ready(CPU* c);                                              // works that out for all of them
u32 points_for(u32 sense, u32 answer);                                  // what a number is worth on a sense's line
u32 distance_squared(u32 from, u32 to);                                 // between two places, on the ground

// ai_questions.cpp: what the sense with this routine of the game's asks; the points go to `points`. False: not one of them
bool question_ask(CPU* c, u32 routine, u32 sense, u32 of_mind, u32& points);
u32 measured_from(u32 buddy);                           // -> the place its distances are measured from
u32 frozen_percent(u32 buddy);                          // how far the cold has got with it, 0 not at all

// ai_mind.cpp
u32 pain_now(u32 of_mind);
void enter_state(u32 of_mind, u32 state, s32 vote);
void watch(CPU* c, u32 of_mind, Field<u32> link, u32 what);  // puts a thing in one of the mind's links (mind::enemy...), 0 none
void enemy_forget(CPU* c, u32 of_mind);
bool enemy_in_sight(CPU* c, u32 of_mind);               // it has one; one that hides from it is forgotten
void watch_crate(CPU* c, u32 of_mind, u32 what);        // the crate it is after, 0 none
void watch_item(CPU* c, u32 of_mind, u32 what);
void set_point(u32 of_mind, u32 at);                    // the place it has in mind
void walk_past(CPU* c, u32 of_mind, u32 what);          // a thing that is not in its way: it is going there
void release_pad(u32 of_mind);
void path_clear(u32 of_mind);                   // the places to walk through:
u32 path_next(u32 of_mind);
bool path_add(u32 of_mind, u32 at);             // one to go through before the others
void path_take(u32 of_mind, u32 to);            // the next one, off the path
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
u32 goal_take_memory(CPU* c);
void goal_construct(u32 made);
void goal_begin(u32 made, u32 order, u32 of_mind);
void goal_put_under(u32 parent, u32 made);
void goal_put_before(u32 waiting, u32 made);    // beside another, to be carried out first
u32 goal_to_start(u32 from);                    // the one at or below a goal that is to be started, 0 none
u32 goal_acting(u32 from);                      // ... that does something by itself now
s32 goals_depth(u32 from);                      // how many goals deep it goes
void goals_let_go(CPU* c, u32 below);
void goal_destroy(CPU* c, u32 gone, u32 how);
u32 goal_finish(CPU* c, u32 one, u32 well);
inline u32 goal_finish_well(CPU* c, u32 one) { return goal_method(c, one, goal::FINISH, 1); }   // through its own table
u32 goal_get_free(CPU* c, u32 one);             // it is stuck; 0 when nothing helped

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
inline void goal_started(u32 one) { goal::flags.set(one, goal::flags(one) & ~goal::TO_START); }
inline void goal_to_start_again(u32 one) { goal::flags.set(one, goal::flags(one) | goal::TO_START); }
s16 top_of(u32 its_body);                       // how high it is; up is negative

// ai_goal_make.cpp: from an order to its goal
u32 behind_two_pointers(u32 memory);            // -> the goal there: writes the pointers to it that the sorts with vehicles begin with
inline u32 goal_behind(u32 memory) { return mem_read32(mem_read32(memory)); }   // the goal behind those
u32 goal_make(CPU* c, u32 parent, u32 order);
u32 goal_make_before(CPU* c, u32 waiting, u32 order);
u32 goal_make_about(CPU* c, u32 parent, u32 order, u32 about);
u32 make_on_the_way(CPU* c, u32 parent, u32 order, u32 place, bool marked = false);

// ai_go.cpp: the goal to go somewhere (sort 19)
void go_make(CPU* c, u32 memory, u32 order, u32 of_mind);
void go_make_to_place(CPU* c, u32 memory, u32 order, u32 of_mind, u32 place);
u32 make_with_place(CPU* c, u32 memory, u32 methods, u32 order, u32 of_mind, u32 place, u32 least_time);
void go_beside_pad(CPU* c, u32 of_goal, u32 buddy);      // makes the goal to step off its team's pad

// ai_route.cpp: the point of a route to go to first, 0 none
u32 join_round(CPU* c, u32 of_route, u32 from, u32 to, u32 what, u32 near, u32 away);
u32 join_along(CPU* c, u32 of_route, u32 from, u32 along, u32 near, u32 away);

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
s32 share_aside(u32 its_vehicle, u32 way);               // how much of a way is to the side of where a vehicle goes, 4096 = 1
s32 share_ahead(u32 its_vehicle, u32 way);               // ... and ahead

u32 nearest_thing(CPU* c, u32 buddy, u32 kinds, u32 first, u32 second, u32 distance);
bool next_step_within(u32 of_mind, u32 radius_squared);  // whether it has come to the next place of its path

inline constexpr s16 FULL = 127;                         // a stick pushed as far as it goes
inline constexpr s32 HARDLY_ANY_WAY = 42;                // less than that is not worth pushing it
void push_stick(u32 buddy, Flat direction, s32 from);    // along each axis it goes further than `from`
void walk_along(CPU* c, u32 buddy, Flat way);
void walk_to(CPU* c, u32 buddy, u32 to, bool away = false);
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
Flat direction_of(CPU* c, Flat way);             // the same way 4096 long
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
u32 can_hit(CPU* c, u32 of_mind, u32 sixteenths);

// ai_drive.cpp: how a vehicle is driven. Who sits at its wheel has the same pad as on foot.
inline constexpr s32 WHOLE = 4096;                       // a share of all there is
inline constexpr u32 AT_THE_STEP = 256 * 256;            // so near (squared) it has come to a place of its path
inline s32 pace_of(u32 its_vehicle) { return (s16)vehicle::pace(its_vehicle); }
struct Shares { s32 aside, ahead; };                     // of a way, as share_aside and share_ahead
Flat made_whole(CPU* c, Flat way);                       // the same way WHOLE long
Shares shares_of(CPU* c, u32 its_vehicle, Flat way, s32 up = 0);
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
