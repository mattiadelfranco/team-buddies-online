// battle_options.cpp - see battle_options.h
#include "battle_options.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/six_routines.h"
#include "game/recompiled/region.h"

namespace {

const u32 OPTIONS = ra(0x8004A9C4u);                 // namespace options
constexpr u32 PLAYERS_OF_GAME = 4;                   // the record has room for; the fifth and the sixth are the port's (six.cpp)

u16 loudness(u8 percent) {
    constexpr u32 LOUDEST = 2048;
    return (u16)(percent * LOUDEST / 100);
}

}  // namespace

void put_options_in_memory(const BattleOptions& chosen) {
    const u32 players = g_six ? (u32)BattleOptions::PLAYERS : PLAYERS_OF_GAME;
    for (u32 i = 0; i < players; i++) {
        const BattleOptions::Player& player = chosen.player[i];
        const u32 at = OPTIONS + six_options(i);
        options::buttons.set(at, i, player.controls);
        options::vibration.set(at, i, player.vibration);
        options::behind_in_vehicle.set(at, i, player.autoswitch);
    }
    options::music.set(OPTIONS, loudness(chosen.music));
    options::effects.set(OPTIONS, loudness(chosen.effects));
    options::speech.set(OPTIONS, loudness(chosen.speech));
}
