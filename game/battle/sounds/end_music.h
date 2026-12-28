// end_music.h - the music after the end of a battle: what the rules order and what the CD is told of it.
//
// The rules decide what is to be heard and for how many turns, and draw a random number for it. They leave that as an order
// in the battle's memory (game_records.h, end_music), so that a turn that is played again (battle_replay.h) gives the same
// order and nothing is heard twice. The machine carries an order out as the next turn begins.
#pragma once
#include "game/recompiled/rec.h"

void end_music_begin(CPU* c, bool a_player);         // the battle has just been decided; a_player: a player's team is named in it
void end_music_step(CPU* c);                         // the rules' half, in each turn
void end_music_play(CPU* c);                         // the machine's half, as a turn begins
