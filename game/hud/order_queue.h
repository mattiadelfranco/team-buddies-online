// order_queue.h - what each Buddy was told with the pointer by this machine's player and has still to do (order_queue.cpp), and
// the orders that carry it to the battle one at a time.
#pragma once
#include "order_shown.h"
#include "game/battle/input/input_routines.h"
#include <vector>

namespace order_hud {

// What an order is about, and the order that can be given about it
struct Target {
    Word word = W_NONE;         // W_NONE: there is nothing to give one about
    bool about_thing = false;
    ThingKind kind = KIND_UNIT;
    u32 thing = 0;
    maths::Vector place{};      // of the ground; a thing's own is read when the order goes
};
maths::Vector place_of(const Target& t);

// One of the team that can be sent
struct Member {
    u32 unit;
    int place; // in the team's list: his number is one more
    bool operator==(const Member& o) const { return unit == o.unit && place == o.place; }
};

}  // namespace order_hud

namespace order_queue {

using order_hud::Member;
using order_hud::Target;
using order_hud::Word;

// Orders are of two sorts. A job ends by itself, and another can wait for that: attack, fetch the crate. What does not, a
// standing order, comes after all the jobs and there is one of it: defend the base, stay there, and get in, which the battle
// does not say the end of. A Buddy has MOST_JOBS jobs at most, with the one he is at.
const int MOST_JOBS = 3;
bool is_job(int word);

void forget();                                                     // there is no battle
// Every frame of a battle. me: the Buddy the player steers; members: the others who hear orders. Who has ended a job is told the
// next; the one the player steers keeps what he had for when the player goes on to another
void step(u32 me, const std::vector<Member>& members);
void send(PadState& pad);                                          // an order goes out with this frame of the pad, if one is to

Word at(const Member& m);                                          // what he is at: what he was told last, or took up by himself
bool is_free(const Member& m);                                     // at nothing, and told nothing
// The crates in the vehicle he drives, and how many it holds: with room left he goes from one crate he was told to fetch to
// the next, and to the pad after the last or when it is full. holds 0: he drives nothing that takes crates
struct Load { int crates = 0, holds = 0; };
Load load_of(u32 unit);
std::vector<Target> then(u32 unit);                                // what he does after that, in its order: jobs, then the standing order
bool waits(u32 unit);                                              // the player steers him and he has something to take up again
bool has_room(const Member& m, const Target& t, bool queued);      // he can be told that

// He is told. queued: after what he is at and has to do; or else at once, and all of that is forgotten. An order to follow is
// always at once: who has nothing left to do goes with the player by himself
void tell(const Member& m, const Target& t, bool queued);
// All of `members` are. hearing: all who hear orders, whom one order for all reaches
void tell_all(const std::vector<Member>& members, const std::vector<Member>& hearing, const Target& t, bool queued);
void drop(u32 unit, int which);                                    // one of then(unit) is taken out
void drop_all(u32 unit);                                           // all he has to do; what he is at he goes on with

}  // namespace order_queue
