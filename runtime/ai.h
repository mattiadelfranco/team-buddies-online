// ai.h - how the computer's Buddies decide what to do, as the port's own code (the rewrite, family OURS_AI).
//
// Every unit has a mind (a record inside the unit's own). A mind is always in a state ("on guard", "looking for a
// crate"...), and a state is a list of ways out of it. Each way has three numbers: a sense, which asks one question
// about the world and answers with points ("the enemy is near": 80), an order, and the state that follows. Many times
// a second the mind puts all the ways to the vote (ai_senses.cpp) and, when one has enough points, it changes state and
// gives itself that way's order (ai_mind.cpp). An order becomes a goal, and a goal may make smaller goals of its own.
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

inline u32 now() { return mem_read32(CLOCK); }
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

// Calls a method of an object. Its table has 8 bytes for each: what to add to the object's address, and the routine.
inline u32 method(CPU* c, u32 object, u32 methods_at, u32 number, u32 a1 = 0, u32 a2 = 0) {
    const u32 entry = mem_read32(object + methods_at) + 8 * number;
    const u32 adjusted = object + (u32)(s32)(s16)mem_read16(entry);
    return call(c, mem_read32(entry + 4), adjusted, a1, a2);
}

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

// ai_mind.cpp
u32 pain_now(u32 of_mind);
void enemy_forget(CPU* c, u32 of_mind);

} // namespace ai
