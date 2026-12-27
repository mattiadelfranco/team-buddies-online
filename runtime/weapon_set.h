// weapon_set.h - a weapon set (.tbweapons): the player's own numbers for the game's weapons and their shots.
// Format: docs/TBWEAPONS_FORMAT.md.
#pragma once
#include <string>
#include <vector>
#include "psx.h"

// The set of g_settings.weapon_set (TB_WEAPONS: another file) is read and checked; none, or one that is refused (a
// line in the log says why), leaves the game's own weapons.
void weapon_set_init();
// The custom level that is picked has this weapons.json (empty: none), or none is picked any more (cdrom.cpp)
void weapon_set_level(const std::vector<u8>& numbers, const std::string& level);
// A set from its bytes, for a check without the game: false with err set when it is not a usable set.
bool weapon_set_check(const std::vector<u8>& bytes, std::string& err);
