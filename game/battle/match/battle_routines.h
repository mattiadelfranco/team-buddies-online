// battle_routines.h - a battle is loaded, made ready, played a step at a time and left.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// What the game's program does next: what the routines of each of its parts answer
namespace game_program {
constexpr u32 PLAYS_BATTLE = 1, WAITS_FOR_BATTLE = 3;    // where the menus were
}

// OURS_START: how a battle begins, without the game's menus (battle_start.cpp), and the loop that plays it until it is left
// (match_turn.cpp); recomp/battle_start.inc
REC_API u32 battle_start(CPU* c);
REC_API u32 match_play(CPU* c);

// OURS_BATTLE: what a battle holds is made ready, and the round of it all once a step
// its routines (battle_steps.cpp, recomp/battle_steps.inc):
REC_API void battle_make_ready(CPU* c);
REC_API void battle_step(CPU* c);
REC_API void battle_shuffle(CPU* c);
REC_API void battle_chatter(CPU* c);
REC_API void battle_last_meeting(CPU* c);

REC_API u32 battle_load(CPU* c);            // battle_load.cpp, and the next
REC_API void battle_people(CPU* c);

REC_API void message_begin(CPU* c);          // battle_steps.cpp, and the next
REC_API void message_step(CPU* c);

REC_API void words_make_ready(CPU* c);       // battle_load.cpp

REC_API u32 match_turn(CPU* c);                     // match_turn.cpp: what the rules run in

// OURS_TURN: a turn of the match (match_turn.cpp), and the sounds and the music in it, in the battle's own time.
// The two pictures it is drawn in, and how long each is on the screen (pictures.cpp, recomp/pictures.inc)
REC_API void picture_next(CPU* c);
REC_API void picture_show(CPU* c);
REC_API void picture_begin_list(CPU* c);
REC_API void picture_begin_commands(CPU* c);
