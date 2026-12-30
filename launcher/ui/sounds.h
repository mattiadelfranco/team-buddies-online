// sounds.h - the short sounds of the launcher's selection, built in: launcher/art/sound_move.wav, sound_choose.wav and
// sound_back.wav, made from nothing by tools/launcher_sounds.py. Other WAVs put in their place are heard instead, whatever
// their rate and channels, if they are ours and not the disc's. On a PC without sound nothing is heard.
#pragma once

enum UiSound { SOUND_MOVE, SOUND_CHOOSE, SOUND_BACK, SOUND_COUNT };

// volume: 0-1. The first one starts SDL's audio: call it from the window's thread.
void sound_play(UiSound which, float volume);
void sounds_stop(); // the launcher closes: before SDL_Quit
