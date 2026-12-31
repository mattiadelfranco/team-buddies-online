// sound_routines.h - which sounds a battle plays, and how long they last.
#pragma once
#include "game/recompiled/rec.h"

// The sounds being played, kept by the port (sound_steps.cpp): how long each lasts is counted in steps
// of the battle, for the rules ask whether a sound is still being played, and the sound chip's answer is another one on each
// machine and when a step is played again
const u32 PLAYED_SOUNDS = PORT_RAM + 0x7F100;        // the list of them (game_records.h, played_sound): 24 of 24 bytes
void music_stops(CPU* c);
// (battle_sounds.h), for game/tests
u32 sound_people(CPU* c);
u32 sound_voice_of_shot(CPU* c);
// What is to be heard after the end of the battle (game_records.h, end_music; end_music.cpp): 8 bytes
const u32 END_MUSIC = PORT_RAM + 0x7F340;
