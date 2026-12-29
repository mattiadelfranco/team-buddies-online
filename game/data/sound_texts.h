// sound_texts.h - what the rules of a battle have to know of its sounds beside our own files of them (own_sounds.h), as texts that are
// written by hand: values/voices.txt, what the Buddies say, and values/weapon_sounds.txt, which sounds each weapon has.
//
// The recordings of the voices are the player's own disc's and there may be none (game/audio/voice_recordings.h). So how long a Buddy
// speaks is a number here, the same for every player.
#pragma once
#include "game/recompiled/rec.h"

namespace sound_texts {

constexpr u32 VOICES = 71, WEAPON_GROUPS = 89;

struct Voice {
    u8 pause;                                         // for how many seconds no one of the same people says it again, at least
    s8 sign;                                          // below 0: the sign that is shown over who says it
    u16 steps;                                        // of the battle, in which who says it is speaking; 0: no one ever says it
};

void open();                                          // reads both; one that is missing or wrong ends the program
u64 hash();                                           // of both: online, every player has to have the same

const Voice& voice(u32 which);
u32 sounds_of_group(u32 group);                       // a bit for each sound that the weapons of a group have (sounds::WeaponSound)

} // namespace sound_texts
