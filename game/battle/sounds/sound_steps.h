// sound_steps.h - the list of the sounds of a battle as the step of the sounds leaves it (sound_steps.cpp), for whoever makes
// them heard (game/audio/battle_voices.h).
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/data/sound_texts.h"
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

// Which sound is played there (played_sound::number): an effect of ours by its number (own_sounds.h), or, from FIRST_VOICE on, what one
// of a people says
constexpr s16 FIRST_VOICE = 1000;
constexpr u32 PEOPLES = 8;
struct SpokenVoice { u32 people, which; };
constexpr bool is_voice(s16 number) { return number >= FIRST_VOICE; }
constexpr s16 number_of_voice(u32 people, u32 which) { return (s16)(FIRST_VOICE + people * sound_texts::VOICES + which); }
constexpr SpokenVoice voice_numbered(s16 number) {
    const u32 place = (u32)(number - FIRST_VOICE);
    return {place / sound_texts::VOICES, place % sound_texts::VOICES};
}

// The next step starts it, as loud as that -> played_sound, 0: no place is free
u32 start(s16 number, u32 position, s16 loudness);

// s16, of 4096: how loud the player wants what the units say, or the other sounds. It counts for those that are heard already too
inline s32 volume_of(s16 number) {
    const u32 OF_EFFECTS = ra(0x8004CF56u), OF_VOICES = ra(0x8004CF58u);
    return (s16)mem_read16(is_voice(number) ? OF_VOICES : OF_EFFECTS);
}

inline bool is_over(u32 sound) { return played_sound::pitch(sound) == played_sound::OVER; }

// How many steps a sound that starts now lasts; a step that has begun counts. NEVER_ENDS: it repeats
u16 steps_of(u32 sound);

}
