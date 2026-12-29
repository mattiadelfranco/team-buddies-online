// archive.h - what is where in the game's archive (disc_files.h): the numbers of its files
#pragma once
#include "game/recompiled/rec.h"

namespace archive {

inline constexpr u32 BATTLES = 4;                    // which battles each map has
inline constexpr u32 TEXT = 13;                      // the game's words: English here, then Italian and Spanish
inline constexpr u32 TOY_NAMES = 16;                 // in English
inline constexpr u32 LEVELS = 513, LEVEL_COUNT = 46; // the maps, a bundle each
inline constexpr u32 MISSIONS = LEVELS + LEVEL_COUNT;   // the script of each mission's rules
inline constexpr u32 LOADING_PICTURES = 664;         // of the maps, with their names in English
inline constexpr u32 TABLES = 954;                   // the game's tables (bundle: TOYS.BIN, the crate recipes, WEAPONS.BIN...)
inline constexpr u32 MAP_SETTINGS = 955;             // of every map, its crate zones and timed power-ups among them (bundle: LEVELS.BIN)
inline constexpr u32 UNIT_NUMBERS = 959;             // of map 0's units (bundle of ST*.BIN), then of each map after it
inline constexpr u32 LEVEL_NAMES = 1261;             // a bundle: a text for each language

}  // namespace archive
