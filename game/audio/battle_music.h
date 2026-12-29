// battle_music.h - the music of a battle as it is heard (game/battle/sounds/heard.h): the disc's songs, or the level's own.
#pragma once
#include "game/recompiled/rec.h"

// What the music gives next is added to `both`, a value for the left ear and one for the right in turn (battle_sound.cpp)
void battle_music_add(s32* both, int count);
