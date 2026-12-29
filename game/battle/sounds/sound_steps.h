// sound_steps.h - the list of the sounds of a battle as the step of the sounds leaves it (sound_steps.cpp), for whoever makes
// them heard (game/audio/battle_voices.h).
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "sound_routines.h"

void sounds_count();                                 // the rules' half of the step of the sounds; the machine's is sounds_play (heard.h)

namespace sounds {

void step();                                         // the last thing in each step of a battle: both halves
void clear();                                        // nothing is played: a battle was loaded, or is left
void end();                                          // a battle is left, and all of it is silent at once
void mute();                                         // nothing is heard any more, from the next step on: a pause, or the battle has ended
void unmute();                                       // the pause is over, and the next step lets them be heard

inline u32 played(u32 place) { return PLAYED_SOUNDS + place * played_sound::SIZE; }              // -> played_sound
inline u32 loaded(u32 number) { return ra(0x80049E60u) + number * loaded_sound::SIZE; }          // -> loaded_sound

// The sounds that found room as the battle was loaded have the numbers from 0 to one below this. One that found none has a
// number as well, for whoever asks for it (battle_sounds_load.cpp): this one or a higher, where the list may be at its end
const u32 LOADED_COUNT = ra(0x8004A630u);            // u16
constexpr u32 LOADED_MOST = 100;
inline u32 loaded_count() { return mem_read16(LOADED_COUNT); }

inline bool is_over(u32 sound) { return played_sound::pitch(sound) == played_sound::OVER; }

// How many steps a sound that starts now lasts; a step that has begun counts. NEVER_ENDS: it repeats
u16 steps_of(u32 sound);

}
