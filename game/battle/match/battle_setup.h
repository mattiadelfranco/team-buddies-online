// battle_setup.h - a battle asked for, and the record the game reads it from (game_records.h, namespace setup).
#pragma once
#include "game/recompiled/rec.h"
#include <vector>

struct BattleTeam {
    enum By : u8 { NOBODY, COMPUTER, PLAYER };       // the numbers setup::steered has
    By by = NOBODY;
    u16 colour = 0, stars = 0;
};

struct BattleRequest {
    u32 map = 0;                                     // its number on the disc, a custom level's base map
    u32 row = 0;                                     // its number among the maps to choose from, the custom levels' too
    u32 type = 0;                                    // its place in tbmap::BATTLE_TYPES
    u32 mission = 0;                                 // the number of the script with its rules
    u32 length = 0;                                  // its place among BATTLE_LENGTHS
    u32 toys = 0;                                    // which choice of toys the crates make
    std::vector<BattleTeam> teams;                   // the players' first
};

// How long a battle can go on: the choices, in the order of BATTLE SELECT
constexpr u32 BATTLE_LENGTHS = 5;
u32 battle_length_seconds(u32 length);               // 0: no limit of time
u16 battle_points_to_win(u32 type);                  // of the choice that is for points; 65535: the type is not played for them

void battle_setup_write(const BattleRequest& battle);
