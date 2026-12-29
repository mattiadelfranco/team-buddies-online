// minds.h - what the rest of a battle asks of the mind of a unit, whose record is inside the unit's own (unit::MIND).
// ai.h says how a mind works; the deeds are in ai_mind.cpp, ai_goals.cpp and ai_tables.cpp.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/things.h"
#include "game/recompiled/rec.h"

namespace ai {

// ---- before a battle
bool goals_make_list();                         // for the goals of all the minds, none in use
bool goals_take_memory();                       // ... and their records, from the battle's own store
void forget_states();                           // no type of mind has its states yet
void load_states(u32 file, u32 type_of_mind);   // the disc's tables (ai_tables.cpp): an ATTITUDE file for each type of mind,
void load_senses(u32 file);                     // the PERCEPT file,
void load_senses_of_time(u32 file, u32 which_four);             // the senses that ask how long the battle has lasted,
void load_orders(u32 file);                     // and the ACTION file
void senses_ready(CPU* c);                      // the level's tables are read: works out the most points each sense can give

// ---- its beginning and its end
extern const Observer& MIND;                    // its type: it watches what it has in mind (things.h)
u32 mind_make(u32 of_mind);                     // of no unit yet, without orders. -> the same
void mind_start(u32 of_mind, u32 buddy);        // that unit's mind begins, with nothing to do
void mind_end(CPU* c, u32 of_mind);   // its unit is gone

// ---- what it does
void think(CPU* c, u32 of_mind);                // one thought: it may choose another order, and carries on with the one it has
void enter_state(u32 of_mind, u32 state, s32 vote);     // `vote`: how many points it takes to get it out of that
void give_order(CPU* c, u32 of_mind, u32 order, s32 vote);
void give_order_about(CPU* c, u32 of_mind, u32 order, u32 about, s32 vote);    // "get that crate"
void drop_order(CPU* c, u32 of_mind, bool and_pad);     // the one it has; and_pad: it lets go of its unit's buttons too

// ---- the round that a unit of the level makes
u32 next_of_round(u32 of_route, u32 number_at, u32 by_at);      // where its point's number and its direction are; both go on. -> the point

// ---- what it feels and what it has in mind
void feel_pain(u32 of_mind, u32 how_much);
u32 pain_now(u32 of_mind);                      // what is left of it; asking makes it fade
void watch(u32 of_mind, Field<u32> link, u32 what);     // puts a thing in one of its links (mind::enemy...), 0 none

} // namespace ai
