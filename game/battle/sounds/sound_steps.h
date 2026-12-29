// sound_steps.h - the sounds of a battle after some of its steps were played again (battle_replay.h).
//
// Steps played again tell the sound chip nothing. Where they went another way than the first time, the list of the sounds is
// not what the chip plays any more. So: sounds_heard before the battle is put back, sounds_put_right once it stands again
// where it stood. A sound that is the same goes on as it is, one that should not be there falls silent, one that was missing
// begins now.
#pragma once
#include "game/battle/memory/game_records.h"
#include "sound_routines.h"

struct HeardSounds {
    struct Sound {
        bool is_heard;
        s16 number, pitch;                          // as in played_sound
        u16 steps_left;
    };
    Sound places[played_sound::COUNT];
};

HeardSounds sounds_heard();
u32 sounds_put_right(CPU* c, const HeardSounds& before);    // -> how many were not the same
