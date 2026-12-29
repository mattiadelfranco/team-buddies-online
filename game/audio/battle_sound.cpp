// battle_sound.cpp - see battle_sound.h.
#include "battle_sound.h"
#include "battle_music.h"
#include "battle_voices.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace {

const u32 LOUDNESS_OF_ALL = ra(0x80047972u);         // s16, 0 to 0x3FFF: the game's own, of everything
const u32 MUSIC_LOUDNESS = ra(0x8004CF54u);          // s16, 0 to 4095: as the player set it. That of the sounds is in each of them

// How loud each is, in 32768ths
s32 loudness_of_all() { return (s16)mem_read16(LOUDNESS_OF_ALL) * 2; }
s32 loudness_of_music() { return (s16)mem_read16(MUSIC_LOUDNESS) * 8; }

s32 share(s32 value, s32 loudness) { return (s32)((s64)value * loudness >> 15); }

// Louder than the console was: above three quarters of the most there is, a loud part is rounded off. Cut, it would crackle
s32 louder(s32 value, int percent) {
    constexpr float KNEE = 24576.0f, ROOM = 32767.0f - KNEE;
    const float wanted = (float)value * ((float)percent / 100.0f), size = std::fabs(wanted);
    if (size <= KNEE) return (s32)wanted;
    return (s32)std::copysign(KNEE + ROOM * std::tanh((size - KNEE) / ROOM), wanted);
}

s16 as_the_player_likes(s32 value) {
    const int percent = g_settings.volume;
    return (s16)std::clamp(percent <= 100 ? value * percent / 100 : louder(value, percent), -32768, 32767);
}

// `both`: a value for the left ear and one for the right in turn
void mix(std::vector<s32>& both, int count) {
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
        both[(size_t)i] = share(voices[(size_t)i] * percent_of_voices / 100 + share(music[(size_t)i], of_music) * percent_of_music / 100, all);
}

}  // namespace

void battle_sound_play(int count) {
    static std::vector<s32> both;
    static std::vector<s16> heard;
    both.resize((size_t)count * 2);
    heard.resize(both.size());
    mix(both, count);
    std::transform(both.begin(), both.end(), heard.begin(), as_the_player_likes);
    platform_loading_sound(heard.data(), count);
    platform_audio_push(heard.data(), count);
}
