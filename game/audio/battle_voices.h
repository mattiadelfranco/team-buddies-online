// battle_voices.h - the sounds of a battle as they are heard: 24 voices, one for each place of the list of sounds
// (game/battle/sounds/sound_steps.h), of which each plays a WAV file of the disc's.
//
// The step of the sounds tells the voices what to begin, how loud to be and when to stop (sounds_play, heard.h). Steps that
// are played again (battle_replay.h) tell them nothing. Where those went another way than the first time, the list is not
// what is heard any more. So: sounds_heard before the battle is put back, sounds_put_right once it stands again where it
// stood. A sound that is the same goes on as it is, one that should not be there falls silent, one that was missing begins now.
#pragma once
#include "game/battle/memory/game_records.h"

struct HeardSounds {
    struct Sound {
        bool is_heard;
        s16 number;                                 // as in played_sound
        u16 steps_left;
    };
    Sound places[played_sound::COUNT];
};

// What the voices give next is added to `both`, a value for the left ear and one for the right in turn (battle_sound.cpp)
void battle_voices_add(s32* both, int count);

HeardSounds sounds_heard();
u32 sounds_put_right(const HeardSounds& before);    // -> how many were not the same
