// battle_sound.cpp - see battle_sound.h.
#include "battle_sound.h"
#include "battle_music.h"
#include "battle_voices.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include <vector>

namespace {

const u32 LOUDNESS_OF_ALL = ra(0x80047972u);         // s16, 0 to 0x3FFF: the game's own, of everything
const u32 MUSIC_LOUDNESS = ra(0x8004CF54u);          // s16, 0 to 4095: as the player set it. That of the sounds is in each of them

// How loud each is, in 32768ths
s32 loudness_of_all() { return (s16)mem_read16(LOUDNESS_OF_ALL) * 2; }
s32 loudness_of_music() { return (s16)mem_read16(MUSIC_LOUDNESS) * 8; }

s32 share(s32 value, s32 loudness) { return (s32)((s64)value * loudness >> 15); }

}  // namespace

void battle_sound_add(s32* both, int count) {
    static std::vector<s32> voices, music;
    voices.assign((size_t)count * 2, 0);
    music.assign((size_t)count * 2, 0);
    battle_voices_add(voices.data(), count);
    battle_music_add(music.data(), count);

    // Online the game's own settings are the match's, the same for all, and each player's are these (online_pause.cpp)
    const bool own = netplay_active();
    const s32 percent_of_voices = own ? g_settings.effects_volume : 100, percent_of_music = own ? g_settings.music_volume : 100;
    const s32 all = loudness_of_all(), of_music = loudness_of_music();
    for (int i = 0; i < count * 2; i++)
        both[i] += share(voices[i] * percent_of_voices / 100 + share(music[i], of_music) * percent_of_music / 100, all);
}
