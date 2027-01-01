// ai_mines.h - what a computer's Buddy does with land mines in its hands (ai_mines.cpp, ai_mine_places.cpp).
//
// It is no weapon to attack with, so in values/weapons.txt it is worth nothing in a fight, and a mind with it goes about its business as
// one without. But whatever state it is in, three more ways are open to it (MINE_WAYS): now and then it goes where a mine is of use
// and lays one, when an enemy comes near it lays one between them and gets away, and from one that is too near for that it only gets away.
#pragma once
#include "ai.h"
#include "game/battle/maths/calculations.h"
#include <optional>

namespace ai::mines {

// It throws one in one of the eight directions it can walk in: that nearest to a way
Flat direction_to_throw(Flat way);                  // 4096 long
maths::Vector way_thrown(Flat direction);           // from who throws it to where it lies

// ai_mine_places.cpp
std::optional<maths::Vector> where_to_lay(CPU* c, u32 buddy);   // for the time to come: where it is to stand, to throw it away from its base
bool is_free_before(u32 buddy, u32 enemy);          // none of its team lies yet where it would throw one at an enemy that comes

// ---- what the senses ask (values/senses.txt), 0 for who has no mines or no hand free for them
bool has_time_to_lay(CPU* c, u32 buddy);            // it is its moment to think of it, and there is a place for one
enum Danger : u32 { NO_DANGER, COMES_NEAR, IS_UPON_IT };
Danger danger_for(CPU* c, u32 buddy);               // IS_UPON_IT: too near for a mine to come between them

// ---- the places its orders ask for (FIND_PLACE, ai_place.cpp). False: there is none
bool take_place_to_lay(const Job& job);
bool take_place_away_from_enemy(const Job& job);

} // namespace ai::mines
