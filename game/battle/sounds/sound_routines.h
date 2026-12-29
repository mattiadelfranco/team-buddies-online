// sound_routines.h - which sounds a battle plays, and how long they last.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// OURS_TURN: a turn of the match (match_turn.cpp), and the sounds and the music in it, in the battle's own time.
// The sounds being played, kept by the port (sound_steps.cpp, recomp/sound_steps.inc): how long each lasts is counted in steps
// of the battle, for the rules ask whether a sound is still being played, and the sound chip's answer is another one on each
// machine and when a step is played again
const u32 PLAYED_SOUNDS = PORT_RAM + 0x7F100;        // the list of them (game_records.h, played_sound): 24 of 24 bytes
REC_API void sounds_clear(CPU* c);                   // the game's routines; what each is for is in sound_steps.cpp
REC_API void sounds_prepare(CPU* c);
REC_API void sounds_step(CPU* c);
REC_API void sounds_mute(CPU* c);
REC_API void sounds_unmute(CPU* c);
void sounds_count();                                 // the two halves of the step: what the rules see of it ...
void sounds_play(CPU* c);                            // ... and what the sound chip and the CD are told
// OURS_SOUNDS: which sound is meant by what is asked for (battle_sounds.h). The port's own code calls it as C++; these are for
// the game's own routines that still ask
REC_API void sound_start(CPU* c);
REC_API void sound_move(CPU* c);
REC_API void sound_stop(CPU* c);
REC_API u32 sound_of_battle(CPU* c);
REC_API u32 sound_of_vehicle(CPU* c);
REC_API u32 sound_of_weapon(CPU* c);
REC_API u32 sound_of_voice(CPU* c);
REC_API u32 sound_of_menu(CPU* c);
REC_API u32 sound_people(CPU* c);
REC_API u32 sound_voice_of_shot(CPU* c);
// What is to be heard after the end of the battle (game_records.h, end_music; end_music.cpp): 8 bytes
const u32 END_MUSIC = PORT_RAM + 0x7F340;
