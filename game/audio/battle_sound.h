// battle_sound.h - all that is heard of a battle: its voices (battle_voices.h) and its music (battle_music.h), each as loud as the
// player chose.
#pragma once
#include "game/recompiled/rec.h"

// The next `count` values for each ear go to this machine's sound (platform_audio_push), at SOUND_RATE a second
void battle_sound_play(int count);
