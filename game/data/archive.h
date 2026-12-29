// archive.h - what is where in the game's archive (disc_files.h): the numbers of its files
#pragma once
#include "game/recompiled/rec.h"

namespace archive {

inline constexpr u32 TEXT = 13;                      // the game's words, in English
inline constexpr u32 LEVELS = 513, LEVEL_COUNT = 46; // the maps, a bundle each
inline constexpr u32 MISSIONS = LEVELS + LEVEL_COUNT;   // the script of each mission's rules
inline constexpr u32 LOADING_PICTURES = 664;         // of the maps, with their names in English
inline constexpr u32 TABLES = 954;                   // the game's tables (bundle: TOYS.BIN, WEAPONS.BIN..., the crate recipes)
inline constexpr u32 FIRST_RECIPE = 10;              // its part with the first of those
inline constexpr u32 MAP_SETTINGS = 955;             // of every map, its crate zones and timed power-ups among them (bundle: LEVELS.BIN)
inline constexpr u32 TYPES = 956;                    // of units, vehicles, weapons and shots (bundle), with the maps' settings again
inline constexpr u32 FIRST_UNITS = 957;              // who each team begins with
inline constexpr u32 BALL_MINDS = 958;               // how who plays Bomb Ball decides (bundle)
inline constexpr u32 UNIT_NUMBERS = 959;             // how map 0's units decide (bundle of ST*.BIN), then of each map after it

}  // namespace archive
