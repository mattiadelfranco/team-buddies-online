// battle_music.h - the music of a battle as it is heard (game/battle/sounds/heard.h): our songs (sounds/), the level's own, or what the disc's Buddies sing.
#pragma once
#include "game/recompiled/rec.h"

// What the music gives next is added to `both`, a value for the left ear and one for the right in turn (battle_sound.cpp)
void battle_music_add(s32* both, int count);
