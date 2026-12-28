// match_turn.h - a turn of the match (match_turn.cpp), for those who play one again.
#pragma once
#include "rec.h"
#include "region.h"

const u32 INSIDE_THE_TURN = ra(0x800A5244u);         // a return address of the turn's own calls (teams.h, InsideTheStep)

// The pads as the game has them once it has read them: ten rows of 16 bytes (the buttons held at +0, those newly pressed at
// +2, the left stick at +14 and +15).
struct GamePads { u8 bytes[160]; };
GamePads pads_of_turn();                             // what the last turn was played with

u32 turns_played();                                  // in this battle, so far
bool match_is_played();                              // the match loop's next step is a turn: not loading, paused or being left;
                                                     // and the battle is not decided yet

void motors_off();                                   // of every pad (battle_load.cpp)

// The rules' half of a turn: what match_turn does but for the picture, the sound chip, the music, the pause. It needs the
// sounds counted in steps (sounds_count_steps).
void match_turn_rules(CPU* c, const GamePads& pads);
