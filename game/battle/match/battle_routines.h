// battle_routines.h - a battle is loaded, made ready, played a step at a time and left.
#pragma once
#include "game/recompiled/rec.h"

// What a battle holds is made ready, and the round of it all once a step
// its routines (battle_steps.cpp):
void battle_make_ready(CPU* c);
void battle_step(CPU* c);
void battle_shuffle(CPU* c);

u32 battle_load(CPU* c);            // battle_load.cpp, and the next
void battle_people(CPU* c);

void message_begin(CPU* c);          // battle_steps.cpp, and the next
void message_step(CPU* c);


u32 match_turn(CPU* c);                     // match_turn.cpp: what the rules run in
