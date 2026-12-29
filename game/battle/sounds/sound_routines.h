// sound_routines.h - which sounds a battle plays, and how long they last.
#pragma once
#include "game/recompiled/rec.h"

// The sounds being played, kept by the port (sound_steps.cpp): how long each lasts is counted in steps
// of the battle, for the rules ask whether a sound is still being played, and the sound chip's answer is another one on each
// machine and when a step is played again
const u32 PLAYED_SOUNDS = PORT_RAM + 0x7F100;        // the list of them (game_records.h, played_sound): 24 of 24 bytes
void sounds_clear(CPU* c);                   // the game's routines; what each is for is in sound_steps.cpp
void sounds_end(CPU* c);
void sounds_step(CPU* c);
void sounds_mute(CPU* c);
void sounds_unmute(CPU* c);
void music_stops(CPU* c);
// Which sound is meant by what is asked for (battle_sounds.h). The port's own code calls it as C++; these are for
// the game's own routines that still ask
void sound_start(CPU* c);
void sound_move(CPU* c);
void sound_stop(CPU* c);
u32 sound_of_battle(CPU* c);
u32 sound_of_vehicle(CPU* c);
u32 sound_of_weapon(CPU* c);
u32 sound_of_voice(CPU* c);
u32 sound_of_menu(CPU* c);
u32 sound_people(CPU* c);
u32 sound_voice_of_shot(CPU* c);
void sounds_load(CPU* c);
void sounds_unload(CPU* c);
// What is to be heard after the end of the battle (game_records.h, end_music; end_music.cpp): 8 bytes
const u32 END_MUSIC = PORT_RAM + 0x7F340;
