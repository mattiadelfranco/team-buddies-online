// battle_sound.h - all that is heard of a battle: its voices (battle_voices.h) and its music (battle_music.h), each as loud as the
// player chose.
#pragma once
#include "game/recompiled/rec.h"

// What a battle gives next is added to `both`, a value for the left ear and one for the right in turn (spu.cpp)
void battle_sound_add(s32* both, int count);
