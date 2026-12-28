// match_turn.h - a turn of the match (match_turn.cpp), for those who play one again.
#pragma once
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"

const u32 INSIDE_THE_TURN = ra(0x800A5244u);         // a return address of the turn's own calls (teams.h, InsideTheStep)

// The pads as the game has them once it has read them: ten rows of 16 bytes (the buttons held at +0, those newly pressed at
// +2, the left stick at +14 and +15).
struct GamePads { u8 bytes[160]; };
GamePads pads_of_turn();                             // what the last turn was played with
void put_pads_of_turn(const GamePads& pads);

u32 turns_played();                                  // in this battle, so far
bool match_is_played();                              // the match loop's next step is a turn: not loading, paused or being left
bool match_is_on();                                  // it has been loaded and is not being left
bool match_is_left();                                // the next step leaves the battle
bool match_is_decided();                             // it is, and its end is being shown

void motors_off();                                   // of every pad (battle_load.cpp)

// The rules' half of a turn: what match_turn does but for the picture, the sound chip, the music, the pause. It needs OURS_TURN,
// and the turn's pads are in their place.
void match_turn_rules(CPU* c);
